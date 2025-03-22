#include "myqueue.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>
#include <signal.h>

node_t *head = NULL;
node_t *tail = NULL;

// Separate queue to store client PIDs
node_t *pid_queue_head = NULL;
node_t *pid_queue_tail = NULL;

void enqueue(client_info_t client_info)
{
    node_t *new_node = malloc(sizeof(node_t));
    new_node->client_infos.client_pid = client_info.client_pid;
    
    strcpy(new_node->client_infos.client_fifo_path, client_info.client_fifo_path);
    new_node->next = NULL;
    if (tail == NULL)
        head = new_node;
    else
        tail->next = new_node;
    tail = new_node;

    // Add the client PID to the separate PID queue
    node_t *pid_node = malloc(sizeof(node_t));
    pid_node->client_infos.client_pid = client_info.client_pid;
    pid_node->next = NULL;
    if (pid_queue_tail == NULL)
        pid_queue_head = pid_node;
    else
        pid_queue_tail->next = pid_node;
    pid_queue_tail = pid_node;
}

client_info_t *dequeue()
{
    if (head == NULL)
    {
        return NULL;
    }
    else
    {
        client_info_t *result = malloc(sizeof(client_info_t));
        *result = head->client_infos;
        node_t *temp = head;
        head = head->next;
        if (head == NULL)
        {
            tail = NULL;
        }
        free(temp);
        return result;
    }
}

void traverseAndKill()
{
    node_t *current = pid_queue_head;
    while (current != NULL)
    {
        kill(current->client_infos.client_pid, SIGUSR1);
        current = current->next;
    }
}

