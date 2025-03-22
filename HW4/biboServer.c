#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <signal.h>
#include <pthread.h>
#include <dirent.h>
#include <sys/file.h>
#include <ctype.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include "myqueue.h"

#define MAX_BUFFER_SIZE 1024
#define MAX_FILENAME_SIZE 256
#define FIFO_PATH_TEMPLATE "/tmp/server%d_fifo"
#define SHM_KEY_TEMPLATE 9876
int shmid;
int *isFull;
int active_client = 0;
int max_clients;
char logfilepath[256] = "";

pthread_mutex_t mutex_for_queue = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond_queue_full = PTHREAD_COND_INITIALIZER;

typedef struct
{
    int client_fd;
    char client_fifo_path[256];
} ClientInfo;

int client_count = 0;

volatile sig_atomic_t sig = 0;
void sigHandler(int signo)
{
    if (signo == SIGINT || signo == SIGTERM || signo == SIGTSTP)
    {
        sig = 1;
        pthread_mutex_lock(&mutex_for_queue);
        traverseAndKill();
        pthread_mutex_unlock(&mutex_for_queue);
        printf("SIGINT has been received. Goodbye.\n");
        // Detach and remove shared memory segment
        shmdt(isFull);
        shmctl(shmid, IPC_RMID, NULL);
        kill(getpid(), SIGKILL);
    }
}

void create_threads(int request_size);
void *client_handler(void *arg);
char *readFileLine(const char *str);
void writeToFile(const char *input);
void upload(char request[256],char response[256]);
void download(char request[256],char response[256]);
void handle_client_connection();
void write_log_file(char *message);

char directory[256] = "";

int main(int argc, char const *argv[])
{
    if (argc < 4)
    {
        fprintf(stderr, "Usage: %s  <dirname> <max. #ofClients> <poolSize>\n", argv[0]);
        exit(1);
    }

    // Set pool size
    int pool_size = atoi(argv[3]);
    if (pool_size <= 0)
    {
        fprintf(stderr, "Invalid number of maximum clients.\n");
        exit(1);
    }

    // Set maximum number of clients
    max_clients = atoi(argv[2]);
    if (max_clients <= 0 || max_clients > pool_size)
    {
        fprintf(stderr, "Invalid number of maximum clients.\n");
        exit(1);
    }

    int server_pid = getpid();
    char logmessage[MAX_BUFFER_SIZE] = "";
    printf("Server Started PID %d...\nWaiting for clients...\n", server_pid);

    // Set directory name
    sprintf(directory, "%s", argv[1]);

    // Create the directory if it doesn't exist
    struct stat st;
    if (stat(directory, &st) == -1)
    {
        mkdir(directory, 0777);
        printf("Directory '%s' created.\n", directory);
    }

    /*// Enter the specified directory
    if (chdir(directory) == -1)
    {
        perror("chdir");
        return 1;
    }*/

    struct sigaction act;
    act.sa_handler = &sigHandler;
    act.sa_flags = 0;
    sigemptyset(&act.sa_mask);
    sigaddset(&act.sa_mask, SIGINT);
    sigaddset(&act.sa_mask, SIGTSTP);
    sigaddset(&act.sa_mask, SIGTERM);

    if (sigaction(SIGINT, &act, NULL) == -1)
    {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }
    if (sigaction(SIGTERM, &act, NULL) == -1)
    {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }
    if (sigaction(SIGTSTP, &act, NULL) == -1)
    {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }

    key_t shm_key = SHM_KEY_TEMPLATE + getpid();
    // Create shared memory segment
    shmid = shmget(shm_key, sizeof(int), IPC_CREAT | 0666);
    if (shmid == -1)
    {
        perror("shmget");
        exit(1);
    }

    // Attach shared memory segment
    isFull = (int *)shmat(shmid, NULL, 0);
    if (isFull == (int *)(-1))
    {
        perror("shmat");
        exit(1);
    }

    *isFull = 0;
    char logfilename[256] = "";
    strcat(logfilepath, directory);
    strcat(logfilepath, "/");
    sprintf(logfilename, "server_%d_logfile.txt", server_pid);
    strcat(logfilepath, logfilename);
    int logFile = open(logfilepath, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (logFile == -1)
    {
        perror("openss");
        return 1;
    }

    // Write the PID to the log file
    close(logFile);

    sprintf(logmessage, "Server Started PID %d...\nWaiting for clients...\n", server_pid);
    write_log_file(logmessage);

    char server_fifo_path[50];
    sprintf(server_fifo_path, FIFO_PATH_TEMPLATE, server_pid);

    if (mkfifo(server_fifo_path, 0777) == -1)
    {
        perror("Failed to create server FIFO");
        exit(1);
    }

    int server_fifo_fd, client_pid;
    char client_fifo_path[256] = "";
    char request[256] = "";
    client_info_t client_info;

    create_threads(pool_size);

    while (sig != 1)
    {
        // Open the server FIFO for reading
        server_fifo_fd = open(server_fifo_path, O_RDONLY);
        if (server_fifo_fd == -1)
        {
            perror("Failed to open server FIFO for reading");
            return -1;
        }

        memset(client_fifo_path, 0, sizeof(client_fifo_path));
        memset(request, 0, sizeof(request));

        // Read the client request from the server FIFO
        ssize_t num_bytes = read(server_fifo_fd, request, sizeof(request));
        if (num_bytes == -1)
        {
            perror("Failed to read client FIFO path");
            close(server_fifo_fd);
            return -1;
        }

        sscanf(request, "%s %d", client_fifo_path, &client_pid);
        client_info.client_pid = client_pid;
        strcpy(client_info.client_fifo_path, client_fifo_path);

        pthread_mutex_lock(&mutex_for_queue);
        enqueue(client_info);
        if (active_client == max_clients)
        {
            printf("Connection request PID %d... Que FULL\n", client_info.client_pid);
            sprintf(logmessage, "Connection request PID %d... Que FULL\n", client_info.client_pid);
            write_log_file(logmessage);
        }
        else
        {
            pthread_cond_signal(&cond_queue_full);
        }

        pthread_mutex_unlock(&mutex_for_queue);

        close(server_fifo_fd);
    }

    return 0;
}

void *client_handler(void *arg)
{
    char response[MAX_BUFFER_SIZE] = "";
    char request[MAX_BUFFER_SIZE] = "";
    char logmessage[2048] = "";
    int client_fifo_fd;
    char *establish_connection = "Connection established.\n";
    client_info_t *pclient_info;
    int client_num = 0, read_F;
    while (1)
    {
        pthread_mutex_lock(&mutex_for_queue);
        if ((pclient_info = dequeue()) == NULL)
        {
            pthread_cond_wait(&cond_queue_full, &mutex_for_queue);
            // Try again
            pclient_info = dequeue();
        }
        active_client++;
        if (active_client == max_clients)
        {
            *isFull = 1;
        }
        client_num = active_client;
        pthread_mutex_unlock(&mutex_for_queue);
        // handle client here...
        printf("Client PID %d connected as \"client%d\" \n", pclient_info->client_pid, active_client);
        sprintf(logmessage, "Client PID %d connected as \"client%d\" \n", pclient_info->client_pid, active_client);
        write_log_file(logmessage);

        // Connect to client FIFO
        client_fifo_fd = open(pclient_info->client_fifo_path, O_WRONLY);
        if (client_fifo_fd == -1)
        {
            perror("Error opening client FIFO");
            exit(1);
        }
        // Send response to client FIFO
        write(client_fifo_fd, establish_connection, strlen(establish_connection));

        if (close(client_fifo_fd) == -1)
        {
            perror("Error closing client FIFO");
            exit(1);
        }

        while (1)
        {
            read_F = 0;
            memset(request, 0, sizeof(request));
            // Connect to client FIFO
            client_fifo_fd = open(pclient_info->client_fifo_path, O_RDONLY);
            if (client_fifo_fd == -1)
            {
                perror("Error opening client FIFO");
                exit(1);
            }

            // Read the client request from the server FIFO
            ssize_t num_bytes = read(client_fifo_fd, request, sizeof(request));
            if (num_bytes == -1)
            {
                perror("Failed to read client FIFO request");
                exit(1);
            }
            if (close(client_fifo_fd) == -1)
            {
                perror("Error closing client FIFO");
                exit(1);
            }

            // handle response here
            memset(response, 0, sizeof(response));

            if (strcmp(request, "quit") == 0)
            {
                sprintf(response, "%s", "quit");
                // sending the response
                client_fifo_fd = open(pclient_info->client_fifo_path, O_WRONLY);
                if (client_fifo_fd == -1)
                {
                    perror("Error opening client FIFO");
                    exit(1);
                }
                // Send command to server through client FIFO
                write(client_fifo_fd, response, strlen(response));
                if (close(client_fifo_fd) == -1)
                {
                    perror("Error closing client FIFO");
                    exit(1);
                }
                break;
            }
            else if (strcmp(request, "help") == 0)
            {
                sprintf(response, "%s", "Available comments are :\n \thelp, list, readF, writeT, upload, download, quit, killServer\n");
            }
            else if (strcmp(request, "help help") == 0)
            {
                sprintf(response, "%s", "help\ndisplay the list of possible client requests\n");
            }
            else if (strcmp(request, "help list") == 0)
            {
                sprintf(response, "%s", "list\nsends a request to display the list of files in Servers directory\n");
            }
            else if (strcmp(request, "help readF") == 0)
            {
                sprintf(response, "%s", "readF<file> <line #>\nrequests to display the # line of the <file>,"
                                        "if no line number is given the whole contents of the file is requested"
                                        "(and displayed on the client side)\n");
            }
            else if (strcmp(request, "help writeT") == 0)
            {
                sprintf(response, "%s", "writeT <file> <line #> <string> :\n"
                                        "request to write the content of “string” to the #th line the <file>, if the line # is not given"
                                        "writes to the end of file. If the file does not exists in Servers directory creates and edits the"
                                        "file at the same time\n");
            }
            else if (strcmp(request, "help upload") == 0)
            {
                sprintf(response, "%s", "upload <file>\n uploads the file from the current working directory of client "
                                        "to the Servers directory"
                                        "(beware of the cases no file in clients current working directory and file with the same"
                                        "name on Servers side)\n");
            }
            else if (strcmp(request, "help download") == 0)
            {
                sprintf(response, "%s", "download <file>\nrequest to receive <file> from Servers directory to client side\n");
            }
            else if (strcmp(request, "help killServer") == 0)
            {
                sprintf(response, "%s", "killServer\nSends a kill request to the Server\n");
            }
            else if (strcmp(request, "help quit") == 0)
            {
                sprintf(response, "%s", "quit\nSend write request to Server side log file and quits\n");
            }
            else if (strcmp(request, "list") == 0)
            {
                // Open the directory
                DIR *dir = opendir(directory);

                if (dir == NULL)
                {
                    printf("Could not open directory: %s\n", directory);
                    exit(1);
                }
                // Read directory entries
                struct dirent *entry;
                while ((entry = readdir(dir)) != NULL)
                {
                    // Ignore special directories
                    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
                        continue;

                    // Append file name to the result string
                    strcat(response, entry->d_name);
                    strcat(response, "\n");
                }
            }
            else if ((strncmp(request, "readF", 5) == 0))
            {
                read_F = 1;
                char *result = readFileLine(request);
                if (result != NULL)
                {
                    // sprintf(response, "%s", result);
                    //  sending the response
                    client_fifo_fd = open(pclient_info->client_fifo_path, O_WRONLY);
                    if (client_fifo_fd == -1)
                    {
                        perror("Error opening client FIFO");
                        exit(1);
                    }
                    // Send command to server through client FIFO
                    write(client_fifo_fd, result, strlen(result));
                    if (close(client_fifo_fd) == -1)
                    {
                        perror("Error closing client FIFO");
                        exit(1);
                    }
                    free(result);
                }
            }
            else if ((strncmp(request, "writeT", 6) == 0))
            {

                // Remove the newline character from the input
                request[strcspn(request, "\n")] = '\0';

                writeToFile(request);
                sprintf(response, "%s", "writeT succeed.\n");
            }
            else if ((strncmp(request, "upload", 6) == 0))
            {
                char result[256]; 
                upload(request,result);
                if (result != NULL)
                {
                    sprintf(response, "%s", result);
                    //free(result);
                }
            }
            else if ((strncmp(request, "download", 8) == 0))
            {
                char result[256];
                download(request,result);
                if (result != NULL)
                {
                    sprintf(response, "%s", result);
                    //free(result);
                }
            }
            else if (strcmp(request, "killServer") == 0)
            {
                kill(getpid(), SIGINT);
            }
            else
            {
                sprintf(response, "%s", "Unknown command.\n");
            }
            if (read_F == 0)
            {
                // sending the response
                client_fifo_fd = open(pclient_info->client_fifo_path, O_WRONLY);
                if (client_fifo_fd == -1)
                {
                    perror("Error opening client FIFO");
                    exit(1);
                }
                // Send command to server through client FIFO
                write(client_fifo_fd, response, strlen(response));
                if (close(client_fifo_fd) == -1)
                {
                    perror("Error closing client FIFO");
                    exit(1);
                }
            }
            sprintf(logmessage, "client%d requested: %s.\n", client_num, request);
            write_log_file(logmessage);
        }
        printf("client%d disconnected.\n", client_num);
        sprintf(logmessage, "client%d disconnected.\n", client_num);
        write_log_file(logmessage);
        pthread_mutex_lock(&mutex_for_queue);
        active_client--;
        *isFull = 0;
        pthread_mutex_unlock(&mutex_for_queue);
        free(pclient_info);
    }
}

void create_threads(int request_size)
{
    pthread_t *threads;
    threads = malloc(sizeof(pthread_t) * request_size);
    int *thread_id = malloc(sizeof(int) * request_size);
    for (int i = 0; i < request_size; i++)
    {
        thread_id[i] = i;
        if (pthread_create(&threads[i], NULL, &client_handler, &thread_id[i]) != 0)
        {
            perror("Pthread_create");
        }
    }
}

char *readFileLine(const char *str)
{
    char file[MAX_FILENAME_SIZE] = ""; // Assuming the maximum file name length is 100
    char serverfile[MAX_FILENAME_SIZE] = "";
    int lineNumber = 0;
    int wholeFile = 0;

    sscanf(str, "readF %99s %d", file, &lineNumber);

    strcat(serverfile, directory);
    strcat(serverfile, "/");
    strcat(serverfile, file);

    if (lineNumber == 0)
    {
        wholeFile = 1;
    }

    FILE *fp = fopen(serverfile, "r");
    if (fp == NULL)
    {
        printf("Failed to open the file.\n");
        return NULL;
    }

    char *line = NULL;
    size_t len = 0;
    ssize_t read;

    int currentLine = 1;
    char *result = NULL;
    size_t resultSize = 0;

    while ((read = getline(&line, &len, fp)) != -1)
    {
        if (wholeFile || currentLine == lineNumber)
        {
            size_t lineLength = strlen(line);
            result = realloc(result, resultSize + lineLength + 1);
            memcpy(result + resultSize, line, lineLength);
            resultSize += lineLength;
            result[resultSize] = '\0';
            if (!wholeFile)
            {
                break;
            }
        }
        currentLine++;
    }

    if (line != NULL)
    {
        free(line);
    }

    fclose(fp);
    return result;
}

void writeToFile(const char *input)
{
    char filename[256] = "";
    char serverfilename[256] = "";
    char tempfilename[256] = "";
    int linenumber = -1;
    char content[256] = "";

    // Create a copy of the input string to avoid modifying the original
    char *inputCopy = strdup(input);

    // Split the input string into tokens
    char *token = strtok(inputCopy, " ");

    // Get the second token (filename)
    token = strtok(NULL, " ");
    if (token != NULL)
    {
        strcpy(filename, token);

        // Get the third token (linenumber or content)
        token = strtok(NULL, " ");
        if (token != NULL)
        {
            if (isdigit(token[0]))
            {
                linenumber = atoi(token);

                // Get the fourth token as content
                token = strtok(NULL, "");
                if (token != NULL)
                {
                    strcpy(content, token);
                }
            }
            else
            {
                strcpy(content, token);
            }
        }
    }

    free(inputCopy);

    strcat(serverfilename, directory);
    strcat(serverfilename, "/");
    strcat(serverfilename, filename);

    // Open the file in read mode to check if it exists
    FILE *file = fopen(serverfilename, "r");
    if (file == NULL)
    {
        // File does not exist, create a new file
        file = fopen(serverfilename, "w");
        if (file == NULL)
        {
            printf("Error creating file %s\n", serverfilename);
            return;
        }
    }
    else
    {
        fclose(file);
    }

    // Open the file in read mode to read the lines
    file = fopen(serverfilename, "r");
    if (file == NULL)
    {
        printf("Error opening file %s\n", serverfilename);
        return;
    }
    int lock_result = flock(fileno(file), LOCK_EX);
    if (lock_result == -1)
    {
        printf("Error locking file\n");
        return;
    }

    strcat(tempfilename, directory);
    strcat(tempfilename, "/");
    strcat(tempfilename, "temp.txt");

    // Create a temporary file to hold modified content
    FILE *tempFile = fopen(tempfilename, "w");
    if (tempFile == NULL)
    {
        printf("Error creating temporary file\n");
        fclose(file);
        return;
    }
    lock_result = flock(fileno(tempFile), LOCK_EX);
    if (lock_result == -1)
    {
        printf("Error locking file\n");
        return;
    }
    char buffer[1024];
    int currentLine = 1;
    int lineInserted = 0;

    // Read the original file line by line
    while (fgets(buffer, sizeof(buffer), file) != NULL)
    {
        // Check if the current line matches the specified line number
        if (linenumber > 0 && currentLine == linenumber)
        {
            // Insert the content at the specified line
            fputs(content, tempFile);
            fputs("\n", tempFile);
            lineInserted = 1;
        }

        // Copy the original line to the temporary file
        fputs(buffer, tempFile);
        currentLine++;
    }
    flock(fileno(tempFile), LOCK_UN);
    fclose(tempFile);
    flock(fileno(file), LOCK_UN);
    fclose(file);

    // If the line number is greater than the number of lines in the file,
    // append the content to the end of the file
    if (linenumber > currentLine || linenumber == -1)
    {
        tempFile = fopen(tempfilename, "a");
        if (tempFile == NULL)
        {
            printf("Error opening temporary file\n");
            return;
        }

        fputs(content, tempFile);
        fputs("\n", tempFile);

        fclose(tempFile);
        lineInserted = 1;
    }

    // Replace the original file with the temporary file
    remove(serverfilename);
    rename(tempfilename, serverfilename);

    if (!lineInserted)
    {
        printf("Line %d is out of range\n", linenumber);
    }
}
void upload(char request[256],char response[256])
{
    int client_fd, server_fd;
    char client_filename[256] = "";
    char server_filename[256] = "";
    char command[256] = "";
    char filename[256] = "";
    char buffer[1024];
    ssize_t bytes_read, bytes_written;
    off_t total_bytes_written = 0;

    sscanf(request, "%s %s", command, filename);
    sprintf(client_filename, "%.249s", filename);

    // Open client file for reading
    client_fd = open(client_filename, O_RDONLY);
    if (client_fd == -1)
    {
        sprintf(response, "Error opening file.\n");
        return ;
    }

    strcat(server_filename, directory);
    strcat(server_filename, "/");
    strcat(server_filename, filename);
    // Check if file with the same name exists on the server side
    server_fd = open(server_filename, O_RDONLY);
    if (server_fd != -1)
    {
        sprintf(response, "File with the same name already exists on the server side.\n");
        close(server_fd);
        close(client_fd);
        return ;
    }

    // Open server file for writing
    server_fd = open(server_filename, O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR);
    if (server_fd == -1)
    {
        sprintf(response, "Error creating file on the server side.\n");
        close(client_fd);
        return ;
    }

    int lock_result = flock(server_fd, LOCK_EX);
    if (lock_result == -1)
    {
        sprintf(response,"Error locking file\n");
        return ;
    }

    // Read data from client file and write it to server file
    while ((bytes_read = read(client_fd, buffer, sizeof(buffer))) > 0)
    {
        // Ensure that the total uploaded file size does not exceed 10MB

        bytes_written = write(server_fd, buffer, bytes_read);
        if (bytes_written == -1)
        {
            sprintf(response, "Error writing to server file.\n");
            return ;
        }

        total_bytes_written += bytes_written;
    }

    // Close the files
    flock(server_fd, LOCK_UN);
    close(server_fd);
    close(client_fd);

    if (bytes_read == -1)
    {
        sprintf(response, "Error reading from client file.\n");
        return ;
    }

    sprintf(response, "File uploaded successfully. %ld bytes transferred.\n", total_bytes_written);
    return ;
}

void download(char request[256],char response[256])
{
    int client_fd, server_fd;
    char client_filename[256] = "";
    char server_filename[256] = "";
    char command[256] = "";
    char filename[256] = "";
    char buffer[1024];
    ssize_t bytes_read, bytes_written;
    off_t total_bytes_written = 0;

    sscanf(request, "%s %s", command, filename);
    sprintf(client_filename, "%s", filename);

    strcat(server_filename, directory);
    strcat(server_filename, "/");
    strcat(server_filename, filename);

    // Check if file with the same name exists on the client side
    client_fd = open(client_filename, O_RDONLY);
    if (client_fd != -1)
    {
        sprintf(response, "File with the same name already exists on the client side.\n");
        close(client_fd);
        return ;
    }

    // Open server file for reading
    server_fd = open(server_filename, O_RDONLY);
    if (server_fd == -1)
    {
        sprintf(response, "Error opening file on the server side.\n");
        return ;
    }

    // Open client file for writing
    client_fd = open(client_filename, O_WRONLY | O_CREAT, S_IRUSR | S_IWUSR);
    if (client_fd == -1)
    {
        sprintf(response, "Error creating file on the client side.\n");
        close(server_fd);
        return ;
    }
    int lock_result = flock(client_fd, LOCK_EX);
    if (lock_result == -1)
    {
        sprintf(response,"Error locking file\n");
        return ;
    }
    // Read data from server file and write it to client file
    while ((bytes_read = read(server_fd, buffer, sizeof(buffer))) > 0)
    {
        bytes_written = write(client_fd, buffer, bytes_read);
        if (bytes_written == -1)
        {
            sprintf(response, "Error writing to client file.\n");
            return ;
        }
        total_bytes_written += bytes_written;
    }

    // Close the files
    flock(client_fd, LOCK_UN);
    close(client_fd);
    close(server_fd);

    if (bytes_read == -1)
    {
        sprintf(response, "Error reading from server file.\n");
        return ;
    }

    sprintf(response, "File downloaded successfully. %ld bytes transferred.\n", total_bytes_written);
    return ;
}
void write_log_file(char *message)
{
    int logfilefd = open(logfilepath, O_WRONLY | O_APPEND, S_IRUSR | S_IWUSR);
    if (logfilefd == -1)
    {
        perror("Error writing log file");
        return;
    }
    int lock_result = flock(logfilefd, LOCK_EX);
    if (lock_result == -1)
    {
        printf("Error locking file\n");
        return;
    }
    int bytes_written = write(logfilefd, message, strlen(message));
    if (bytes_written == -1)
    {
        perror("Error writing log file");
        return;
    }
    flock(logfilefd, LOCK_UN);
    close(logfilefd);
}