#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>

void main(int argc, char *argv[]){

    char* fileName;
    int numBytes;
    int omitO_APPEND;

    //If there are less than 3 or more than 4 arguments, that means invalid input
    if(argc < 3 || argc > 4){

        perror("INVALID NUMBER OF COMMAND LINE ARGUMENTS\n");
        exit(1);

    }

    
    //Second command line argument is the file name
    fileName = argv[1];
    //Third command line argument is num-bytes
    numBytes = atoi(argv[2]);

    if(numBytes < 1){

        perror("INVALID NUMBER OF BYTES\n");
        exit(1);
        
    }

    //If there is a fourth argument and it's x, then O_APPEND should be omitted 
    if(argc == 4 && argv[3][0] == 'x'){

        omitO_APPEND = 1;
    }

    //If there is a fourth argument and it's not x, then it is invalid input
    else if(argc == 4 && argv[3][0] != 'x'){

        perror("INVALID INPUT\n");

        exit(1);
    }

    //Else, O_APPEND should be used
    else{

        omitO_APPEND = 0;
    }


    //If O_APPEND is not to be omitted
    if(omitO_APPEND == 0){
        
        //File is opened with given name, in append, create and write mode
        int fd1 = open(fileName, O_APPEND | O_CREAT | O_WRONLY, 0644);

        if (fd1 == -1) {

            perror("INVALID FILE DESCRIPTOR\n");
            exit(1);

        }


        //Byte is written num-bytes times
        for(int i=0; i<numBytes; i++){

            write(fd1, "B", 1);

        }

        close(fd1);
    }

    //If O_APPEND is to be omitted
    else if(omitO_APPEND == 1){

        //File is opened with given name, in create and write mode
        int fd2 = open(fileName, O_CREAT | O_WRONLY, 0644);

        if (fd2 == -1) {
            perror("INVALID FILE DESCRIPTOR\n");
            exit(1);
        }


        //Byte is written num-bytes times with offset is seek each time
        for(int j=0; j<numBytes; j++){

            off_t offset = lseek(fd2, 0, SEEK_END);
            if(offset == -1){
                perror("INVALID OFFSET\n");
                exit(1);
            }

            write(fd2, "B", 1);

        }

        close(fd2);

    }
}