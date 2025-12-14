#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#include "../include/genetic.h"
#include "../include/grid.h"
#include "../include/config.h"

// ==============================================
// Function prototypes (if not in headers)
// ==============================================
void log_message(LogLevel level, const char *format, ...);

// ==============================================
// عوامل وراثية إضافية
// ==============================================

// عامل الاقتحام (لزيادة التنوع)
void immigrate(Population *pop, int num_immigrants, const GridMap *grid, 
              int max_path_length) {
    (void)max_path_length;  // Mark parameter as unused to avoid warning
    
    if (!pop || !grid || num_immigrants <= 0) {
        return;
    }
    
    // استبدال أسوأ الأفراد بمهاجرين جدد
    for (int i = 0; i < num_immigrants && i < pop->size; i++) {
        // Simple replacement - find a random index to replace
        int replace_idx = rand() % pop->size;
        
        // Create a simple path instead of using create_random_chromosome
        Chromosome *new_chrom = malloc(sizeof(Chromosome));
        if (!new_chrom) continue;
        
        memset(new_chrom, 0, sizeof(Chromosome));
        new_chrom->robot_id = pop->individuals[replace_idx].robot_id;
        new_chrom->generation = pop->generation_number;
        new_chrom->path_length = 10;  // Simple fixed length
        
        new_chrom->path = malloc(new_chrom->path_length * sizeof(Coordinate3D));
        if (new_chrom->path) {
            // Create a simple straight line path
            for (int j = 0; j < new_chrom->path_length; j++) {
                new_chrom->path[j].x = j % grid->width;
                new_chrom->path[j].y = (j / grid->width) % grid->height;
                new_chrom->path[j].z = 0;
            }
            new_chrom->valid = true;
            
            // Replace the chromosome
            free(pop->individuals[replace_idx].path);
            pop->individuals[replace_idx] = *new_chrom;
        }
        free(new_chrom);
    }
}

// عامل التبريد المحاكي (لتحسين التقارب)
void simulated_annealing(Population *pop, double temperature, 
                        const GridMap *grid, const Configuration *config) {
    if (!pop || !grid || !config || temperature <= 0.0) {
        return;
    }
    
    // تطبيق التبريد المحاكي على بعض الأفراد
    for (int i = 0; i < pop->size; i++) {
        if ((rand() / (double)RAND_MAX) < 0.3) {  // 30% من السكان
            // Create a mutated copy
            Chromosome mutated;
            memcpy(&mutated, &pop->individuals[i], sizeof(Chromosome));
            
            // Copy the path
            if (pop->individuals[i].path && pop->individuals[i].path_length > 0) {
                mutated.path = malloc(pop->individuals[i].path_length * sizeof(Coordinate3D));
                if (mutated.path) {
                    memcpy(mutated.path, pop->individuals[i].path, 
                           pop->individuals[i].path_length * sizeof(Coordinate3D));
                    mutated.path_length = pop->individuals[i].path_length;
                    
                    // Apply mutation (simplified)
                    for (int j = 0; j < mutated.path_length; j++) {
                        if ((rand() / (double)RAND_MAX) < 0.1) {
                            mutated.path[j].x = (mutated.path[j].x + rand() % 3 - 1) % grid->width;
                            if (mutated.path[j].x < 0) mutated.path[j].x = 0;
                        }
                    }
                    
                    // Evaluate the mutated chromosome
                    evaluate_chromosome(&mutated, grid, config);
                    
                    // قبول أو رفض التغيير بناءً على درجة الحرارة
                    double delta_fitness = mutated.fitness - pop->individuals[i].fitness;
                    double probability = exp(delta_fitness / temperature);
                    
                    if (delta_fitness > 0 || (rand() / (double)RAND_MAX) < probability) {
                        // قبول التغيير
                        free(pop->individuals[i].path);
                        pop->individuals[i] = mutated;
                        // Don't free mutated.path - it's now owned by pop->individuals[i]
                        continue;
                    }
                }
                free(mutated.path);
            }
        }
    }
}

// التهجين المتعدد النقاط
bool multi_point_crossover(Chromosome *parent1, Chromosome *parent2, 
                          Chromosome *child1, Chromosome *child2, 
                          int num_points, const GridMap *grid) {
    if (!parent1 || !parent2 || !child1 || !child2 || !grid || num_points <= 0) {
        return false;
    }
    
    int min_length = (parent1->path_length < parent2->path_length) ? 
                     parent1->path_length : parent2->path_length;
    if (min_length <= num_points) {
        return false;
    }
    
    // توليد نقاط التهجين
    int *crossover_points = malloc((num_points + 2) * sizeof(int));
    if (!crossover_points) {
        return false;
    }
    
    crossover_points[0] = 0;
    for (int i = 1; i <= num_points; i++) {
        crossover_points[i] = 1 + (rand() % (min_length - 1));
    }
    crossover_points[num_points + 1] = min_length;
    
    // فرز نقاط التهجين
    for (int i = 0; i <= num_points; i++) {
        for (int j = i + 1; j <= num_points + 1; j++) {
            if (crossover_points[i] > crossover_points[j]) {
                int temp = crossover_points[i];
                crossover_points[i] = crossover_points[j];
                crossover_points[j] = temp;
            }
        }
    }
    
    // تخصيص الذاكرة للأطفال
    child1->path = malloc(parent1->path_length * sizeof(Coordinate3D));
    child2->path = malloc(parent2->path_length * sizeof(Coordinate3D));
    
    if (!child1->path || !child2->path) {
        free(crossover_points);
        if (child1->path) free(child1->path);
        if (child2->path) free(child2->path);
        return false;
    }
    
    // تنفيذ التهجين المتعدد النقاط
    bool take_from_parent1 = true;
    int child1_idx = 0, child2_idx = 0;
    
    for (int segment = 0; segment <= num_points; segment++) {
        int start = crossover_points[segment];
        int end = crossover_points[segment + 1];
        
        for (int i = start; i < end; i++) {
            if (take_from_parent1) {
                if (i < parent1->path_length && child1_idx < parent1->path_length) {
                    child1->path[child1_idx++] = parent1->path[i];
                }
                if (i < parent2->path_length && child2_idx < parent2->path_length) {
                    child2->path[child2_idx++] = parent2->path[i];
                }
            } else {
                if (i < parent2->path_length && child1_idx < parent1->path_length) {
                    child1->path[child1_idx++] = parent2->path[i];
                }
                if (i < parent1->path_length && child2_idx < parent2->path_length) {
                    child2->path[child2_idx++] = parent1->path[i];
                }
            }
        }
        
        take_from_parent1 = !take_from_parent1;
    }
    
    child1->path_length = child1_idx;
    child2->path_length = child2_idx;
    
    free(crossover_points);
    
    // إصلاح المسارات
    // Note: You need to implement repair_path or call it if available
    // repair_path(child1, grid);
    // repair_path(child2, grid);
    
    return true;
}

// عامل إعادة التركيب (لدمج ميزات من عدة آباء)
Chromosome* recombination(Population *pop, int num_parents, 
                         const GridMap *grid, const Configuration *config) {
    (void)config;  // Mark parameter as unused
    
    if (!pop || !grid || num_parents < 2 || num_parents > pop->size) {
        return NULL;
    }
    
    // إنشاء الطفل
    Chromosome *child = malloc(sizeof(Chromosome));
    if (!child) {
        return NULL;
    }
    
    memset(child, 0, sizeof(Chromosome));
    child->robot_id = pop->individuals[0].robot_id;
    
    // اختيار طول المسار من أحد الآباء
    int parent_idx = rand() % pop->size;
    int path_length = pop->individuals[parent_idx].path_length;
    if (path_length <= 0) path_length = 10;
    
    child->path = malloc(path_length * sizeof(Coordinate3D));
    
    if (!child->path) {
        free(child);
        return NULL;
    }
    
    // بناء المسار من أجزاء مختلفة من الآباء
    for (int i = 0; i < path_length; i++) {
        parent_idx = rand() % pop->size;
        if (i < pop->individuals[parent_idx].path_length) {
            child->path[i] = pop->individuals[parent_idx].path[i];
        } else if (i > 0) {
            // إذا كان الأب أقصر، نستخدم الخلية السابقة
            child->path[i] = child->path[i-1];
        } else {
            // أو نقطة البداية
            child->path[i] = grid->start_point;
        }
    }
    
    child->path_length = path_length;
    
    // إصلاح المسار
    // Note: You need to implement repair_path or call it if available
    // repair_path(child, grid);
    
    return child;
}

// عامل التخصص (لتجنب المنافسة بين الروبوتات)
void specialize_robots(Population *robot_pops[], int num_robots, 
                      const GridMap *grid, const Configuration *config) {
    (void)config;  // Mark parameter as unused
    
    if (!robot_pops || !grid || num_robots <= 1) {
        return;
    }
    
    // تحديد مناطق التخصص لكل روبوت
    int area_width = grid->width / num_robots;
    
    for (int robot = 0; robot < num_robots; robot++) {
        if (!robot_pops[robot]) continue;
        
        int start_x = robot * area_width;
        int end_x = (robot == num_robots - 1) ? grid->width : (robot + 1) * area_width;
        
        // مكافأة المسارات التي تبقى في منطقة التخصص
        for (int i = 0; i < robot_pops[robot]->size; i++) {
            int in_specialized_area = 0;
            int total_steps = 0;
            
            for (int j = 0; j < robot_pops[robot]->individuals[i].path_length; j++) {
                int x = robot_pops[robot]->individuals[i].path[j].x;
                if (x >= start_x && x < end_x) {
                    in_specialized_area++;
                }
                total_steps++;
            }
            
            if (total_steps > 0) {
                double specialization_ratio = (double)in_specialized_area / total_steps;
                robot_pops[robot]->individuals[i].fitness *= (1.0 + specialization_ratio * 0.1);
            }
        }
    }
}

// عامل التعاون (لمكافأة المسارات التي تساعد الروبوتات الأخرى)
void encourage_cooperation(Population *robot_pops[], int num_robots, 
                          const GridMap *grid, const Configuration *config) {
    (void)config;  // Mark parameter as unused
    
    if (!robot_pops || !grid || num_robots <= 1) {
        return;
    }
    
    // اكتشاف الناجين الذين تم إنقاذهم من قبل روبوتات متعددة
    bool **survivor_coverage = malloc(num_robots * sizeof(bool*));
    if (!survivor_coverage) return;
    
    for (int i = 0; i < num_robots; i++) {
        survivor_coverage[i] = calloc(grid->num_survivors, sizeof(bool));
    }
    
    // جمع معلومات التغطية
    for (int robot = 0; robot < num_robots; robot++) {
        if (!robot_pops[robot]) continue;
        
        for (int i = 0; i < robot_pops[robot]->size; i++) {
            Chromosome *chrom = &robot_pops[robot]->individuals[i];
            
            for (int j = 0; j < chrom->path_length; j++) {
                // Simplified survivor detection
                int x = chrom->path[j].x;
                int y = chrom->path[j].y;
                int z = chrom->path[j].z;
                
                if (x >= 0 && x < grid->width &&
                    y >= 0 && y < grid->height &&
                    z >= 0 && z < grid->depth) {
                    // Check if cell has survivor (simplified)
                    for (int s = 0; s < grid->num_survivors; s++) {
                        if (grid->survivors[s].location.x == x &&
                            grid->survivors[s].location.y == y &&
                            grid->survivors[s].location.z == z) {
                            survivor_coverage[robot][s] = true;
                        }
                    }
                }
            }
        }
    }
    
    // مكافأة التعاون
    for (int survivor = 0; survivor < grid->num_survivors; survivor++) {
        int covering_robots = 0;
        for (int robot = 0; robot < num_robots; robot++) {
            if (survivor_coverage[robot][survivor]) {
                covering_robots++;
            }
        }
        
        // إذا غطى روبوتان أو أكثر نفس الناجي، فهذا تعاون
        if (covering_robots >= 2) {
            // خفض المكافأة قليلاً لتشجيع التوزيع
            for (int robot = 0; robot < num_robots; robot++) {
                if (survivor_coverage[robot][survivor] && robot_pops[robot]) {
                    for (int i = 0; i < robot_pops[robot]->size; i++) {
                        robot_pops[robot]->individuals[i].fitness *= 0.95;
                    }
                }
            }
        }
    }
    
    // تحرير الذاكرة
    for (int i = 0; i < num_robots; i++) {
        free(survivor_coverage[i]);
    }
    free(survivor_coverage);
}



/*
// Helper function (if not defined elsewhere)
Coordinate3D find_nearest_valid_cell(const GridMap *grid, const Coordinate3D *cell) {
    Coordinate3D result;
    
    if (!grid || !cell) {
        result.x = result.y = result.z = 0;
        return result;
    }
    
    // Simple implementation - return the cell itself if valid, otherwise start point
    if (cell->x >= 0 && cell->x < grid->width &&
        cell->y >= 0 && cell->y < grid->height &&
        cell->z >= 0 && cell->z < grid->depth) {
        result = *cell;
        return result;
    }
    
    // If invalid, return start point
    return grid->start_point;
}



// Helper function for repair_path (simplified)
void repair_path(Chromosome *chrom, const GridMap *grid) {
    if (!chrom || !grid || chrom->path_length == 0) {
        return;
    }
    
    // Ensure first point is start point
    chrom->path[0] = grid->start_point;
    
    // Ensure all points are within bounds
    for (int i = 1; i < chrom->path_length; i++) {
        if (chrom->path[i].x < 0) chrom->path[i].x = 0;
        if (chrom->path[i].x >= grid->width) chrom->path[i].x = grid->width - 1;
        if (chrom->path[i].y < 0) chrom->path[i].y = 0;
        if (chrom->path[i].y >= grid->height) chrom->path[i].y = grid->height - 1;
        if (chrom->path[i].z < 0) chrom->path[i].z = 0;
        if (chrom->path[i].z >= grid->depth) chrom->path[i].z = grid->depth - 1;
    }
    
    chrom->valid = true;
}


*/