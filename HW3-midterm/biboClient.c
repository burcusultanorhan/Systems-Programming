#include <stdio.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>


int main(int argc, char *argv[])
{

    if (argc != 3)
    {
        printf("Invalid input.\n");
        exit(1);
    }

    char *command = argv[1];
    char *pid = argv[2];

    pid_t curPid = getpid();
    char myPid[1024];
    sprintf(myPid, "%d", getpid());

    int client_to_server;
    char myfifo[256];
    strcpy(myfifo, "/tmp/client_to_server_fifo");
    char str[BUFSIZ];
    char client_fifo_name[BUFSIZ];
    sprintf(client_fifo_name, "%s%s", "/tmp/client_to_server_",myPid);
    char client_fifo_name2[BUFSIZ];
    sprintf(client_fifo_name2, "%s%s", "/tmp/server_to_client_",myPid);

    int unique_client_to_server;
    int unique_server_to_client;
    umask(0);
    mkfifo(client_fifo_name, 0777);
    mkfifo(client_fifo_name2, 0777);



    char serverOutput[1024];


    printf("Waiting for Que.. Connection established:\n");
    //fflush(stdout);
    
    client_to_server = open(myfifo, O_WRONLY | O_APPEND, 0777);
    if(client_to_server == -1) {
        perror("fifo open");
    }
    write(client_to_server, myPid, strlen(myPid));
    close(client_to_server);


    while(1){
        printf("Enter command: ");
        fgets(str, sizeof(str), stdin);
        
        unique_client_to_server = open(client_fifo_name, O_WRONLY);
        write(unique_client_to_server, str, sizeof(str));
        close(unique_client_to_server);


        if (strncmp("killServer",str, 10)==0 || strncmp("quit",str,4)==0)
        {
            printf("Terminating..\n");
            
            break;
        }

        unique_server_to_client = open(client_fifo_name2, O_RDONLY);
        read(unique_server_to_client, serverOutput, sizeof(serverOutput));
        close(unique_server_to_client);

        printf("%s\n", serverOutput);


        memset(str, 0, sizeof(str));
        memset(serverOutput, 0, sizeof(serverOutput));
    }

    close(client_to_server);
    close(unique_client_to_server);
    close(unique_server_to_client);

     return 0;
}