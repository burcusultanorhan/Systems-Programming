#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <semaphore.h>
#include <sys/wait.h>
#include <signal.h>
#include <dirent.h>


FILE *log_file;

typedef struct client
{
    char *pid;
    char *client_server_adress;
    char *server_client_adress;
    struct client *next;
} Client;

typedef struct node
{
    Client *data;
    struct node *next;
} Node;

typedef struct queue
{
    Node *front;
    Node *rear;
    int size;
} Queue;

Queue *create_queue()
{
    Queue *q = malloc(sizeof(Queue));
    q->front = NULL;
    q->rear = NULL;
    q->size = 0;
    return q;
}

void enqueue(Queue *q, Client *data)
{
    Node *new_node = malloc(sizeof(Node));
    new_node->data = data;
    new_node->next = NULL;
    if (q->rear == NULL)
    {
        q->front = new_node;
        q->rear = new_node;
    }
    else
    {
        q->rear->next = new_node;
        q->rear = new_node;
    }
    q->size++;
}

Client *dequeue(Queue *q)
{
    if (q->front == NULL)
    {
        return NULL;
    }
    Node *temp = q->front;
    Client *data = temp->data;
    q->front = q->front->next;
    if (q->front == NULL)
    {
        q->rear = NULL;
    }
    free(temp);
    q->size--;
    return data;
}

void destroy_queue(Queue *q)
{
    while (q->front != NULL)
    {
        Node *temp = q->front;
        q->front = q->front->next;
        free(temp);
    }
    free(q);
}

void handle_sigint(int sig)
{
    printf("\nKill signal from client.. Terminating..\n");
    fclose(log_file);
    kill(0, SIGINT);
    exit(0);
}

int main(int argc, char *argv[])
{

    signal(SIGINT, handle_sigint);

    if (argc != 3)
    {
        printf("Invalid input.\n");
        exit(1);
    }

    log_file = fopen("server.log", "w"); 

    if (log_file == NULL)
    { 
        printf("Error: could not open log file\n");
        return 1;
    }

    //Queue *clientQueue = create_queue();

    int serverFd, dummyFd, clientFd;
    
    int seqNum = 0;

    char *dirName = argv[1];
    int maxClient = atoi(argv[2]);
    int numClient = 0;

    pid_t pid = getpid();

    pid_t clientPid;


    int client_to_server;


    char myfifo[256];
    strcpy(myfifo, "/tmp/client_to_server_fifo");
    umask(0);

    mkfifo(myfifo, 0777);


    char buf[1024];
    char clientOutput[1024];
    char command[1024];
    printf("Server started PID %d...\nWaiting for clients...\n", pid);


    char pidClient[1024];
    while (1)
    {
        client_to_server = open(myfifo, O_RDWR | O_CREAT, 0777);
        if(client_to_server == -1){
            printf("ERROR\n");
        }
        read(client_to_server, pidClient, strlen(pidClient));
        close(client_to_server);
        
        int clientPID;
        sscanf(pidClient, "%d", &clientPID);

        char client_fifo_name[256];
        sprintf(client_fifo_name, "%s%d","/tmp/client_to_server_", clientPID);
        char client_fifo_name2[256];
        sprintf(client_fifo_name2, "%s%d","/tmp/server_to_client_", clientPID);
        int unique_client_to_server;
        int unique_server_to_client;


        pid_t child_pid = fork();

        if (child_pid == -1) {
            perror("fork");
            exit(1);
        }

        else if (child_pid == 0) {
            //sem_wait(&sem);

            printf("Client PID %d connected (total: %d)\n", clientPID, numClient);



            while(1){

                unique_client_to_server = open(client_fifo_name, O_RDONLY);
                read(unique_client_to_server, buf, 1024);
                close(unique_client_to_server);


                /*Client *newClient = (Client *)malloc(sizeof(Client)); // create a new client
                newClient->client_server_adress = unique_client_to_server;
                newClient->server_client_adress = unique_server_to_client;
                newClient->pid = pidClient;*/


                printf("Request: %s", buf);
                fprintf(log_file, "Request: %s", buf);
                if (strncmp(buf,"killServer",10)==0){
                    kill(getpid(), SIGINT);
                    raise(SIGINT);
                    return 0;
                }

                if ((strncmp(buf,"quit",4)==0)){
                    fprintf(log_file, "Request: Write\n");
                    //sem_post(&sem);
                    kill(getpid(), SIGINT);
                    //raise(SIGINT);
                    //return 0;
                }

                if((strncmp(buf, "help", 4)==0)){
                    
                    if(strlen(buf)==5){
                        strcpy(clientOutput, "Available commands are:\n help, list, readF, writeT, upload, download, quit, killServer\n");
                    }

                    else{
                        
                        if(strncmp("help", buf + 5, strlen("help")) == 0){
                            strcpy(clientOutput, "help\ndisplay the list of possible client requests\n");
                        }
                        if(strncmp("list", buf + 5, strlen("list")) == 0){
                            strcpy(clientOutput, "list\nsends a request to display the list of files in Servers directory\n");
                        }
                        if(strncmp("readF", buf + 5, strlen("readF")) == 0){
                            
                            strcpy(clientOutput, "readF<file> <line #>\nrequests to display the # line of the <file>,"
                            "if no line number is given the whole contents of the file is requested"
                            "(and displayed on the client side)\n");
                        }
                        if(strncmp("writeT", buf + 5, strlen("writeT")) == 0){
                            strcpy(clientOutput, "writeT <file> <line #> <string> :\n"
                            "request to write the content of “string” to the #th line the <file>, if the line # is not given"
                            "writes to the end of file. If the file does not exists in Servers directory creates and edits the"
                            "file at the same time\n");
                        }
                        if(strncmp("upload", buf + 5, strlen("upload")) == 0){
                            strcpy(clientOutput, "upload <file>\n uploads the file from the current working directory of client "
                            "to the Servers directory"
                            "(beware of the cases no file in clients current working directory and file with the same"
                            "name on Servers side)\n");
                        }
                        if(strncmp("download", buf + 5, strlen("download")) == 0){
                            strcpy(clientOutput, "download <file>\nrequest to receive <file> from Servers directory to client side\n");
                        }
                        if(strncmp("quit", buf + 5, strlen("quit")) == 0){
                            strcpy(clientOutput, "quit\nSend write request to Server side log file and quits\n");
                        }
                        if(strncmp("killServer", buf + 5, strlen("killServer")) == 0){
                            strcpy(clientOutput, "killServer\nSends a kill request to the Server\n");
                        }
                    }

                    fprintf(log_file, "Response: %s\n", clientOutput);
                    unique_server_to_client = open(client_fifo_name2, O_WRONLY);
                    write(unique_server_to_client, clientOutput, 1024);
                    close(unique_server_to_client);
                }

                if((strncmp(buf, "list", 4)==0)){
                    DIR *dir = opendir(dirName);
                    if (dir == NULL) {
                        printf("Failed to open directory %s\n", dirName);

                    }

                    struct dirent *entry;
                    while ((entry = readdir(dir)) != NULL) {
                        if (entry->d_type == DT_REG) {
                            strcat(clientOutput, entry->d_name);
                            strcat(clientOutput, "\n");
                        }
                    }

                    closedir(dir);
                    fprintf(log_file, "Response: %s\n", clientOutput);
                    unique_server_to_client = open(client_fifo_name2, O_WRONLY);
                    write(unique_server_to_client, clientOutput, 1024);
                    close(unique_server_to_client);
                }

                if ((strncmp(buf,"readF",5)==0)){
                    
                    char remainingBuffer[256]; 
                    int remainingLength = strlen(buf) - 6;

                    if (remainingLength > 0) {
                        strncpy(remainingBuffer, buf + 6, remainingLength);
                        remainingBuffer[remainingLength] = '\0'; 

                    }

                    char* filename = strtok(remainingBuffer, " ");
                    char* lineNumberStr = strtok(NULL, " ");
                    int lineNumber = atoi(lineNumberStr);

                    char combined[256]; 

                    snprintf(combined, sizeof(combined), "%s/%s", dirName, filename);


                    FILE* file = fopen(combined, "r");
                    if (file == NULL) {
                        strcpy(clientOutput,"Failed to open the file.\n");
                        
                    }

                    if (lineNumber > 0) {
                        
                        char line[256];
                        int currentLine = 1;

                        while (fgets(line, sizeof(line), file) != NULL) {
                            if (currentLine == lineNumber) {
                                strcpy(clientOutput, line);
                                break;
                            }
                            currentLine++;
                        }

                        if (currentLine < lineNumber) {
                            strcpy(clientOutput,"Line number does not exist in the file.\n");
                        }
                    } else {
                        
                        char line[256];
                        while (fgets(line, sizeof(line), file) != NULL) {
                            strcpy(clientOutput, line);
                        }
                    }

                    fclose(file);
                    fprintf(log_file, "Response: %s\n", clientOutput);
                    unique_server_to_client = open(client_fifo_name2, O_WRONLY);
                    write(unique_server_to_client, clientOutput, 1024);
                    close(unique_server_to_client);

                }

                memset(clientOutput, 0, sizeof(clientOutput));
            }
            //numClient = 2;
            //sem_post(&sem);
        }

        else{
            
            
            int status;
            waitpid(child_pid, &status, 0);
        }


        memset(buf, 0, sizeof(buf));

        unlink(client_fifo_name);
        unlink(client_fifo_name2);
    }

    unlink(myfifo);

    return 0;
}