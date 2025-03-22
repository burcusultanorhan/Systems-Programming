#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <string.h>
#include <sys/ipc.h>
#include <signal.h>
#include <sys/shm.h>

#define MAX_COMMAND_SIZE 100
#define FIFO_PATH_TEMPLATE "/tmp/client%d_fifo"
#define SERVER_FIFO_PATH_TEMPLATE "/tmp/server%d_fifo"
#define SHM_KEY_TEMPLATE 9876
#define BUFFER_SIZE 1024

int shmid;
int *isFull;
char client_fifo_path[256] = "";

volatile sig_atomic_t sig = 0;
void sigHandler(int signo)
{
    if (signo == SIGINT || signo == SIGTERM || signo == SIGTSTP)
    {
        sig = 1;
        char response[BUFFER_SIZE];
        printf("SIGINT has been received. Goodbye.\n");
        int client_fifo_fd = open(client_fifo_path, O_WRONLY);
        if (client_fifo_fd == -1)
        {
            perror("Error opening client FIFO");
            exit(1);
        }
        // Send command to server through client FIFO
        write(client_fifo_fd, "quit", strlen("quit"));
        if (close(client_fifo_fd) == -1)
        {
            perror("Error closing client FIFO");
            exit(1);
        }
        client_fifo_fd = open(client_fifo_path, O_RDONLY);
        if (client_fifo_fd == -1)
        {
            perror("Error opening client FIFO");
            exit(1);
        }
        // Read response from server
        read(client_fifo_fd, response, sizeof(response));

        if (close(client_fifo_fd) == -1)
        {
            perror("Error closing client FIFO");
            exit(1);
        }
        exit(1);
    }
    else if (signo == SIGUSR1)
    {
        printf("Server is terminated. Exiting...\n");
        exit(1);
    }
    
}

int main(int argc, char const *argv[])
{
    char buffer[BUFFER_SIZE];
    char *establish_connection = "Connection established.\n";
    int client_pid = getpid();

    if (argc < 3)
    {
        fprintf(stderr, "Usage: %s <Connect/tryConnect> ServerPID\n", argv[0]);
        exit(1);
    }

    char server_fifo_path[256];
    int server_pid = atoi(argv[2]);
    sprintf(server_fifo_path, SERVER_FIFO_PATH_TEMPLATE, server_pid);

    struct sigaction act;
    act.sa_handler = &sigHandler;
    act.sa_flags = 0;
    sigemptyset(&act.sa_mask);
    sigaddset(&act.sa_mask, SIGINT);
    sigaddset(&act.sa_mask, SIGTSTP);
    sigaddset(&act.sa_mask, SIGTERM);
    sigaddset(&act.sa_mask, SIGUSR1);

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
    if (sigaction(SIGUSR1, &act, NULL) == -1)
    {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }
    key_t shm_key = SHM_KEY_TEMPLATE + server_pid;
    // Attach to the shared memory segment
    shmid = shmget(shm_key, sizeof(int), 0666);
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

    if (strcmp(argv[1], "tryconnect") == 0)
    {
        if (*isFull == 1)
        {
            printf("The server queue is full. Exiting...\n");
            exit(1);
        }
    }

    sprintf(client_fifo_path, FIFO_PATH_TEMPLATE, client_pid);
    printf("Waiting for queue... ");
    fflush(stdout);

    // Create client FIFO
    if (mkfifo(client_fifo_path, 0666) == -1)
    {
        perror("Failed to create client FIFO");
        exit(1);
    }

    int server_fifo_fd = open(server_fifo_path, O_WRONLY);
    if (server_fifo_fd == -1)
    {
        perror("Error opening server FIFO");
        exit(1);
    }

    char request[BUFFER_SIZE] = "";
    char response[BUFFER_SIZE] = "";
    int client_fifo_fd;

    // Send request to server FIFO
    sprintf(request, "%s %d", client_fifo_path, client_pid);
    write(server_fifo_fd, request, strlen(request));

    close(server_fifo_fd);

    // Open client FIFO for reading and writing
    client_fifo_fd = open(client_fifo_path, O_RDONLY);
    if (client_fifo_fd == -1)
    {
        perror("Error opening client FIFO");
        exit(1);
    }

    // Read response from server

    read(client_fifo_fd, response, sizeof(response));

    if (close(client_fifo_fd) == -1)
    {
        perror("Error closing client FIFO");
        exit(1);
    }

    if (strncmp(establish_connection, response, strlen(establish_connection)) == 0)
    {
        printf("Connection established.\n");
        fflush(stdout);
        while (1)
        {
            memset(request, 0, sizeof(request));
            memset(response, 0, sizeof(response));
            memset(buffer, 0, sizeof(buffer));
            printf("Enter comment: ");
            fgets(request, sizeof(request), stdin);

            // Remove trailing newline
            request[strcspn(request, "\n")] = '\0';

            // Open client FIFO for reading and writing
            client_fifo_fd = open(client_fifo_path, O_WRONLY);
            if (client_fifo_fd == -1)
            {
                perror("Error opening client FIFO");
                exit(1);
            }
            // Send command to server through client FIFO
            write(client_fifo_fd, request, strlen(request));
            if (close(client_fifo_fd) == -1)
            {
                perror("Error closing client FIFO");
                exit(1);
            }
            if (strncmp(request, "readF", 5) == 0)
            {
                client_fifo_fd = open(client_fifo_path, O_RDONLY);
                if (client_fifo_fd == -1)
                {
                    perror("Error opening client FIFO");
                    exit(1);
                }
                ssize_t bytesRead;
                while ((bytesRead = read(client_fifo_fd, buffer, BUFFER_SIZE)) > 0)
                {
                    // Process the received data
                    // You can write it to a file or display it on the console, for example.
                    // For simplicity, we'll just write it to the standard output.
                    write(STDOUT_FILENO, buffer, bytesRead);
                }
                if (close(client_fifo_fd) == -1)
                {
                    perror("Error closing client FIFO");
                    exit(1);
                }
            }
            else
            {
                client_fifo_fd = open(client_fifo_path, O_RDONLY);
                if (client_fifo_fd == -1)
                {
                    perror("Error opening client FIFO");
                    exit(1);
                }
                // Read response from server
                read(client_fifo_fd, response, sizeof(response));

                if (close(client_fifo_fd) == -1)
                {
                    perror("Error closing client FIFO");
                    exit(1);
                }
                if (strcmp(response, "quit") == 0)
                {
                    printf("Goodbye.");
                    break;
                }
                printf("%s\n", response);
            }
        }
    }

    close(client_fifo_fd);

    // Remove client FIFO
    unlink(client_fifo_path);

    return 0;
}
