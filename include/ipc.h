#ifndef IPC_H
#define IPC_H

#include "types.h"


SharedMemory* init_shared_memory(int shm_key, size_t size);

SharedMemory* attach_shared_memory(int shm_key);

bool detach_shared_memory(SharedMemory *shm);

bool delete_shared_memory(int shm_key);

int create_message_queue(int key);

bool send_message(int msgid, const IPCMessage *msg);

bool receive_message(int msgid, IPCMessage *msg, long msgtype);

bool delete_message_queue(int msgid);

bool init_semaphores(int sem_key, int num_semaphores);

bool semaphore_wait(int semid, int sem_num);

bool semaphore_signal(int semid, int sem_num);

bool delete_semaphores(int semid);

bool create_pipes(int pipes[][2], int num_pipes);

void close_pipes(int pipes[][2], int num_pipes);

bool write_to_pipe(int pipefd, const void *data, size_t size);

bool read_from_pipe(int pipefd, void *data, size_t size);

pid_t* create_worker_processes(int num_workers, 
                              void (*worker_function)(int));

bool terminate_worker_processes(pid_t *pids, int num_workers);

void signal_all_workers(pid_t *pids, int num_workers, int signal);

void wait_for_all_workers(pid_t *pids, int num_workers);

bool init_mailbox_system();

void log_message(LogLevel level, const char *format, ...);

#endif 
