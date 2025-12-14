#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "../include/genetic.h"
#include "../include/grid.h"
#include "../include/config.h"



// Function prototypes for functions defined later in this file
bool copy_chromosome_data(const Chromosome *src, Chromosome *dest);
bool perform_crossover_operation(const Chromosome *parent1, const Chromosome *parent2,
                                Chromosome *child1, Chromosome *child2,
                                int crossover_point, const GridMap *grid);
bool mutate(Chromosome *chrom, double mutation_rate, const GridMap *grid);
void mutate_displacement(Chromosome *chrom, int position, const GridMap *grid);
void mutate_swap(Chromosome *chrom, int pos1, int pos2);
void mutate_inversion(Chromosome *chrom, int start, int end);
double calculate_chromosome_distance(const Chromosome *chrom1, 
                                    const Chromosome *chrom2);
Coordinate3D find_nearest_valid_cell(const GridMap *grid, const Coordinate3D *cell);
Coordinate3D get_random_neighbor(const GridMap *grid, const Coordinate3D *cell);



// ==============================================
// ==============================================
Population* init_population(int size, int robot_id, int max_path_length) {
    if (size <= 0 || max_path_length <= 0) {
        return NULL;
    }
    
    Population *pop = malloc(sizeof(Population));
    if (!pop) {
        return NULL;
    }
    
    pop->individuals = malloc(size * sizeof(Chromosome));
    if (!pop->individuals) {
        free(pop);
        return NULL;
    }
    
    for (int i = 0; i < size; i++) {
        pop->individuals[i].robot_id = robot_id;
        pop->individuals[i].path = NULL;
        pop->individuals[i].path_length = 0;
        pop->individuals[i].fitness = 0.0;
        pop->individuals[i].survivors_rescued = 0;
        pop->individuals[i].coverage = 0;
        pop->individuals[i].total_length = 0.0;
        pop->individuals[i].total_risk = 0.0;
        pop->individuals[i].total_priority = 0.0;
        pop->individuals[i].survivor_flags = NULL;
        pop->individuals[i].valid = false;
        pop->individuals[i].generation = 0;
    }
    
    pop->size = size;
    pop->avg_fitness = 0.0;
    pop->best_fitness = 0.0;
    pop->worst_fitness = 0.0;
    pop->best_index = 0;
    pop->generation_number = 0;
    pop->converged = false;
    pop->stagnation_counter = 0;
    
    return pop;
}

// ==============================================
// ==============================================
void free_population(Population *pop) {
    if (!pop) {
        return;
    }
    
    if (pop->individuals) {
        for (int i = 0; i < pop->size; i++) {
            if (pop->individuals[i].path) {
                free(pop->individuals[i].path);
            }
            if (pop->individuals[i].survivor_flags) {
                free(pop->individuals[i].survivor_flags);
            }
        }
        free(pop->individuals);
    }
    
    free(pop);
}

// ==============================================
// ==============================================
void evaluate_population(Population *pop, const GridMap *grid, 
                        const Configuration *config) {
    if (!pop || !grid || !config) {
        return;
    }
    
    double total_fitness = 0.0;
    pop->best_fitness = -INFINITY;
    pop->worst_fitness = INFINITY;
    pop->best_index = 0;
    
    for (int i = 0; i < pop->size; i++) {
        evaluate_chromosome(&pop->individuals[i], grid, config);
        total_fitness += pop->individuals[i].fitness;
        
        if (pop->individuals[i].fitness > pop->best_fitness) {
            pop->best_fitness = pop->individuals[i].fitness;
            pop->best_index = i;
        }
        if (pop->individuals[i].fitness < pop->worst_fitness) {
            pop->worst_fitness = pop->individuals[i].fitness;
        }
    }
    
    pop->avg_fitness = total_fitness / pop->size;
}

// ==============================================
// ==============================================
void evaluate_chromosome(Chromosome *chrom, const GridMap *grid, 
                        const Configuration *config) {
    if (!chrom || !grid || !config) {
        chrom->fitness = 0.0;
        return;
    }
    
    if (!chrom->valid || chrom->path_length == 0) {
        chrom->fitness = 0.0;
        return;
    }
    
    chrom->survivors_rescued = 0;
    chrom->coverage = 0;
    chrom->total_length = 0.0;
    chrom->total_risk = 0.0;
    chrom->total_priority = 0.0;
    
    bool *visited_cells = calloc(grid->total_cells, sizeof(bool));
    if (!visited_cells) {
        chrom->fitness = 0.0;
        return;
    }
    
    bool *rescued_survivors = calloc(grid->num_survivors, sizeof(bool));
    if (!rescued_survivors) {
        free(visited_cells);
        chrom->fitness = 0.0;
        return;
    }
    
    for (int i = 0; i < chrom->path_length; i++) {
        Coordinate3D *coord = &chrom->path[i];
        
        if (i > 0) {
            chrom->total_length += calculate_distance(&chrom->path[i-1], coord);
        }
        
        if (coord->x < 0 || coord->x >= grid->width ||
            coord->y < 0 || coord->y >= grid->height ||
            coord->z < 0 || coord->z >= grid->depth) {
            continue;
        }
        
        int cell_index = coordinate_to_index(grid, coord);
        if (cell_index >= 0 && cell_index < grid->total_cells) {
            if (!visited_cells[cell_index]) {
                visited_cells[cell_index] = true;
                chrom->coverage++;
            }
        }
        
        int risk = get_cell_risk(grid, coord->x, coord->y, coord->z);
        chrom->total_risk += risk;
        
        int survivor_id;
        if (has_survivor(grid, coord->x, coord->y, coord->z, &survivor_id)) {
            if (!rescued_survivors[survivor_id]) {
                rescued_survivors[survivor_id] = true;
                chrom->survivors_rescued++;
                chrom->total_priority += get_survivor_priority(grid, survivor_id);
            }
        }
    }
    
    free(visited_cells);
    free(rescued_survivors);
    
    // f = w1*survivors + w2*coverage - w3*length - w4*risk + w5*priority
    chrom->fitness = 
        (config->weight_survivors * chrom->survivors_rescued) +
        (config->weight_coverage * chrom->coverage) -
        (config->weight_length * chrom->total_length) -
        (config->weight_risk * chrom->total_risk) +
        (config->weight_priority * chrom->total_priority);
    
    if (chrom->fitness < 0.0) {
        chrom->fitness = 0.0;
    }
}

// ==============================================
Chromosome* tournament_selection(const Population *pop, int tournament_size) {
    if (!pop || tournament_size <= 0 || pop->size == 0) {
        return NULL;
    }
    
    Chromosome *best = NULL;
    
    for (int i = 0; i < tournament_size; i++) {
        int random_index = rand() % pop->size;
        Chromosome *contender = (Chromosome*)&pop->individuals[random_index];
        
        if (!best || contender->fitness > best->fitness) {
            best = contender;
        }
    }
    
    return best;
}

// ==============================================
bool crossover(Chromosome *parent1, Chromosome *parent2, 
              Chromosome *child1, Chromosome *child2, 
              double crossover_rate, const GridMap *grid) {
    if (!parent1 || !parent2 || !child1 || !child2 || !grid) {
        return false;
    }
    
    if ((rand() / (double)RAND_MAX) > crossover_rate) {
        copy_chromosome_data(parent1, child1);
        copy_chromosome_data(parent2, child2);
        return true;
    }
    
    int min_length = MIN(parent1->path_length, parent2->path_length);
    if (min_length <= 1) {
        copy_chromosome_data(parent1, child1);
        copy_chromosome_data(parent2, child2);
        return true;
    }
    
    int crossover_point = 1 + (rand() % (min_length - 1));
    
    bool success = perform_crossover_operation(parent1, parent2, 
                                              child1, child2, 
                                              crossover_point, grid);
    
    return success;
}

// ==============================================
// ==============================================
bool copy_chromosome_data(const Chromosome *src, Chromosome *dest) {
    if (!src || !dest) {
        return false;
    }
    
    if (dest->path) {
        free(dest->path);
    }
    if (dest->survivor_flags) {
        free(dest->survivor_flags);
    }
    
    dest->robot_id = src->robot_id;
    dest->path_length = src->path_length;
    dest->fitness = src->fitness;
    dest->survivors_rescued = src->survivors_rescued;
    dest->coverage = src->coverage;
    dest->total_length = src->total_length;
    dest->total_risk = src->total_risk;
    dest->total_priority = src->total_priority;
    dest->valid = src->valid;
    dest->generation = src->generation;
    
    if (src->path_length > 0 && src->path) {
        dest->path = malloc(src->path_length * sizeof(Coordinate3D));
        if (!dest->path) {
            return false;
        }
        memcpy(dest->path, src->path, src->path_length * sizeof(Coordinate3D));
    } else {
        dest->path = NULL;
    }
    
    
    return true;
}

// ==============================================
// ==============================================
bool perform_crossover_operation(const Chromosome *parent1, const Chromosome *parent2,
                                Chromosome *child1, Chromosome *child2,
                                int crossover_point, const GridMap *grid) {
    int child1_length = crossover_point + (parent2->path_length - crossover_point);
    int child2_length = crossover_point + (parent1->path_length - crossover_point);
    
    child1->path = malloc(child1_length * sizeof(Coordinate3D));
    child2->path = malloc(child2_length * sizeof(Coordinate3D));
    
    if (!child1->path || !child2->path) {
        if (child1->path) free(child1->path);
        if (child2->path) free(child2->path);
        return false;
    }
    
    for (int i = 0; i < crossover_point; i++) {
        child1->path[i] = parent1->path[i];
    }
    // الجزء الثاني من الأب الثاني
    for (int i = crossover_point; i < child1_length; i++) {
        int parent2_idx = i;
        if (parent2_idx < parent2->path_length) {
            child1->path[i] = parent2->path[parent2_idx];
        }
    }
    child1->path_length = child1_length;
    
    for (int i = 0; i < crossover_point; i++) {
        child2->path[i] = parent2->path[i];
    }
    for (int i = crossover_point; i < child2_length; i++) {
        int parent1_idx = i;
        if (parent1_idx < parent1->path_length) {
            child2->path[i] = parent1->path[parent1_idx];
        }
    }
    child2->path_length = child2_length;
    
    // إصلاح المسارات لجعلها صالحة
    repair_path(child1, grid);
    repair_path(child2, grid);
    
    return true;
}

// ==============================================
// ==============================================
bool mutate(Chromosome *chrom, double mutation_rate, const GridMap *grid) {
    if (!chrom || !grid || mutation_rate <= 0.0) {
        return false;
    }
    
    bool mutated = false;
    
    for (int i = 0; i < chrom->path_length; i++) {
        // التحقق من حدوث طفرة في هذه النقطة
        if ((rand() / (double)RAND_MAX) < mutation_rate) {
            // أنواع الطفرات الممكنة
            int mutation_type = rand() % 3;
            
            switch (mutation_type) {
                case 0: // طفرة الإزاحة
                    mutate_displacement(chrom, i, grid);
                    break;
                case 1: // طفرة التبادل
                    if (i < chrom->path_length - 1) {
                        mutate_swap(chrom, i, i + 1);
                    }
                    break;
                case 2: // طفرة العكس
                    if (i < chrom->path_length - 1) {
                        mutate_inversion(chrom, i, MIN(i + 3, chrom->path_length - 1));
                    }
                    break;
            }
            
            mutated = true;
        }
    }
    
    if (mutated) {
        repair_path(chrom, grid);
    }
    
    return mutated;
}

// ==============================================
// ==============================================
void mutate_displacement(Chromosome *chrom, int position, const GridMap *grid) {
    if (!chrom || !grid || position < 0 || position >= chrom->path_length) {
        return;
    }
    
    // الحصول على الخلايا المجاورة الصالحة
    Coordinate3D neighbors[26];
    int num_neighbors = get_neighbor_cells(grid, &chrom->path[position], 
                                          neighbors, false);
    
    if (num_neighbors > 0) {
        // اختيار جار عشوائي
        int chosen = rand() % num_neighbors;
        chrom->path[position] = neighbors[chosen];
    }
}

// ==============================================
// ==============================================
void mutate_swap(Chromosome *chrom, int pos1, int pos2) {
    if (!chrom || pos1 < 0 || pos2 < 0 || 
        pos1 >= chrom->path_length || pos2 >= chrom->path_length) {
        return;
    }
    
    Coordinate3D temp = chrom->path[pos1];
    chrom->path[pos1] = chrom->path[pos2];
    chrom->path[pos2] = temp;
}

// ==============================================
// ==============================================
void mutate_inversion(Chromosome *chrom, int start, int end) {
    if (!chrom || start < 0 || end < 0 || start >= end || 
        end >= chrom->path_length) {
        return;
    }
    
    while (start < end) {
        Coordinate3D temp = chrom->path[start];
        chrom->path[start] = chrom->path[end];
        chrom->path[end] = temp;
        start++;
        end--;
    }
}

// ==============================================
// ==============================================
void apply_elitism(Population *old_pop, Population *new_pop, 
                  double elitism_percentage) {
    if (!old_pop || !new_pop || elitism_percentage <= 0.0) {
        return;
    }
    
    int elite_count = (int)(old_pop->size * elitism_percentage / 100.0);
    elite_count = MAX(1, elite_count);  // على الأقل فرد واحد
    
    sort_population_by_fitness(old_pop);
    
    for (int i = 0; i < elite_count && i < new_pop->size; i++) {
        copy_chromosome_data(&old_pop->individuals[i], 
                           &new_pop->individuals[i]);
    }
}

// ==============================================
// ==============================================
Population* generate_new_generation(Population *old_pop, 
                                   const GridMap *grid, 
                                   const Configuration *config) {
    if (!old_pop || !grid || !config) {
        return NULL;
    }
    
    Population *new_pop = init_population(old_pop->size, 
                                         old_pop->individuals[0].robot_id,
                                         config->max_path_length);
    if (!new_pop) {
        return NULL;
    }
    
    new_pop->generation_number = old_pop->generation_number + 1;
    
    apply_elitism(old_pop, new_pop, config->elitism_percentage);
    
    for (int i = config->elitism_percentage / 100.0 * old_pop->size; 
         i < new_pop->size; i++) {
        
        Chromosome *parent1 = tournament_selection(old_pop, config->tournament_size);
        Chromosome *parent2 = tournament_selection(old_pop, config->tournament_size);
        
        if (!parent1 || !parent2) {
            continue;
        }
        
        Chromosome child1, child2;
        memset(&child1, 0, sizeof(Chromosome));
        memset(&child2, 0, sizeof(Chromosome));
        
        child1.robot_id = parent1->robot_id;
        child2.robot_id = parent2->robot_id;
        
        crossover(parent1, parent2, &child1, &child2, 
                 config->crossover_rate, grid);
        
        mutate(&child1, config->mutation_rate, grid);
        mutate(&child2, config->mutation_rate, grid);
        
        if (i < new_pop->size) {
            copy_chromosome_data(&child1, &new_pop->individuals[i]);
            i++;
        }
        
        if (i < new_pop->size) {
            copy_chromosome_data(&child2, &new_pop->individuals[i]);
        }
        
        if (child1.path) free(child1.path);
        if (child2.path) free(child2.path);
    }
    
    return new_pop;
}

// ==============================================
// ==============================================
bool check_convergence(const Population *pop, double threshold, 
                      int stagnation_counter) {
    (void)stagnation_counter;
    if (!pop || pop->size == 0) {
        return false;
    }
    
    double variance = 0.0;
    for (int i = 0; i < pop->size; i++) {
        double diff = pop->individuals[i].fitness - pop->avg_fitness;
        variance += diff * diff;
    }
    variance /= pop->size;
    
    if (variance < threshold) {
        return true;
    }
    
    
    return false;
}

// ==============================================
// ==============================================
void sort_population_by_fitness(Population *pop) {
    if (!pop || !pop->individuals || pop->size <= 1) {
        return;
    }
    
    // Simple bubble sort
    for (int i = 0; i < pop->size - 1; i++) {
        for (int j = 0; j < pop->size - i - 1; j++) {
            // Check if individuals[j] and individuals[j+1] are valid
            if (pop->individuals[j].fitness < pop->individuals[j+1].fitness) {
                Chromosome temp = pop->individuals[j];
                pop->individuals[j] = pop->individuals[j+1];
                pop->individuals[j+1] = temp;
            }
        }
    }
}

// ==============================================
// ==============================================
Chromosome* copy_chromosome(const Chromosome *src) {
    if (!src) {
        return NULL;
    }
    
    Chromosome *dest = malloc(sizeof(Chromosome));
    if (!dest) {
        return NULL;
    }
    
    memset(dest, 0, sizeof(Chromosome));
    
    if (!copy_chromosome_data(src, dest)) {
        free(dest);
        return NULL;
    }
    
    return dest;
}

// ==============================================
// ==============================================
Chromosome* create_random_chromosome(int robot_id, int max_path_length, 
                                    const GridMap *grid) {
    if (!grid || max_path_length <= 0) {
        return NULL;
    }
    
    Chromosome *chrom = malloc(sizeof(Chromosome));
    if (!chrom) {
        return NULL;
    }
    
    memset(chrom, 0, sizeof(Chromosome));
    
    chrom->robot_id = robot_id;
    chrom->generation = 0;
    
    int actual_length;
    chrom->path = generate_random_path(grid, max_path_length, &actual_length);
    
    if (!chrom->path || actual_length == 0) {
        free(chrom->path);
        free(chrom);
        return NULL;
    }
    
    chrom->path_length = actual_length;
    chrom->valid = true;
    
    return chrom;
}

// ==============================================
// ==============================================
double calculate_average_fitness(const Population *pop) {
    if (!pop || pop->size == 0) {
        return 0.0;
    }
    
    double total = 0.0;
    for (int i = 0; i < pop->size; i++) {
        total += pop->individuals[i].fitness;
    }
    
    return total / pop->size;
}

// ==============================================
// ==============================================
int find_best_chromosome(const Population *pop) {
    if (!pop || pop->size == 0) {
        return -1;
    }
    
    int best_index = 0;
    double best_fitness = pop->individuals[0].fitness;
    
    for (int i = 1; i < pop->size; i++) {
        if (pop->individuals[i].fitness > best_fitness) {
            best_fitness = pop->individuals[i].fitness;
            best_index = i;
        }
    }
    
    return best_index;
}

// ==============================================
// ==============================================
int find_worst_chromosome(const Population *pop) {
    if (!pop || pop->size == 0) {
        return -1;
    }
    
    int worst_index = 0;
    double worst_fitness = pop->individuals[0].fitness;
    
    for (int i = 1; i < pop->size; i++) {
        if (pop->individuals[i].fitness < worst_fitness) {
            worst_fitness = pop->individuals[i].fitness;
            worst_index = i;
        }
    }
    
    return worst_index;
}

// ==============================================
// ==============================================
void normalize_fitness(Population *pop) {
    if (!pop || pop->size == 0) {
        return;
    }
    
    double min_fitness = INFINITY;
    double max_fitness = -INFINITY;
    
    for (int i = 0; i < pop->size; i++) {
        if (pop->individuals[i].fitness < min_fitness) {
            min_fitness = pop->individuals[i].fitness;
        }
        if (pop->individuals[i].fitness > max_fitness) {
            max_fitness = pop->individuals[i].fitness;
        }
    }
    
    // تطبيع القيم بين 0 و 1
    double range = max_fitness - min_fitness;
    
    if (range > 0.0) {
        for (int i = 0; i < pop->size; i++) {
            pop->individuals[i].fitness = 
                (pop->individuals[i].fitness - min_fitness) / range;
        }
    }
}

// ==============================================
// ==============================================
double calculate_population_diversity(const Population *pop) {
    if (!pop || pop->size <= 1) {
        return 0.0;
    }
    
    // حساب متوسط المسافة بين جميع أزواج الكروموسومات
    double total_distance = 0.0;
    int pair_count = 0;
    
    for (int i = 0; i < pop->size - 1; i++) {
        for (int j = i + 1; j < pop->size; j++) {
            double distance = calculate_chromosome_distance(&pop->individuals[i], 
                                                          &pop->individuals[j]);
            total_distance += distance;
            pair_count++;
        }
    }
    
    if (pair_count == 0) {
        return 0.0;
    }
    
    return total_distance / pair_count;
}

// ==============================================
// ==============================================
double calculate_chromosome_distance(const Chromosome *chrom1, 
                                    const Chromosome *chrom2) {
    if (!chrom1 || !chrom2) {
        return 0.0;
    }
    
    int min_length = MIN(chrom1->path_length, chrom2->path_length);
    if (min_length == 0) {
        return 0.0;
    }
    
    double total_distance = 0.0;
    for (int i = 0; i < min_length; i++) {
        total_distance += calculate_distance(&chrom1->path[i], &chrom2->path[i]);
    }
    
    return total_distance / min_length;
}

// ==============================================
// ==============================================
void repair_path(Chromosome *chrom, const GridMap *grid) {
    if (!chrom || !grid || chrom->path_length == 0) {
        return;
    }
    
    if (chrom->path[0].x != grid->start_point.x ||
        chrom->path[0].y != grid->start_point.y ||
        chrom->path[0].z != grid->start_point.z) {
        chrom->path[0] = grid->start_point;
    }
    
    for (int i = 1; i < chrom->path_length; i++) {
        // التحقق مما إذا كانت الخلية صالحة
        if (!is_cell_valid(grid, chrom->path[i].x, 
                          chrom->path[i].y, 
                          chrom->path[i].z)) {
            Coordinate3D nearest = find_nearest_valid_cell(grid, &chrom->path[i]);
            chrom->path[i] = nearest;
        }
        
        if (i > 0 && 
            chrom->path[i].x == chrom->path[i-1].x &&
            chrom->path[i].y == chrom->path[i-1].y &&
            chrom->path[i].z == chrom->path[i-1].z) {
            // تحريك الخلية قليلاً
            Coordinate3D new_pos = get_random_neighbor(grid, &chrom->path[i-1]);
            chrom->path[i] = new_pos;
        }
    }
    
    bool has_end_point = false;
    for (int i = 0; i < chrom->path_length; i++) {
        if (chrom->path[i].x == grid->end_point.x &&
            chrom->path[i].y == grid->end_point.y &&
            chrom->path[i].z == grid->end_point.z) {
            has_end_point = true;
            break;
        }
    }
    
    if (!has_end_point) {
        if (chrom->path_length < MAX_PATH_LENGTH) {
            chrom->path[chrom->path_length] = grid->end_point;
            chrom->path_length++;
        } else {
            chrom->path[chrom->path_length - 1] = grid->end_point;
        }
    }
    
    chrom->valid = true;
}

// ==============================================
// ==============================================
Coordinate3D find_nearest_valid_cell(const GridMap *grid, const Coordinate3D *cell) {
    Coordinate3D result = *cell;
    
    if (is_cell_valid(grid, cell->x, cell->y, cell->z)) {
        return result;
    }
    
    int radius = 1;
    int max_radius = MAX(grid->width, MAX(grid->height, grid->depth));
    
    while (radius <= max_radius) {
        for (int dz = -radius; dz <= radius; dz++) {
            for (int dy = -radius; dy <= radius; dy++) {
                for (int dx = -radius; dx <= radius; dx++) {
                    int nx = cell->x + dx;
                    int ny = cell->y + dy;
                    int nz = cell->z + dz;
                    
                    if (is_cell_valid(grid, nx, ny, nz)) {
                        result.x = nx;
                        result.y = ny;
                        result.z = nz;
                        return result;
                    }
                }
            }
        }
        radius++;
    }
    
    result = grid->start_point;
    return result;
}

// ==============================================
// ==============================================
Coordinate3D get_random_neighbor(const GridMap *grid, const Coordinate3D *cell) {
    Coordinate3D result = *cell;
    Coordinate3D neighbors[26];
    
    int num_neighbors = get_neighbor_cells(grid, cell, neighbors, false);
    if (num_neighbors > 0) {
        int chosen = rand() % num_neighbors;
        result = neighbors[chosen];
    }
    
    return result;
}