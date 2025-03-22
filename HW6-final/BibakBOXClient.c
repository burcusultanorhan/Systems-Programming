#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <time.h>
#include <signal.h>
#include <sys/types.h>
#include <time.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/mman.h>

#define SERVER_IP "127.0.0.1"
#define BUFFER_SIZE 2048


int client_socket;

typedef struct {
    char filename[BUFFER_SIZE];
    char content[BUFFER_SIZE];
    char filepath[BUFFER_SIZE];
    int is_in_subdir;
    struct stat filestamp;
} file_struct_t;

void handle_signal(int signal) {
    // Terminate all connected clients

    file_struct_t file_struct;

    strcpy(file_struct.filename, "sigint");

    send(client_socket, &file_struct, sizeof(file_struct), 0);
    
    close(client_socket);

    printf("Client terminated.\n");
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

void log_file_activity(const char* client_directory, const char* action, const char* filename) {
    char log_directory[256];
    snprintf(log_directory, sizeof(log_directory), "%s/logs", client_directory);
    mkdir(log_directory, 0777);

    char log_file[256];
    snprintf(log_file, sizeof(log_file), "%s/activity.log", log_directory);

    time_t now;
    time(&now);
    char timestamp[20];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", localtime(&now));

    FILE* f = fopen(log_file, "a");
    if (f != NULL) {
        fprintf(f, "%s - %s: %s\n", timestamp, action, filename);
        fclose(f);
    }
}


void server_to_client(int client_socket, const char *dirName, const char* clientDir) {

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
            printf("\nServer terminated\nClient terminating...\n");
            close(client_socket);
            exit(0);
        }else {
            if(file_struct.is_in_subdir){
                
                snprintf(filePath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s", dirName, file_struct.filepath);
                mkdir(filePath, 0777);
                
                snprintf(filePath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s/%s", dirName, file_struct.filepath, file_struct.filename);
                
            }
            else{
            // Check if the file already exists in the server's directory
                snprintf(filePath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s", dirName, file_struct.filename);
            }

            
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
                log_file_activity(clientDir, "CREATED\n", file_struct.filename);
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
                            log_file_activity(clientDir, "UPDATED\n", file_struct.filename);
                        }
                    }

                    fclose(file);
            }
        }
    }
}

void client_to_server(int client_socket, const char *dirName, const char *clientDir) {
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
            snprintf(filePath, BUFFER_SIZE - strlen(dirName) - 2, "%s/%s", clientDir, entry->d_name);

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
            client_to_server(client_socket, subDirPath, clientDir); // Recursively process subdirectory
        }
    }

    file_struct_t file_struct;
    memset(&file_struct, 0, sizeof(file_struct));

    strcpy(file_struct.filename, "notfile");
    strcpy(file_struct.content, "notfile");

    ssize_t bytesSent = send(client_socket, &file_struct, sizeof(file_struct), 0);

    closedir(dir);

}

int main(int argc, char *argv[]) {
    signal(SIGINT, handle_signal);
    
    if (argc != 3) {
        printf("Usage: ./client [dirName] [portnumber]\n");
        return 0;
    }

    char *dirName = argv[1];
    int portNumber = atoi(argv[2]);

    
    struct sockaddr_in server_address;

    // Create client socket
    client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket == -1) {
        perror("Error creating client socket");
        exit(EXIT_FAILURE);
    }

    // Set server address
    server_address.sin_family = AF_INET;
    server_address.sin_addr.s_addr = inet_addr(SERVER_IP);
    server_address.sin_port = htons(portNumber);

    // Connect to the server
    if (connect(client_socket, (struct sockaddr *) &server_address, sizeof(server_address)) == -1) {
        perror("Error connecting to the server");
        exit(EXIT_FAILURE);
    }

    while(1){
        // Synchronize the client's directory with the server
        server_to_client(client_socket, dirName, dirName);
        
        client_to_server(client_socket, dirName, dirName);
        
        sleep(5);
    
    }

    // Close the client socket
    close(client_socket);

    return 0;
}