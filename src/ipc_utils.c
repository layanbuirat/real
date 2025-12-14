#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <stdarg.h>

#include "../include/ipc.h"
#include "../include/config.h"

// ==============================================
// تهيئة الذاكرة المشتركة
// ==============================================
SharedMemory* init_shared_memory(int shm_key, size_t size) {
    // إنشاء مقطع الذاكرة المشتركة
    int shmid = shmget(shm_key, size, IPC_CREAT | 0666);
    if (shmid == -1) {
        log_message(LOG_ERROR, "Failed to create shared memory: %s", strerror(errno));
        return NULL;
    }
    
    // إرفاق الذاكرة المشتركة
    SharedMemory *shm = (SharedMemory*)shmat(shmid, NULL, 0);
    if (shm == (void*)-1) {
        log_message(LOG_ERROR, "Failed to attach shared memory: %s", strerror(errno));
        return NULL;
    }
    
    log_message(LOG_INFO, "Shared memory initialized with key %d, shmid %d", 
               shm_key, shmid);
    
    return shm;
}

// ==============================================
// إرفاق الذاكرة المشتركة
// ==============================================
SharedMemory* attach_shared_memory(int shm_key) {
    int shmid = shmget(shm_key, 0, 0);
    if (shmid == -1) {
        log_message(LOG_ERROR, "Failed to get shared memory: %s", strerror(errno));
        return NULL;
    }
    
    SharedMemory *shm = (SharedMemory*)shmat(shmid, NULL, 0);
    if (shm == (void*)-1) {
        log_message(LOG_ERROR, "Failed to attach shared memory: %s", strerror(errno));
        return NULL;
    }
    
    return shm;
}

// ==============================================
// فصل الذاكرة المشتركة
// ==============================================
bool detach_shared_memory(SharedMemory *shm) {
    if (!shm) {
        return false;
    }
    
    if (shmdt(shm) == -1) {
        log_message(LOG_ERROR, "Failed to detach shared memory: %s", strerror(errno));
        return false;
    }
    
    return true;
}

// ==============================================
// حذف الذاكرة المشتركة
// ==============================================
bool delete_shared_memory(int shm_key) {
    int shmid = shmget(shm_key, 0, 0);
    if (shmid == -1) {
        return false;
    }
    
    if (shmctl(shmid, IPC_RMID, NULL) == -1) {
        log_message(LOG_ERROR, "Failed to delete shared memory: %s", strerror(errno));
        return false;
    }
    
    log_message(LOG_INFO, "Shared memory with key %d deleted", shm_key);
    return true;
}

// ==============================================
// إنشاء قائمة انتظار الرسائل
// ==============================================
int create_message_queue(int key) {
    int msgid = msgget(key, IPC_CREAT | 0666);
    if (msgid == -1) {
        log_message(LOG_ERROR, "Failed to create message queue: %s", strerror(errno));
        return -1;
    }
    
    log_message(LOG_INFO, "Message queue created with key %d, msgid %d", key, msgid);
    return msgid;
}

// ==============================================
// إرسال رسالة
// ==============================================
bool send_message(int msgid, const IPCMessage *msg) {
    if (msgid == -1 || !msg) {
        return false;
    }
    
    if (msgsnd(msgid, msg, sizeof(IPCMessage) - sizeof(long), 0) == -1) {
        log_message(LOG_ERROR, "Failed to send message: %s", strerror(errno));
        return false;
    }
    
    return true;
}

// ==============================================
// استقبال رسالة
// ==============================================
bool receive_message(int msgid, IPCMessage *msg, long msgtype) {
    if (msgid == -1 || !msg) {
        return false;
    }
    
    ssize_t bytes = msgrcv(msgid, msg, sizeof(IPCMessage) - sizeof(long), 
                          msgtype, IPC_NOWAIT);
    
    if (bytes == -1) {
        if (errno != ENOMSG) {
            log_message(LOG_ERROR, "Failed to receive message: %s", strerror(errno));
        }
        return false;
    }
    
    return true;
}

// ==============================================
// حذف قائمة انتظار الرسائل
// ==============================================
bool delete_message_queue(int msgid) {
    if (msgid == -1) {
        return false;
    }
    
    if (msgctl(msgid, IPC_RMID, NULL) == -1) {
        log_message(LOG_ERROR, "Failed to delete message queue: %s", strerror(errno));
        return false;
    }
    
    log_message(LOG_INFO, "Message queue deleted");
    return true;
}

// ==============================================
// إنشاء وتهيئة المفاتيح
// ==============================================
bool init_semaphores(int sem_key, int num_semaphores) {
    // إنشاء مجموعة المفاتيح
    int semid = semget(sem_key, num_semaphores, IPC_CREAT | 0666);
    if (semid == -1) {
        log_message(LOG_ERROR, "Failed to create semaphores: %s", strerror(errno));
        return -1;
    }
    
    // تهيئة جميع المفاتيح بقيمة 1
    union semun {
        int val;
        struct semid_ds *buf;
        unsigned short *array;
    } arg;
    
    unsigned short *values = malloc(num_semaphores * sizeof(unsigned short));
    if (!values) {
        return -1;
    }
    
    for (int i = 0; i < num_semaphores; i++) {
        values[i] = 1;
    }
    
    arg.array = values;
    if (semctl(semid, 0, SETALL, arg) == -1) {
        free(values);
        log_message(LOG_ERROR, "Failed to initialize semaphores: %s", strerror(errno));
        return -1;
    }
    
    free(values);
    log_message(LOG_INFO, "Semaphores initialized with key %d, semid %d", 
               sem_key, semid);
    
    return semid;
}

// ==============================================
// طلب المفتاح (P operation)
// ==============================================
bool semaphore_wait(int semid, int sem_num) {
    struct sembuf op;
    op.sem_num = sem_num;
    op.sem_op = -1;  // Decrement
    op.sem_flg = 0;
    
    if (semop(semid, &op, 1) == -1) {
        log_message(LOG_ERROR, "Semaphore wait failed: %s", strerror(errno));
        return false;
    }
    
    return true;
}

// ==============================================
// إطلاق المفتاح (V operation)
// ==============================================
bool semaphore_signal(int semid, int sem_num) {
    struct sembuf op;
    op.sem_num = sem_num;
    op.sem_op = 1;  // Increment
    op.sem_flg = 0;
    
    if (semop(semid, &op, 1) == -1) {
        log_message(LOG_ERROR, "Semaphore signal failed: %s", strerror(errno));
        return false;
    }
    
    return true;
}

// ==============================================
// حذف المفاتيح
// ==============================================
bool delete_semaphores(int semid) {
    if (semid == -1) {
        return false;
    }
    
    // Check if semaphore still exists
    struct semid_ds buf;
    if (semctl(semid, 0, IPC_STAT, &buf) == -1) {
        // Semaphore doesn't exist or already deleted
        return true;
    }
    
    if (semctl(semid, 0, IPC_RMID) == -1) {
        log_message(LOG_ERROR, "Failed to delete semaphores: %s", strerror(errno));
        return false;
    }
    
    log_message(LOG_INFO, "Semaphores deleted");
    return true;
}
// ==============================================
// إنشاء أنابيب للاتصال
// ==============================================
bool create_pipes(int pipes[][2], int num_pipes) {
    if (!pipes || num_pipes <= 0) {
        return false;
    }
    
    for (int i = 0; i < num_pipes; i++) {
        if (pipe(pipes[i]) == -1) {
            log_message(LOG_ERROR, "Failed to create pipe %d: %s", i, strerror(errno));
            
            // إغلاق الأنابيب التي تم إنشاؤها بالفعل
            for (int j = 0; j < i; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }
            
            return false;
        }
    }
    
    log_message(LOG_INFO, "Created %d pipes", num_pipes);
    return true;
}

// ==============================================
// إغلاق الأنابيب
// ==============================================
void close_pipes(int pipes[][2], int num_pipes) {
    if (!pipes || num_pipes <= 0) {
        return;
    }
    
    for (int i = 0; i < num_pipes; i++) {
        if (pipes[i][0] != -1) {
            close(pipes[i][0]);
        }
        if (pipes[i][1] != -1) {
            close(pipes[i][1]);
        }
    }
}

// ==============================================
// كتابة بيانات إلى الأنبوب
// ==============================================
bool write_to_pipe(int pipefd, const void *data, size_t size) {
    if (pipefd == -1 || !data || size == 0) {
        return false;
    }
    
    ssize_t bytes_written = write(pipefd, data, size);
    if (bytes_written == -1) {
        log_message(LOG_ERROR, "Failed to write to pipe: %s", strerror(errno));
        return false;
    }
    
    if ((size_t)bytes_written != size) {
        log_message(LOG_WARNING, "Partial write to pipe: %zd of %zu bytes", 
                   bytes_written, size);
        return false;
    }
    
    return true;
}

// ==============================================
// قراءة بيانات من الأنبوب
// ==============================================
bool read_from_pipe(int pipefd, void *data, size_t size) {
    if (pipefd == -1 || !data || size == 0) {
        return false;
    }
    
    ssize_t bytes_read = read(pipefd, data, size);
    if (bytes_read == -1) {
        log_message(LOG_ERROR, "Failed to read from pipe: %s", strerror(errno));
        return false;
    }
    
    if ((size_t)bytes_read != size) {
        log_message(LOG_WARNING, "Partial read from pipe: %zd of %zu bytes", 
                   bytes_read, size);
        return false;
    }
    
    return true;
}

// ==============================================
// إنشاء عمليات العمال
// ==============================================
pid_t* create_worker_processes(int num_workers, 
                              void (*worker_function)(int)) {
    if (num_workers <= 0 || !worker_function) {
        return NULL;
    }
    
    pid_t *pids = malloc(num_workers * sizeof(pid_t));
    if (!pids) {
        log_message(LOG_ERROR, "Failed to allocate memory for worker PIDs");
        return NULL;
    }
    
    for (int i = 0; i < num_workers; i++) {
        pid_t pid = fork();
        
        if (pid < 0) {
            log_message(LOG_ERROR, "Failed to fork worker %d: %s", i, strerror(errno));
            
            // إنهاء العمليات التي تم إنشاؤها بالفعل
            for (int j = 0; j < i; j++) {
                kill(pids[j], SIGTERM);
                waitpid(pids[j], NULL, 0);
            }
            
            free(pids);
            return NULL;
        } else if (pid == 0) {
            // عملية الطفل (العامل)
            worker_function(i);
            exit(EXIT_SUCCESS);
        } else {
            // عملية الأب
            pids[i] = pid;
            log_message(LOG_INFO, "Created worker %d with PID %d", i, pid);
        }
    }
    
    log_message(LOG_INFO, "All %d worker processes created successfully", num_workers);
    return pids;
}

// ==============================================
// إنهاء عمليات العمال
// ==============================================
bool terminate_worker_processes(pid_t *pids, int num_workers) {
    if (!pids || num_workers <= 0) {
        return false;
    }
    
    log_message(LOG_INFO, "Terminating %d worker processes", num_workers);
    
    // إرسال إشارة إنهاء للعمال
    for (int i = 0; i < num_workers; i++) {
        if (pids[i] > 0) {
            kill(pids[i], SIGTERM);
        }
    }
    
    // الانتظار حتى انتهاء جميع العمال
    for (int i = 0; i < num_workers; i++) {
        if (pids[i] > 0) {
            waitpid(pids[i], NULL, 0);
        }
    }
    
    log_message(LOG_INFO, "All worker processes terminated");
    return true;
}

// ==============================================
// إرسال إشارة إلى جميع العمال
// ==============================================
void signal_all_workers(pid_t *pids, int num_workers, int signal) {
    if (!pids || num_workers <= 0) {
        return;
    }
    
    for (int i = 0; i < num_workers; i++) {
        if (pids[i] > 0) {
            kill(pids[i], signal);
        }
    }
}

// ==============================================
// ==============================================
void wait_for_all_workers(pid_t *pids, int num_workers) {
    if (!pids || num_workers <= 0) {
        return;
    }
    
    for (int i = 0; i < num_workers; i++) {
        if (pids[i] > 0) {
            int status;
            waitpid(pids[i], &status, 0);
            
            if (WIFEXITED(status)) {
                log_message(LOG_DEBUG, "Worker %d exited with status %d", 
                           i, WEXITSTATUS(status));
            } else if (WIFSIGNALED(status)) {
                log_message(LOG_DEBUG, "Worker %d terminated by signal %d", 
                           i, WTERMSIG(status));
            }
        }
    }
}

// ==============================================
// ==============================================
bool init_mailbox_system() {
    
    log_message(LOG_INFO, "Initializing mailbox system");
    
    // إنشاء مجلد للبريد
    if (system("mkdir -p /tmp/rescue_ga_mailbox 2>/dev/null") != 0) {
        log_message(LOG_WARNING, "Failed to create mailbox directory");
        return false;
    }
    
    return true;
}

// ==============================================
// ==============================================
void log_message(LogLevel level, const char *format, ...) {
    static LogLevel global_log_level = LOG_INFO;
    
    if (level > global_log_level) {
        return;
    }
    
    const char *level_str[] = {"ERROR", "WARNING", "INFO", "DEBUG", "VERBOSE"};
    const char *level_colors[] = {"\033[1;31m", "\033[1;33m", "\033[1;32m", 
                                  "\033[1;36m", "\033[1;37m"};
    
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char timestamp[20];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);
    
    printf("%s[%s] [%s]\033[0m ", level_colors[level], timestamp, level_str[level]);
    
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    
    printf("\n");
    
    FILE *log_file = fopen("rescue_ga.log", "a");
    if (log_file) {
        fprintf(log_file, "[%s] [%s] ", timestamp, level_str[level]);
        va_start(args, format);
        vfprintf(log_file, format, args);
        va_end(args);
        fprintf(log_file, "\n");
        fclose(log_file);
    }
}