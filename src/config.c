// src/config.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "../include/config.h"
#include "../include/types.h"

// ==============================================
// Initialize configuration with default values
// ==============================================
void init_default_config(Configuration *config) {
    if (!config) return;
    
    memset(config, 0, sizeof(Configuration));
    
    // Genetic Algorithm Parameters
    config->population_size = 50;
    config->max_generations = 100;
    config->mutation_rate = 0.1;
    config->crossover_rate = 0.8;
    config->elitism_percentage = 10.0;
    config->tournament_size = 3;
    config->convergence_threshold = 0.001;
    config->stagnation_generations = 10;
    
    // Grid Configuration
    config->grid_width = 20;
    config->grid_height = 20;
    config->grid_depth = 3;
    config->start_x = 0;
    config->start_y = 0;
    config->start_z = 0;
    config->end_x = 19;
    config->end_y = 19;
    config->end_z = 2;
    
    // Robot Configuration
    config->num_robots = 2;
    config->max_path_length = 100;
    config->robot_speed = 1.0;
    
    // Survivor Configuration
    config->num_survivors = 10;
    config->survivor_priority_min = 1;
    config->survivor_priority_max = 10;
    
    // Environment Configuration
    config->obstacle_density = 0.3;
    config->max_risk_level = 10;
    
    // Fitness Weights
    config->weight_survivors = 10.0;
    config->weight_coverage = 1.0;
    config->weight_length = 0.5;
    config->weight_risk = 0.1;
    config->weight_priority = 2.0;
    
    // IPC Configuration
    config->num_worker_processes = 4;
    config->shm_grid_key = 1234;
    config->shm_pop_key = 5678;
    config->msg_queue_key = 9012;
    config->sem_key = 3456;
    
    // Logging and Output
    config->log_level = LOG_INFO;
    config->save_best_paths = true;
    config->visualization = false;
    strcpy(config->results_file, "results.txt");
}

// ==============================================
// Load configuration from file
// ==============================================
bool load_config_from_file(Configuration *config, const char *filename) {
    if (!config || !filename) {
        return false;
    }
    
    FILE *file = fopen(filename, "r");
    if (!file) {
        return false;
    }
    
    char line[256];
    while (fgets(line, sizeof(line), file)) {
        // Skip comments and empty lines
        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        
        // Parse key-value pair
        char key[100], value[100];
        if (sscanf(line, "%99[^=]=%99[^\n]", key, value) == 2) {
            // Trim whitespace
            char *key_trim = key;
            while (*key_trim == ' ') key_trim++;
            char *key_end = key_trim + strlen(key_trim) - 1;
            while (key_end > key_trim && *key_end == ' ') key_end--;
            *(key_end + 1) = '\0';
            
            char *value_trim = value;
            while (*value_trim == ' ') value_trim++;
            char *value_end = value_trim + strlen(value_trim) - 1;
            while (value_end > value_trim && *value_end == ' ') value_end--;
            *(value_end + 1) = '\0';
            
            // Set configuration value
            if (strcmp(key_trim, "grid_width") == 0) {
                config->grid_width = atoi(value_trim);
            } else if (strcmp(key_trim, "grid_height") == 0) {
                config->grid_height = atoi(value_trim);
            } else if (strcmp(key_trim, "grid_depth") == 0) {
                config->grid_depth = atoi(value_trim);
            } else if (strcmp(key_trim, "population_size") == 0) {
                config->population_size = atoi(value_trim);
            } else if (strcmp(key_trim, "max_generations") == 0) {
                config->max_generations = atoi(value_trim);
            } else if (strcmp(key_trim, "mutation_rate") == 0) {
                config->mutation_rate = atof(value_trim);
            } else if (strcmp(key_trim, "crossover_rate") == 0) {
                config->crossover_rate = atof(value_trim);
            } else if (strcmp(key_trim, "elitism_percentage") == 0) {
                config->elitism_percentage = atof(value_trim);
            } else if (strcmp(key_trim, "num_robots") == 0) {
                config->num_robots = atoi(value_trim);
            } else if (strcmp(key_trim, "num_worker_processes") == 0) {
                config->num_worker_processes = atoi(value_trim);
            } else if (strcmp(key_trim, "log_level") == 0) {
                config->log_level = atoi(value_trim);
            }
            // Add more parameters as needed
        }
    }
    
    fclose(file);
    return true;
}

// ==============================================
// Validate configuration
// ==============================================
bool validate_config(const Configuration *config) {
    if (!config) {
        return false;
    }
    
    // Basic validation
    if (config->grid_width <= 0 || config->grid_height <= 0 || config->grid_depth <= 0) {
        return false;
    }
    
    if (config->population_size <= 0 || config->max_generations <= 0) {
        return false;
    }
    
    if (config->mutation_rate < 0.0 || config->mutation_rate > 1.0) {
        return false;
    }
    
    if (config->crossover_rate < 0.0 || config->crossover_rate > 1.0) {
        return false;
    }
    
    if (config->num_robots <= 0 || config->num_worker_processes <= 0) {
        return false;
    }
    
    return true;
}

// ==============================================
// Print configuration
// ==============================================
void print_config(const Configuration *config) {
    if (!config) {
        return;
    }
    
    printf("\n=== Configuration ===\n");
    printf("Grid: %dx%dx%d\n", config->grid_width, config->grid_height, config->grid_depth);
    printf("Population: %d individuals\n", config->population_size);
    printf("Generations: %d max\n", config->max_generations);
    printf("Mutation Rate: %.2f\n", config->mutation_rate);
    printf("Crossover Rate: %.2f\n", config->crossover_rate);
    printf("Elitism: %.1f%%\n", config->elitism_percentage);
    printf("Robots: %d\n", config->num_robots);
    printf("Workers: %d processes\n", config->num_worker_processes);
    printf("Log Level: %d\n", config->log_level);
    printf("====================\n\n");
}
