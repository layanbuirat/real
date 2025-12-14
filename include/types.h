#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>


#define MAX_PATH_LENGTH 1000
#define MAX_SURVIVORS 100
#define MAX_OBSTACLES 1000
#define MAX_ROBOTS 10
#define MAX_WORKERS 10

typedef struct {
    int x;              
    int y;               
    int z;              
    bool is_obstacle;   
    bool has_survivor;  
    int survivor_id;    
    int survivor_priority; 
    int risk_level;     
    bool visited;       
    int heat_level;    
    int co2_level;    
} GridCell;


typedef struct {
    int x;
    int y;
    int z;
} Coordinate3D;


typedef struct {
    int id;
    Coordinate3D location;
    int priority;       
    bool rescued;       
    int detection_time; 
} Survivor;



typedef struct {
    int robot_id;                   
    Coordinate3D *path;             
    int path_length;                
    double fitness;                 
    int survivors_rescued;          
    int coverage;               
    double total_length;           
    double total_risk;              
    double total_priority;       
    bool *survivor_flags;           
    bool valid;                     
    int generation;                 
} Chromosome;



typedef struct {
    Chromosome *individuals;        
    int size;                           
     double avg_fitness;             
    double best_fitness;           
    double worst_fitness;           
    int best_index;              
    int generation_number;          
    bool converged;                 
    int stagnation_counter;        
} Population;

typedef struct {
    GridCell ****cells;             
    int width;                    
    int height;                     
    int depth;                   
    Survivor *survivors;            
    int num_survivors;              
    Coordinate3D start_point;      
    Coordinate3D end_point; 
    int total_cells;              
    int free_cells;                 
    int obstacle_cells;             
    bool initialized;               
} GridMap;

typedef struct {
    int population_size;
    int max_generations;
    double mutation_rate;
    double crossover_rate;
    double elitism_percentage;
    int tournament_size;
    double convergence_threshold;
    int stagnation_generations;
    
    int grid_width;
    int grid_height;
    int grid_depth;
    int start_x, start_y, start_z;
    int end_x, end_y, end_z;
    
    int num_robots;
    int max_path_length;
    double robot_speed;
    
    int num_survivors;
    int survivor_priority_min;
    int survivor_priority_max;
    
    double obstacle_density;
    int max_risk_level;
    
    double weight_survivors;
    double weight_coverage;
    double weight_length;
    double weight_risk;
    double weight_priority;
    
    // معلمات IPC
    int num_worker_processes;
    int shm_grid_key;
    int shm_pop_key;
    int msg_queue_key;
    int sem_key;
    
    int log_level;
    bool save_best_paths;
    bool visualization;
    char results_file[256];
    
    long start_time;
    long end_time;
    int current_generation;
} Configuration;

typedef struct {
    long mtype;                     
    int worker_id;                  
    int task_type;                  
    int start_index;             
    int end_index;                  
    int generation;                 
    int robot_id;                  
    double result;                
    bool done;                      
    char timestamp[64];             
} IPCMessage;

typedef struct {
    GridMap grid_map;               
    Population population;          
    Configuration config;           
    int active_workers;             
    bool shutdown;                  
    int processed_tasks;            
    int total_tasks;             
} SharedMemory;

typedef enum {
    TASK_FITNESS_EVALUATION = 1,
    TASK_CROSSOVER = 2,
    TASK_MUTATION = 3,
    TASK_SELECTION = 4,
    TASK_INITIALIZATION = 5
} TaskType;

typedef enum {
    LOG_ERROR = 0,
    LOG_WARNING = 1,
    LOG_INFO = 2,
    LOG_DEBUG = 3,
    LOG_VERBOSE = 4
} LogLevel;

#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define CLAMP(x, min, max) ((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))

#endif 