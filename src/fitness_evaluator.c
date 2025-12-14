#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <time.h>
#include <math.h>
#include <stdarg.h>
#include <errno.h> 

#include "../include/ipc.h"
#include "../include/genetic.h"
#include "../include/config.h"
#include "../include/grid.h"
#include "../include/types.h"

// ==============================================
// External declarations
// ==============================================
extern Configuration global_config;
int semid = -1;

// ==============================================
// Function prototypes
// ==============================================
void process_fitness_task(int worker_id, IPCMessage *task_msg, 
                         SharedMemory *shm, int msgid);
void process_crossover_task(int worker_id, IPCMessage *task_msg, 
                           SharedMemory *shm, int msgid);
void process_mutation_task(int worker_id, IPCMessage *task_msg, 
                          SharedMemory *shm, int msgid);

// ==============================================
// معالجة مهمة تقييم اللياقة
// ==============================================
void process_fitness_task(int worker_id, IPCMessage *task_msg, 
                         SharedMemory *shm, int msgid) {
    (void)shm;  // Mark as unused
    
    printf("Worker %d: Processing fitness task for robot %d, generation %d\n",
           worker_id, task_msg->robot_id, task_msg->generation);
    
    // Simulate work
    usleep(10000);  // 10ms
    
    // Send dummy response
    IPCMessage result_msg;
    result_msg.mtype = 2;
    result_msg.worker_id = worker_id;
    result_msg.task_type = TASK_FITNESS_EVALUATION;
    result_msg.done = true;
    result_msg.result = 50.0 + (rand() % 50);
    
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    strftime(result_msg.timestamp, sizeof(result_msg.timestamp), 
            "%Y-%m-%d %H:%M:%S", tm_info);
    
    msgsnd(msgid, &result_msg, sizeof(IPCMessage) - sizeof(long), 0);
}

// ==============================================
// معالجة مهمة التهجين
// ==============================================
void process_crossover_task(int worker_id, IPCMessage *task_msg, 
                           SharedMemory *shm, int msgid) {
    (void)task_msg;  // Mark as unused
    (void)shm;       // Mark as unused
    
    printf("Worker %d: Processing crossover task\n", worker_id);
    
    // Simulate work
    usleep(50000);  // 50ms
    
    IPCMessage result_msg;
    result_msg.mtype = 2;
    result_msg.worker_id = worker_id;
    result_msg.task_type = TASK_CROSSOVER;
    result_msg.done = true;
    result_msg.result = 0.0;
    
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    strftime(result_msg.timestamp, sizeof(result_msg.timestamp), 
            "%Y-%m-%d %H:%M:%S", tm_info);
    
    msgsnd(msgid, &result_msg, sizeof(IPCMessage) - sizeof(long), 0);
}

// ==============================================
// معالجة مهمة الطفرة
// ==============================================
void process_mutation_task(int worker_id, IPCMessage *task_msg, 
                          SharedMemory *shm, int msgid) {
    (void)task_msg;  // Mark as unused
    (void)shm;       // Mark as unused
    
    printf("Worker %d: Processing mutation task\n", worker_id);
    
    // Simulate work
    usleep(30000);  // 30ms
    
    IPCMessage result_msg;
    result_msg.mtype = 2;
    result_msg.worker_id = worker_id;
    result_msg.task_type = TASK_MUTATION;
    result_msg.done = true;
    result_msg.result = 0.0;
    
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    strftime(result_msg.timestamp, sizeof(result_msg.timestamp), 
            "%Y-%m-%d %H:%M:%S", tm_info);
    
    msgsnd(msgid, &result_msg, sizeof(IPCMessage) - sizeof(long), 0);
}

// ==============================================
// دالة العامل لتقييم اللياقة
// ==============================================
void worker_function(int worker_id) {
    printf("Worker %d (PID: %d) started\n", worker_id, getpid());
    
    // إرفاق الذاكرة المشتركة للحصول على التكوين
    SharedMemory *shm = attach_shared_memory(1234);  // Use the actual key
    if (!shm) {
        printf("Worker %d: Failed to attach shared memory\n", worker_id);
        exit(EXIT_FAILURE);
    }
    
    // استخدام المفاتيح من التكوين
    int msg_key = shm->config.msg_queue_key;
    int sem_key = shm->config.sem_key;
    
    // الحصول على معرف قائمة انتظار الرسائل
    int msgid = msgget(msg_key, 0666);
    if (msgid == -1) {
        printf("Worker %d: Failed to connect to message queue (key: %d)\n", 
               worker_id, msg_key);
        printf("Error: %s\n", strerror(errno));
        detach_shared_memory(shm);
        exit(EXIT_FAILURE);
    }
    
    semid = semget(sem_key, 5, 0666);
    if (semid == -1) {
        printf("Worker %d: Failed to connect to semaphores (key: %d)\n", 
               worker_id, sem_key);
        printf("Error: %s\n", strerror(errno));
        detach_shared_memory(shm);
        exit(EXIT_FAILURE);
    }
    
    printf("Worker %d: Connected to IPC (msgid: %d, semid: %d)\n", 
           worker_id, msgid, semid);
    
    // حلقة العمل الرئيسية
    printf("Worker %d: Starting main loop\n", worker_id);
    while (!shm->shutdown) {
        IPCMessage task_msg;
        
        // استقبال المهمة من قائمة الانتظار
        ssize_t bytes = msgrcv(msgid, &task_msg, sizeof(IPCMessage) - sizeof(long), 1, IPC_NOWAIT);
        
        if (bytes != -1) {
            printf("Worker %d: Received message type %ld, task_type %d\n", 
                   worker_id, task_msg.mtype, task_msg.task_type);
            
            if (task_msg.task_type == TASK_FITNESS_EVALUATION) {
                process_fitness_task(worker_id, &task_msg, shm, msgid);
            } else if (task_msg.task_type == TASK_CROSSOVER) {
                process_crossover_task(worker_id, &task_msg, shm, msgid);
            } else if (task_msg.task_type == TASK_MUTATION) {
                process_mutation_task(worker_id, &task_msg, shm, msgid);
            }
        } else {
            // No message, check shutdown flag
            if (shm->shutdown) {
                printf("Worker %d: Shutdown flag detected, exiting\n", worker_id);
                break;
            }
            usleep(100000);  // 100ms sleep
        }
    }
    
    printf("Worker %d shutting down\n", worker_id);
    
    // فصل الذاكرة المشتركة
    detach_shared_memory(shm);
    
    exit(EXIT_SUCCESS);
}