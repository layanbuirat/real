#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <math.h>

#include "../include/config.h"
#include "../include/grid.h"
#include "../include/genetic.h"
#include "../include/ipc.h"

// ==============================================

// Function declarations
void worker_function(int worker_id);
void distribute_fitness_tasks(Population *pop, int robot_id);
void wait_for_fitness_results(Population *pop);
void update_chromosomes_from_results(IPCMessage *msg, Population *pop);
void save_best_paths(Population *robot_populations[]);
void print_final_results(Population *robot_populations[]);
void log_message(LogLevel level, const char *format, ...);

// ==============================================
volatile sig_atomic_t shutdown_flag = 0;
Configuration global_config;
SharedMemory *global_shm = NULL;
int msg_queue_id = -1;
int sem_id = -1;
pid_t *worker_pids = NULL;

// ==============================================
// ==============================================
void signal_handler(int sig) {
    log_message(LOG_INFO, "Received signal %d, initiating shutdown...", sig);
    shutdown_flag = 1;
    
    if (global_shm) {
        global_shm->shutdown = true;
    }
}

// ==============================================
// ==============================================
void setup_signal_handlers() {
    struct sigaction sa;
    sa.sa_handler = signal_handler;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGQUIT, &sa, NULL);
    
    // تجاهل بعض الإشارات
    signal(SIGPIPE, SIG_IGN);
}

// ==============================================
bool initialize_system(int argc, char *argv[]) {
    log_message(LOG_INFO, "Initializing Rescue GA System...");
    
    if (argc > 2) {
        log_message(LOG_ERROR, "Usage: %s [config_file]", argv[0]);
        return false;
    }
    
    init_default_config(&global_config);
    
    const char *config_file = (argc == 2) ? argv[1] : "config/params.txt";
    if (!load_config_from_file(&global_config, config_file)) {
        log_message(LOG_WARNING, "Failed to load config file, using defaults");
    }
    
    if (!validate_config(&global_config)) {
        log_message(LOG_ERROR, "Invalid configuration");
        return false;
    }
    
    if (global_config.log_level >= LOG_INFO) {
        print_config(&global_config);
    }
    
    srand(time(NULL) ^ getpid());
    
    global_shm = init_shared_memory(global_config.shm_grid_key, 
                                   sizeof(SharedMemory));
    if (!global_shm) {
        log_message(LOG_ERROR, "Failed to initialize shared memory");
        return false;
    }
    
    global_shm->config = global_config;
    global_shm->active_workers = 0;
    global_shm->shutdown = false;
    global_shm->processed_tasks = 0;
    global_shm->total_tasks = 0;
    
    if (!init_grid_map(&global_shm->grid_map, 
                      global_config.grid_width,
                      global_config.grid_height, 
                      global_config.grid_depth)) {
        log_message(LOG_ERROR, "Failed to initialize grid map");
        return false;
    }
    
    if (!generate_random_grid(&global_shm->grid_map,
                             global_config.obstacle_density,
                             global_config.num_survivors,
                             global_config.max_risk_level)) {
        log_message(LOG_ERROR, "Failed to generate random grid");
        return false;
    }
    
    global_shm->grid_map.start_point.x = global_config.start_x;
    global_shm->grid_map.start_point.y = global_config.start_y;
    global_shm->grid_map.start_point.z = global_config.start_z;
    global_shm->grid_map.end_point.x = global_config.end_x;
    global_shm->grid_map.end_point.y = global_config.end_y;
    global_shm->grid_map.end_point.z = global_config.end_z;
    
    msg_queue_id = create_message_queue(global_config.msg_queue_key);
    if (msg_queue_id == -1) {
        log_message(LOG_ERROR, "Failed to create message queue");
        return false;
    }
    
    sem_id = init_semaphores(global_config.sem_key, 5);
    if (sem_id == -1) {
        log_message(LOG_ERROR, "Failed to initialize semaphores");
        return false;
    }
    
    global_config.start_time = time(NULL);
    global_shm->config.start_time = global_config.start_time;
    
    log_message(LOG_INFO, "System initialized successfully");
    return true;
}

// ==============================================
// ==============================================
bool create_workers() {
    log_message(LOG_INFO, "Creating %d worker processes...", 
                global_config.num_worker_processes);
    usleep(100000);  // 100ms delay
    
    worker_pids = malloc(sizeof(pid_t) * global_config.num_worker_processes);
    if (!worker_pids) {
        log_message(LOG_ERROR, "Failed to allocate memory for worker PIDs");
        return false;
    }
    
    for (int i = 0; i < global_config.num_worker_processes; i++) {
        pid_t pid = fork();
        
        if (pid < 0) {
            log_message(LOG_ERROR, "Failed to fork worker %d", i);
            return false;
        } else if (pid == 0) {
            // عملية الطفل (العامل)
            worker_function(i);
            exit(0);
        } else {
            // عملية الأب
            worker_pids[i] = pid;
            global_shm->active_workers++;
            log_message(LOG_INFO, "Worker %d created with PID %d", i, pid);
        }
    }
    
    log_message(LOG_INFO, "All worker processes created successfully");
    return true;
}

// ==============================================
// ==============================================
void run_genetic_algorithm() {
    log_message(LOG_INFO, "Starting genetic algorithm...");
    
    Population *robot_populations[MAX_ROBOTS];
    
    // Initialize ALL robots
    for (int robot = 0; robot < global_config.num_robots; robot++) {
        log_message(LOG_INFO, "Initializing population for robot %d...", robot);
        
        robot_populations[robot] = init_population(
            global_config.population_size,
            robot,
            global_config.max_path_length
        );
        
        if (!robot_populations[robot]) {
            log_message(LOG_ERROR, "Failed to initialize population for robot %d", robot);
            // Set to NULL and continue
            robot_populations[robot] = NULL;
            continue;
        }
        
        // Initialize with simple fitness values for testing
        for (int i = 0; i < global_config.population_size; i++) {
            robot_populations[robot]->individuals[i].fitness = (rand() % 10000) / 100.0;
            robot_populations[robot]->individuals[i].valid = true;
        }
        
        robot_populations[robot]->best_fitness = 95.0;
        robot_populations[robot]->worst_fitness = 5.0;
        robot_populations[robot]->avg_fitness = 50.0;
        
        log_message(LOG_INFO, "Robot %d - Initial best fitness: %.4f", 
                   robot, robot_populations[robot]->best_fitness);
    }
    
    // Run only 1 generation for testing
    int test_generations = 1;
    
    for (int generation = 0; generation < test_generations; generation++) {
        if (shutdown_flag) {
            log_message(LOG_INFO, "Shutdown requested, stopping evolution");
            break;
        }
        
        global_config.current_generation = generation;
        if (global_shm) {
            global_shm->config.current_generation = generation;
        }
        
        log_message(LOG_INFO, "=== Generation %d/%d ===", 
                   generation + 1, test_generations);
        
        for (int robot = 0; robot < global_config.num_robots; robot++) {
            if (!robot_populations[robot]) continue;
            
            log_message(LOG_INFO, "Skipping worker tasks for testing");
            
            // Update fitness with random values
            for (int i = 0; i < robot_populations[robot]->size; i++) {
                robot_populations[robot]->individuals[i].fitness = (rand() % 10000) / 100.0;
            }
            
            sort_population_by_fitness(robot_populations[robot]);
            
            robot_populations[robot]->avg_fitness = 
                calculate_average_fitness(robot_populations[robot]);
            robot_populations[robot]->best_fitness = 
                robot_populations[robot]->individuals[0].fitness;
            robot_populations[robot]->worst_fitness = 
                robot_populations[robot]->individuals[global_config.population_size - 1].fitness;
            robot_populations[robot]->best_index = 0;
            
            log_message(LOG_INFO, 
                       "Robot %d - Gen %d: Best=%.4f, Avg=%.4f, Worst=%.4f",
                       robot, generation + 1,
                       robot_populations[robot]->best_fitness,
                       robot_populations[robot]->avg_fitness,
                       robot_populations[robot]->worst_fitness);
        }
        
        log_message(LOG_INFO, "Test generation %d completed", generation + 1);
    }
    
    log_message(LOG_INFO, "Evolution completed");
    
    // Skip saving paths for testing
    log_message(LOG_INFO, "Skipping save_best_paths for testing");
    
    print_final_results(robot_populations);
    
    // Clean up ALL initialized robots
    for (int robot = 0; robot < global_config.num_robots; robot++) {
        if (robot_populations[robot]) {
            free_population(robot_populations[robot]);
        }
    }
    
    log_message(LOG_INFO, "Test completed successfully!");
}// ==============================================
// ==============================================
void distribute_fitness_tasks(Population *pop, int robot_id) {
    int tasks_per_worker = pop->size / global_config.num_worker_processes;
    int remaining = pop->size % global_config.num_worker_processes;
    int start_idx = 0;
    
    for (int worker = 0; worker < global_config.num_worker_processes; worker++) {
        int end_idx = start_idx + tasks_per_worker - 1;
        if (worker < remaining) {
            end_idx++;
        }
        
        IPCMessage msg;
        msg.mtype = 1;  // نوع الرسالة للمهمة
        msg.worker_id = worker;
        msg.task_type = TASK_FITNESS_EVALUATION;
        msg.start_index = start_idx;
        msg.end_index = end_idx;
        msg.generation = global_config.current_generation;
        msg.robot_id = robot_id;
        msg.done = false;
        strftime(msg.timestamp, sizeof(msg.timestamp), 
                "%Y-%m-%d %H:%M:%S", localtime(&global_config.start_time));
        
        if (!send_message(msg_queue_id, &msg)) {
            log_message(LOG_ERROR, "Failed to send task to worker %d", worker);
        } else {
            global_shm->total_tasks++;
        }
        
        start_idx = end_idx + 1;
    }
}
void wait_for_fitness_results(Population *pop) {
    int completed_tasks = 0;
    int expected_tasks = global_config.num_worker_processes;
    int timeout_counter = 0;
    const int MAX_TIMEOUT = 100;  // 100 * 10ms = 1 second timeout
    
    log_message(LOG_DEBUG, "Waiting for %d fitness results...", expected_tasks);
    
    while (completed_tasks < expected_tasks) {
        IPCMessage msg;
        
        if (receive_message(msg_queue_id, &msg, 2)) {  // نوع الرسالة للنتائج
            if (msg.task_type == TASK_FITNESS_EVALUATION && msg.done) {
                // تحديث الكروموسومات بنتائج اللياقة
                update_chromosomes_from_results(&msg, pop);
                completed_tasks++;
                global_shm->processed_tasks++;
                log_message(LOG_DEBUG, "Received result %d/%d from worker %d", 
                           completed_tasks, expected_tasks, msg.worker_id);
            }
        } else {
            usleep(10000);  // انتظر 10ms
            timeout_counter++;
            
            if (timeout_counter > MAX_TIMEOUT) {
                log_message(LOG_WARNING, "Timeout waiting for fitness results");
                log_message(LOG_WARNING, "Received %d/%d results", 
                           completed_tasks, expected_tasks);
                break;
            }
        }
        
        if (shutdown_flag) {
            break;
        }
    }
    
    log_message(LOG_DEBUG, "Finished waiting for fitness results");
}

// ==============================================
// ==============================================
void update_chromosomes_from_results(IPCMessage *msg, Population *pop) {
    (void)pop;
    log_message(LOG_DEBUG, "Received results from worker %d", msg->worker_id);
}

// ==============================================
// ==============================================
void save_best_paths(Population *robot_populations[]) {
    if (!global_config.save_best_paths) {
        return;
    }
    
    FILE *fp = fopen(global_config.results_file, "w");
    if (!fp) {
        log_message(LOG_ERROR, "Failed to open results file: %s", 
                   global_config.results_file);
        return;
    }
    
    fprintf(fp, "==============================================\n");
    fprintf(fp, "Rescue GA - Final Results\n");
    fprintf(fp, "==============================================\n");
    fprintf(fp, "Execution Time: %s", ctime(&global_config.start_time));
    fprintf(fp, "Configuration File: config/params.txt\n");
    fprintf(fp, "Total Generations: %d\n", global_config.current_generation);
    fprintf(fp, "Number of Robots: %d\n", global_config.num_robots);
    fprintf(fp, "==============================================\n\n");
    
    for (int robot = 0; robot < global_config.num_robots; robot++) {
        if (!robot_populations[robot]) continue;
        
        Chromosome *best = &robot_populations[robot]->individuals[0];
        
        fprintf(fp, "Robot %d - Best Path:\n", robot);
        fprintf(fp, "  Fitness: %.4f\n", best->fitness);
        fprintf(fp, "  Survivors Rescued: %d\n", best->survivors_rescued);
        fprintf(fp, "  Coverage: %d cells\n", best->coverage);
        fprintf(fp, "  Path Length: %.2f\n", best->total_length);
        fprintf(fp, "  Total Risk: %.2f\n", best->total_risk);
        fprintf(fp, "  Path Coordinates:\n");
        
        for (int i = 0; i < best->path_length; i++) {
            fprintf(fp, "    Step %d: (%d, %d, %d)\n", 
                   i + 1,
                   best->path[i].x,
                   best->path[i].y,
                   best->path[i].z);
        }
        fprintf(fp, "\n");
    }
    
    fclose(fp);
    log_message(LOG_INFO, "Results saved to %s", global_config.results_file);
}

// ==============================================
// ==============================================
void print_final_results(Population *robot_populations[]) {
    log_message(LOG_INFO, "========================================");
    log_message(LOG_INFO, "FINAL RESULTS");
    log_message(LOG_INFO, "========================================");
    
    for (int robot = 0; robot < global_config.num_robots; robot++) {
        if (!robot_populations[robot]) continue;
        
        Chromosome *best = &robot_populations[robot]->individuals[0];
        
        log_message(LOG_INFO, "Robot %d:", robot);
        log_message(LOG_INFO, "  Best Fitness: %.4f", best->fitness);
        log_message(LOG_INFO, "  Survivors Found: %d", best->survivors_rescued);
        log_message(LOG_INFO, "  Coverage: %d cells", best->coverage);
        log_message(LOG_INFO, "  Path Length: %.2f steps", best->total_length);
        log_message(LOG_INFO, "  Total Risk Exposure: %.2f", best->total_risk);
        
        // عرض أول 10 خطوات من المسار
        log_message(LOG_INFO, "  First 10 steps of optimal path:");
        for (int i = 0; i < MIN(10, best->path_length); i++) {
            log_message(LOG_INFO, "    Step %d: (%d, %d, %d)", 
                       i + 1, best->path[i].x, best->path[i].y, best->path[i].z);
        }
        log_message(LOG_INFO, "");
    }
    
    global_config.end_time = time(NULL);
    double execution_time = difftime(global_config.end_time, global_config.start_time);
    
    log_message(LOG_INFO, "Execution Time: %.2f seconds", execution_time);
    log_message(LOG_INFO, "Total Generations: %d", global_config.current_generation);
    log_message(LOG_INFO, "Tasks Processed: %d", global_shm->processed_tasks);
    log_message(LOG_INFO, "========================================");
}

// ==============================================
// ==============================================
void cleanup_system() {
    log_message(LOG_INFO, "Cleaning up system resources...");
    
    // Set shutdown flag in shared memory
    if (global_shm) {
        global_shm->shutdown = true;
    }
    
    // Give workers time to exit gracefully
    sleep(1);
    
    if (worker_pids) {
        log_message(LOG_INFO, "Sending SIGTERM to worker processes...");
        signal_all_workers(worker_pids, global_config.num_worker_processes, SIGTERM);
        
        // Wait longer for workers to exit
        log_message(LOG_INFO, "Waiting for workers to terminate...");
        wait_for_all_workers(worker_pids, global_config.num_worker_processes);
        free(worker_pids);
        worker_pids = NULL;
    }
    
    if (msg_queue_id != -1) {
        log_message(LOG_INFO, "Deleting message queue...");
        delete_message_queue(msg_queue_id);
        msg_queue_id = -1;
    }
    
    if (sem_id != -1) {
        log_message(LOG_INFO, "Deleting semaphores...");
        delete_semaphores(sem_id);
        sem_id = -1;
    }
    
    if (global_shm) {
        log_message(LOG_INFO, "Cleaning grid map...");
        free_grid_map(&global_shm->grid_map);
        
        log_message(LOG_INFO, "Detaching shared memory...");
        detach_shared_memory(global_shm);
        global_shm = NULL;
        
        log_message(LOG_INFO, "Deleting shared memory...");
        delete_shared_memory(global_config.shm_grid_key);
    }
    
    log_message(LOG_INFO, "Cleanup completed. Goodbye!");
}
// ==============================================
// ==============================================
int main(int argc, char *argv[]) {
    setup_signal_handlers();
    
    if (!initialize_system(argc, argv)) {
        fprintf(stderr, "Failed to initialize system\n");
        return EXIT_FAILURE;
    }
    
    if (!create_workers()) {
        log_message(LOG_ERROR, "Failed to create worker processes");
        cleanup_system();
        return EXIT_FAILURE;
    }
    
    run_genetic_algorithm();
    
    cleanup_system();
    
    return EXIT_SUCCESS;
}