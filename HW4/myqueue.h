#ifndef MYQUEUE_H_
#define MYQUEUE_H_

struct client_info
{
    int client_pid;
    char client_fifo_path[256];
};
typedef struct client_info client_info_t;

struct node
{
    struct node* next;
    struct client_info client_infos;
};
typedef struct node node_t;

void enqueue(client_info_t client_info);
client_info_t *dequeue();
void traverseAndKill();

#endif