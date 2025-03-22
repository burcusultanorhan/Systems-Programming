#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/wait.h>
#include <ctype.h>
#include <time.h>
#include <signal.h>
#include <errno.h>

void sigintHandler(int sig) {
    printf("SIGINT signal.\n");
    return;
}

void sigtermHandler(int sig) {
    printf("SIGTERM signal.\n");
    return;
}

int main() {
    char input[1024], *commands[20], *command, filename[100];
    int commandNum = 0;
    int pipes[19][2], i, j, status;
    pid_t pid;
    FILE *filePointer;
    time_t timestamp;
    struct tm *timeInfo;

    while (1) {

        if(!(signal(SIGINT, sigintHandler) == SIG_ERR || (SIGTERM, sigtermHandler) == SIG_ERR)){

            fflush(stdout);

            printf("$ ");
            if (fgets(input, 1024, stdin) == NULL) {
                break;
            }

            input[strcspn(input, "\n")] = '\0';

            if(strcmp(input, ":q") == 0){
                break;
            }



            command = strtok(input, "|");
            while (command != NULL) {

                while(isspace(command[0])){

                    for(int x=0; x<strlen(command)-1; x++){
                        
                        command[x] = command[x+1];
                    }
                    command[strlen(command)-1] = '\0';
                }

                while(isspace(command[strlen(command)-1])){
        
                    command[strlen(command)-1] = '\0';
                }
                
                commands[commandNum++] = command;
                command = strtok(NULL, "|");
                
            }

            

            for (i=0; i<commandNum; i++) {


                if (i+1 < commandNum && pipe(pipes[i]) == -1) {
                    perror("pipe");
                    return 1;
                }

                pid = fork();
                if (pid == -1) {
                    perror("fork");
                    return 1;
                }
                else if (pid == 0) { 
                    if (i > 0) {
                        dup2(pipes[i-1][0], STDIN_FILENO);
                        close(pipes[i-1][0]);
                        close(pipes[i-1][1]);
                    }
                  
                    if (i < commandNum-1) {
                        dup2(pipes[i][1], STDOUT_FILENO);
                        close(pipes[i][0]);
                        close(pipes[i][1]);
                    }
                    
                    
                    if (execl("/bin/bash", "sh", "-c", commands[i], (char *) NULL) == -1) {
                        if (errno == ENOENT) {
                            printf("The specified file does not exist.\n");
                        } else if (errno == EACCES) {
                            printf("Permission denied.\n");
                        } else {
                            printf("Unknown error.\n");
                        }
                        exit(EXIT_FAILURE);
                    }

                    exit(1);

                }
                else {  
                    if (i > 0) {
                        close(pipes[i-1][0]);
                        close(pipes[i-1][1]);
                    }
                }

                time(&timestamp);
                timeInfo = localtime(&timestamp);
                strftime(filename, sizeof(filename), "%Y-%m-%d_%H-%M-%S.log", timeInfo);

                filePointer = fopen(filename, "a");
                if (filePointer == NULL) {
                    perror("fopen");
                    exit(EXIT_FAILURE);
                }

                if(fprintf(filePointer, "PID of the process:%d \nCommand of the process:%s\n", pid, commands[i])<0){
                    perror("fprintf");
                    exit(EXIT_FAILURE);
                }

                if(fclose(filePointer) != 0){
                    perror("fclose");
                    exit(EXIT_FAILURE);
                }
            }

            for (i = 0; i+1 < commandNum; i++) {
                close(pipes[i][0]);
                close(pipes[i][1]);
            }


            for (i = 0; i < commandNum; i++) {
                if (waitpid(-1, &status, 0) == -1) {
                    perror("waitpid");
                    return 1;
                }
            }


            memset(commands, 0, sizeof(commands));
            commandNum = 0;
        }
    }
    return 0;
}