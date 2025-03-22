#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/time.h>
#include <signal.h>

#define BUFFER_SIZE 100

typedef struct {
    int source_fd;
    int destination_fd;
    char source_path[256];
    char destination_path[256];
} FilePair;

typedef struct {
    FilePair buffer[BUFFER_SIZE];
    int in;
    int out;
    int count;
    int size;
    pthread_mutex_t mutex;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;
} Buffer;

Buffer buffer;
pthread_t producer_thread;
pthread_t* consumer_threads;
int num_consumers;
int done_flag = 0;
int num_files_copied = 0;
int num_directories_copied = 0;
long long total_bytes_copied = 0;

void* producer(void* arg);
void* consumer(void* arg);
void copy_directory(const char* source_path, const char* destination_path);

void handle_signal(int signum) {
    if (signum == SIGINT) {
    
        done_flag = 1;

        pthread_cond_broadcast(&buffer.not_empty);
    
        pthread_cancel(producer_thread);

        pthread_join(producer_thread, NULL);

        for (int i = 0; i < num_consumers; i++) {
            pthread_cancel(consumer_threads[i]);
        }

        for (int i = 0; i < num_consumers; i++) {
            pthread_join(consumer_threads[i], NULL);
        }

        printf("Program terminated by SIGINT signal.\n");
        exit(0);
    }
}

int main(int argc, char* argv[]) {
    if (argc != 5) {
        printf("Usage: ./pCp <buffer_size> <num_consumers> <source_dir> <destination_dir>\n");
        return 1;
    }

    int buffer_size = atoi(argv[1]);
    int num_consumers = atoi(argv[2]);
    const char* source_dir = argv[3];
    const char* destination_dir = argv[4];

    buffer.count = 0;
    buffer.in = 0;
    buffer.out = 0;
    buffer.size = buffer_size;
    pthread_mutex_init(&buffer.mutex, NULL);
    pthread_cond_init(&buffer.not_full, NULL);
    pthread_cond_init(&buffer.not_empty, NULL);

    struct timeval start_time, end_time;
    gettimeofday(&start_time, NULL);

    if (pthread_create(&producer_thread, NULL, producer, (void*)argv) != 0) {
        perror("Failed to create producer thread");
        return 1;
    }

    consumer_threads = (pthread_t*)malloc(num_consumers * sizeof(pthread_t));
    if (consumer_threads == NULL) {
        perror("Failed to allocate memory for consumer threads");
        return 1;
    }

    int i;
    for (i = 0; i < num_consumers; i++) {
        if (pthread_create(&consumer_threads[i], NULL, consumer, NULL) != 0) {
            perror("Failed to create consumer thread");
            return 1;
        }
    }

    pthread_join(producer_thread, NULL);
    for (i = 0; i < num_consumers; i++) {
        pthread_join(consumer_threads[i], NULL);
    }

    gettimeofday(&end_time, NULL);
    long long time_passed = (end_time.tv_sec - start_time.tv_sec) * 1000000LL +
                             (end_time.tv_usec - start_time.tv_usec);
    printf("Total time taken: %lld microseconds\n", time_passed);
    printf("Number of files copied: %d\n", num_files_copied);
    printf("Number of directories copied: %d\n", num_directories_copied);
    printf("Total bytes copied: %lld\n", total_bytes_copied);

    pthread_mutex_destroy(&buffer.mutex);
    pthread_cond_destroy(&buffer.not_full);
    pthread_cond_destroy(&buffer.not_empty);
    free(consumer_threads);

    return 0;
}

void* producer(void* arg) {
    char** args = (char**)arg;
    const char* source_dir = args[3];
    const char* destination_dir = args[4];
    
    copy_directory(source_dir, destination_dir);
    
    done_flag = 1;
    pthread_cond_broadcast(&buffer.not_empty);

    return NULL;
}

void* consumer(void* arg) {
    while (1) {
        pthread_mutex_lock(&buffer.mutex);
        
        while (buffer.count == 0 && !done_flag) {
            pthread_cond_wait(&buffer.not_empty, &buffer.mutex);
        }
        
        if (buffer.count == 0 && done_flag) {
            pthread_mutex_unlock(&buffer.mutex);
            break;
        }
        
        FilePair file_pair = buffer.buffer[buffer.out];
        buffer.out = (buffer.out + 1) % buffer.size;
        buffer.count--;
        
        pthread_cond_signal(&buffer.not_full);
        pthread_mutex_unlock(&buffer.mutex);
        
        int source_fd = file_pair.source_fd;
        int destination_fd = file_pair.destination_fd;
        char* source_path = file_pair.source_path;
        char* destination_path = file_pair.destination_path;

        char buffer[4096];
        ssize_t bytes_read;
        ssize_t bytes_written;

        while ((bytes_read = read(source_fd, buffer, sizeof(buffer))) > 0) {
            bytes_written = write(destination_fd, buffer, bytes_read);
            if (bytes_written == -1) {
                perror("Failed to write to destination file");
                break;
            }
            total_bytes_copied += bytes_written;
        }

        if (bytes_read == -1) {
            perror("Failed to read from source file");
        }

        close(source_fd);
        close(destination_fd);
        
        printf("Copied file: %s\n", source_path);
        num_files_copied++;
    }
    
    return NULL;
}

void copy_directory(const char* source_path, const char* destination_path) {
    DIR* source_dir = opendir(source_path);
    if (source_dir == NULL) {
        perror("Failed to open source directory");
        return;
    }

    char source_file_path[512];
    char destination_file_path[512];

    mkdir(destination_path, 0777); 

    struct dirent* entry;
    while ((entry = readdir(source_dir)) != NULL) {
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            
            snprintf(source_file_path, sizeof(source_file_path), "%s/%s", source_path, entry->d_name);
            snprintf(destination_file_path, sizeof(destination_file_path), "%s/%s", destination_path, entry->d_name);

            struct stat filestat;
            if (lstat(source_file_path, &filestat) == -1) {
                perror("Failed to get file status");
                continue;
            }

            if (S_ISDIR(filestat.st_mode)) {
                num_directories_copied++;
                copy_directory(source_file_path, destination_file_path);

            }else if (S_ISFIFO(filestat.st_mode)) {
                
                int source_fd = open(source_file_path, O_RDONLY);
                if (source_fd == -1) {
                    perror("Failed to open source FIFO");
                    return;
                }

                int destination_fd = mkfifo(destination_file_path, O_RDONLY | O_NONBLOCK);
                if (destination_fd == -1) {
                    perror("Failed to open destination FIFO");
                    close(source_fd);
                    return;
                }

            } 
            
            else {
                int source_fd = open(source_file_path, O_RDONLY);
                if (source_fd == -1) {
                    perror("Failed to open source file");
                    continue;
                }

                int destination_fd = open(destination_file_path, O_WRONLY | O_CREAT | O_TRUNC, filestat.st_mode);
                if (destination_fd == -1) {
                    perror("Failed to open destination file");
                    close(source_fd);
                    continue;
                }

                FilePair file_pair;
                file_pair.source_fd = source_fd;
                file_pair.destination_fd = destination_fd;
                strcpy(file_pair.source_path, source_file_path);
                strcpy(file_pair.destination_path, destination_file_path);

                pthread_mutex_lock(&buffer.mutex);
    
                while (buffer.count == buffer.size) {
                    pthread_cond_wait(&buffer.not_full, &buffer.mutex);
                }
                
                buffer.buffer[buffer.in] = file_pair;
                buffer.in = (buffer.in + 1) % buffer.size;
                buffer.count++;
                
                pthread_cond_signal(&buffer.not_empty);
                pthread_mutex_unlock(&buffer.mutex);
            }
        }
    }

    closedir(source_dir);
}