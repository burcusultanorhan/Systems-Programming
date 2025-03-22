#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <signal.h>
#include <sys/types.h>
#include <time.h>
#include <sys/stat.h>


#define BUFFER_SIZE 2048
#define MAX_CLIENTS 100

pthread_mutex_t client_mutex; 


int client_sockets[MAX_CLIENTS];
int num_clients = 0;


typedef struct {
    char dir[BUFFER_SIZE];
    int client_socket;
    struct sockaddr_in client_address;
    
} client_info_t;

typedef struct {
    char filename[BUFFER_SIZE];
    char content[BUFFER_SIZE];
    char filepath[BUFFER_SIZE];
    int is_in_subdir;
    struct stat filestamp;
} file_struct_t;

void handle_signal(int signal) {
    file_struct_t file_struct;

    strcpy(file_struct.filename, "sigint");

    for (int i = 0; i < num_clients; i++) {
        send(client_sockets[i], &file_struct, sizeof(file_struct), 0);
        close(client_sockets[i]);
    }

    printf("Server terminated.\n");
    exit(0);
}

char *removesubstring(char *str, const char *sub) {
    char *first, *second, *third;
    if (*sub && (second = third = strstr(str, sub)) != NULL) {
        size_t len = strlen(sub);
        while ((third = strstr(first = third + len, sub)) != NULL) {
            memmove(third, first, third - first);
            second += third - first;
        }
        memmove(second, first, strlen(first) + 1);
    }
    return str;
}

void server_to_client(int client_socket, const char *dirName, const char *clientDir) {
    DIR *dir;
    struct dirent *entry;

    dir = opendir(dirName);
    if (dir == NULL) {
        perror("Error opening directory");
        exit(EXIT_FAILURE);
    }

    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_type == DT_REG) {
            // Regular file
            file_struct_t file_struct;
            memset(&file_struct, 0, sizeof(file_struct));

            // Construct the file path
            char filePath[BUFFER_SIZE];
            memset(filePath, 0, sizeof(filePath));
            snprintf(filePath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s", dirName, entry->d_name);

            struct stat file_info;

            // Use the stat function to retrieve the file's information
            if (stat(filePath, &file_info) == 0) {
                // Access the timestamp using the st_mtime member of the struct
                file_struct.filestamp = file_info;

                // Convert the timestamp to a readable format
                char timestamp[20];
                strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", localtime(&file_info.st_mtime));

                
            } else {
                printf("Failed to get file information.\n");
            }

            // Open the file
            FILE *file = fopen(filePath, "r");
            if (file == NULL) {
                fprintf(stderr, "Error opening file: %s\n", filePath);
                break;
            }

            // Read the file content
            size_t bytesRead = fread(file_struct.content, sizeof(char), BUFFER_SIZE, file);
            if (bytesRead == 0) {
                fprintf(stderr, "Error reading file: %s\n", filePath);
                fclose(file);
                break;
            }

            if(strcmp(dirName, clientDir) == 0){
                file_struct.is_in_subdir = 0;
            } else {
                char temp2[100];
                strcpy(temp2, dirName);
            
                strcpy(temp2, removesubstring(temp2, "/"));
                
                file_struct.is_in_subdir = 1;
                char *temp = removesubstring(temp2, clientDir);
                
                strcpy(file_struct.filepath, temp);
            }
            // Set the filename in the file struct
            strcpy(file_struct.filename, entry->d_name);

            // Send the file struct to the server
            ssize_t bytesSent = send(client_socket, &file_struct, sizeof(file_struct), 0);
            if (bytesSent == -1) {
                fprintf(stderr, "Error sending file struct to server\n");
                fclose(file);
                break;
            }

            
            // Close the file
            fclose(file);
        }

        else if (entry->d_type == DT_DIR && strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            // Subdirectory
            char subDirPath[BUFFER_SIZE];
            snprintf(subDirPath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s", dirName, entry->d_name);
            server_to_client(client_socket, subDirPath, clientDir); // Recursively process subdirectory
        }
    }

    file_struct_t file_struct;
    memset(&file_struct, 0, sizeof(file_struct));

    strcpy(file_struct.filename, "notfile");
    strcpy(file_struct.content, "notfile");

    ssize_t bytesSent = send(client_socket, &file_struct, sizeof(file_struct), 0);

    closedir(dir);
}

void client_to_server(int client_socket, const char *dirName){


    char filePath[BUFFER_SIZE];
    

    while (1) {
        // Handle client request
        file_struct_t file_struct;
        memset(&file_struct, 0, sizeof(file_struct));
        memset(filePath, 0, sizeof(filePath));

        // Receive file struct from the client
        ssize_t bytes_received = recv(client_socket, &file_struct, sizeof(file_struct), 0);
        if (strcmp(file_struct.filename, "notfile") == 0) {
            fprintf(stderr, "Server files completed\n");
            break;
        }else if(strcmp(file_struct.filename, "sigint") == 0){
            printf("Client terminated...\n");
            close(client_socket);
            //pthread_cancel(pthread_self());
        }else {
            if(file_struct.is_in_subdir){
                
                if(strcmp(file_struct.filepath, "logs") == 0){
                    strcpy(filePath, "logs");

                }
                else{
                    snprintf(filePath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s", dirName, file_struct.filepath);
                    mkdir(filePath, 0777);
                    
                    snprintf(filePath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s/%s", dirName, file_struct.filepath, file_struct.filename);
                    
                }
            }
            else{
            // Check if the file already exists in the server's directory
                snprintf(filePath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s", dirName, file_struct.filename);
            }

            if(strcmp(filePath, "logs") != 0){
                
                FILE *file = fopen(filePath, "r");
                if (file == NULL) {
                    
                    // Create the file and write the content
                    // Construct the file path
                    
                    file = fopen(filePath, "w");
                    if (file == NULL) {
                        fprintf(stderr, "Error creating file in server directory\n");
                        break;
                    }
                    fputs(file_struct.content, file);
                    fclose(file);
                } else {
                    struct stat file_info;
                    // Use the stat function to retrieve the file's information
                    if (stat(filePath, &file_info) == 0) {

                        // Convert the timestamp to a readable format
                        char timestamp[20];
                        strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", localtime(&file_info.st_mtime));

                        //printf("File: %s\n", file_struct.filename);
                        //printf("Last modified: %s\n", timestamp);
                        
                    } else {
                        printf("Failed to get file information.\n");
                    }

                    if(difftime(file_struct.filestamp.st_mtime, file_info.st_mtime) > 0){
                        char tempBuffer[BUFFER_SIZE];
                        size_t bytesReadRec = fread(tempBuffer, sizeof(char), BUFFER_SIZE, file);
                        if (bytesReadRec == -1) {
                            fprintf(stderr, "Error reading file: %s\n", filePath);
                            fclose(file);
                            break;
                        }
                        if(strcmp(tempBuffer, file_struct.content) != 0){
                            
                            fclose(file);
                            file = fopen(filePath, "w");
                            if (file == NULL) {
                                fprintf(stderr, "Error creating file in server directory\n");
                                break;
                            }
                            fputs(file_struct.content, file);
                        }
                    }

                    fclose(file);
                }
            }
        }
    }
}

void *handle_client(void *arg) {

    client_info_t *client_info = (client_info_t *) arg;
    int client_socket = client_info->client_socket;

    pthread_mutex_lock(&client_mutex); 

    client_sockets[num_clients++] = client_socket;

    pthread_mutex_unlock(&client_mutex);


    while(1){
        server_to_client(client_socket, client_info->dir, client_info->dir);
        
        client_to_server(client_socket, client_info->dir);
       

        sleep(5);

    }

    pthread_mutex_lock(&client_mutex);  // Lock the mutex before accessing the client_sockets array

    // Remove the client socket from the array
    for (int i = 0; i < num_clients; i++) {
        if (client_sockets[i] == client_socket) {
            // Shift the remaining elements to fill the gap
            for (int j = i; j < num_clients - 1; j++) {
                client_sockets[j] = client_sockets[j + 1];
            }
            num_clients--;
            break;
        }
    }

    pthread_mutex_unlock(&client_mutex);

    // Close the client socket
    close(client_socket);
    free(arg);

    pthread_exit(NULL);
}

int main(int argc, char *argv[]) {

    signal(SIGINT, handle_signal);

    if (argc != 4) {
        printf("Usage: ./server [directory] [threadPoolSize] [portnumber]\n");
        return 0;
    }

    if (pthread_mutex_init(&client_mutex, NULL) != 0) {
        perror("Error initializing mutex");
        exit(EXIT_FAILURE);
    }

    char *directory = argv[1];
    int poolSize = atoi(argv[2]);
    int portNumber = atoi(argv[3]);
    int server_socket;
    struct sockaddr_in server_address;

    // Create server socket
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == -1) {
        perror("Error creating server socket");
        exit(EXIT_FAILURE);
    }

    // Set server address
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = INADDR_ANY;
    server_address.sin_port = htons(portNumber);

    // Bind the server socket to the specified address and port
    if (bind(server_socket, (struct sockaddr *) &server_address, sizeof(server_address)) == -1) {
        perror("Error binding server socket");
        exit(EXIT_FAILURE);
    }

    // Listen for client connections
    if (listen(server_socket, 10) == -1) {
        perror("Error listening for connections");
        exit(EXIT_FAILURE);
    }

    printf("Server listening on port %d...\n", portNumber);

    pthread_t thread_pool[poolSize];
    int thread_index = 0;

    while (1) {
        // Accept client connection
        struct sockaddr_in client_address;
        socklen_t client_address_size = sizeof(client_address);
        int client_socket = accept(server_socket, (struct sockaddr *) &client_address, &client_address_size);
        if (client_socket == -1) {
            perror("Error accepting client connection");
            exit(EXIT_FAILURE);
        }

        // Create client_info object to pass to the thread
        client_info_t *client_info = malloc(sizeof(client_info_t));
        client_info->client_socket = client_socket;
        client_info->client_address = client_address;
        strcpy(client_info->dir, directory); 

        // Create a thread to handle the client
        printf("Client connected, sending to function..\n");
        if (pthread_create(&thread_pool[thread_index], NULL, handle_client, (void *) client_info) != 0) {
            perror("Error creating thread");
            exit(EXIT_FAILURE);
        }

        // Increment the thread index for the next client
        thread_index = (thread_index + 1) % 10;

        
    }

    for (int i = 0; i < poolSize; i++) {
        if (pthread_join(thread_pool[i], NULL) != 0) {
            perror("Error joining thread");
            exit(EXIT_FAILURE);
        }
    }

    // Close the server socket
    close(server_socket);

    return 0;
}