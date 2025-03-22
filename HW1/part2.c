#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "part2.h"

int dup(int oldfd);
int dup2(int oldfd, int newfd);

//I've written two functions below and i used main function for testing these functions
int main(){

    //File is opened in create, write and apppend mode
    int fd = open("part2test1.txt", O_CREAT | O_WRONLY | O_APPEND, 0644);
    if (fd == -1) {
        perror("FILE COULD NOT OPEN\n");
        return -1;
    }

    //File descriptor is copied with dup()
    int copyfd = dup(fd);
          
    
    //String is written to the file with original descriptor
    write(fd,"This is part2test1.txt\n", 23);
    //String is written to the file with duplicated descriptor
    write(copyfd,"This is part2test1.txt also\n", 28);

    //They will be written to the same file as i've shown in the report with screen shots


    //Same process goes with dup2() test
    int fd2 = open("part2test2.txt", O_CREAT | O_WRONLY | O_APPEND, 0644);

    if (fd2 == -1) {
        perror("INVALID FILE DESCRIPTOR\n");
        return -1;
    }

    int copyfd2 = dup2(fd2,1);
          
  
    write(fd2,"This is part2test2.txt\n", 23);
    write(copyfd2,"This is part2test2.txt also\n", 28);  

}

int dup(int oldfd){

    if(oldfd < 0){

        perror("INVALID FILE DESCRIPTOR INPUT\n");
        return -1;

    }

    //oldfd is duplicated with fcntl() with F_DUPFD mode
    int newfd = fcntl(oldfd, F_DUPFD, 0);

    return newfd;

}

int dup2(int oldfd, int newfd){

    //File descriptors cannot be less than 0, so if that occurs thats an error
    if(oldfd < 0 || newfd <0){

        perror("INVALID FILE DESCRIPTOR INPUT\n");
        return -1;

    }

    //If oldfd is equal to newfd, we should check oldfd's validation
    if(oldfd == newfd){

        //If fcntl() doesnt get success result, that means oldfd is not valid and we should return error
        if(!fcntl(oldfd, F_GETFL)){

            errno = EBADF;

            return -1;

        }

        else{

            //If oldfd is valid and equal to newfd, then we can simply return newfd 
            return newfd;

        }

    }

    //If oldfd is not equal to newfd, we create validfd with functl(), 
    //this time the third argument is set as newfd since that is the wanted fd

    int validfd = fcntl(oldfd, F_DUPFD, newfd);

    if(validfd < 0){

        perror("INVALID NEW FILE DESCRIPTOR\n");
        return -1;
    }

    return validfd;

}