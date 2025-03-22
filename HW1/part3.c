#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include "part2.h"

int dup(int oldfd);
int dup2(int oldfd, int newfd);

int main(){

    int fd, copyfd;
    off_t offset;
    off_t copyOffset;

    //Opened the file with create and read write mode
    fd = open("part3test1.txt", O_CREAT | O_RDWR, 0644);
    if (fd == -1) {
        perror("FILE COULD NOT OPEN\n");
        return -1;
    }

    //From now on, i will do some random activities on the file
    //Just to play with the offset 
    write(fd, "This is part3test1.txt\n", 23);

    //Offset change
    offset = lseek(fd, 8, SEEK_SET);
    if(offset == -1){
        perror("INVALID OFFSET\n");
        return -1;
    }
    
    //Duplicate the file descriptor
    copyfd = dup(fd);

    write(copyfd, "This is part3test1.txt also\n", 28);

    //Offset change
    offset = lseek(fd, 5, SEEK_SET);
    if(offset == -1){
        perror("INVALID OFFSET\n");
        return -1;
    }
    

    //Final values of offsets
    offset = lseek(fd, 0, SEEK_CUR);
    copyOffset = lseek(copyfd, 0, SEEK_CUR);

    printf("Offset of the original fd: %ld\n", offset);
    printf("Offset of the duplicated fd: %ld\n", copyOffset);
    
    
    if(offset == copyOffset){

        printf("VERIFIED MATCHING OFFSETS\n");

    }

    else{

        printf("FILE OFFSETS DO NOT MATCH\n");

    }

    return 0;

}