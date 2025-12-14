#ifndef GENETIC_H
#define GENETIC_H

#include "types.h"

// Function prototypes
Population* init_population(int size, int robot_id, int max_path_length);
void free_population(Population *pop);
void evaluate_population(Population *pop, const GridMap *grid, 
                        const Configuration *config);
void evaluate_chromosome(Chromosome *chrom, const GridMap *grid, 
                        const Configuration *config);
Chromosome* tournament_selection(const Population *pop, int tournament_size);
bool crossover(Chromosome *parent1, Chromosome *parent2, 
              Chromosome *child1, Chromosome *child2, 
              double crossover_rate, const GridMap *grid);
bool copy_chromosome_data(const Chromosome *src, Chromosome *dest);
bool perform_crossover_operation(const Chromosome *parent1, const Chromosome *parent2,
                                Chromosome *child1, Chromosome *child2,
                                int crossover_point, const GridMap *grid);
bool mutate(Chromosome *chrom, double mutation_rate, const GridMap *grid);
void mutate_displacement(Chromosome *chrom, int position, const GridMap *grid);
void mutate_swap(Chromosome *chrom, int pos1, int pos2);
void mutate_inversion(Chromosome *chrom, int start, int end);
void apply_elitism(Population *old_pop, Population *new_pop, 
                  double elitism_percentage);
Population* generate_new_generation(Population *old_pop, 
                                   const GridMap *grid, 
                                   const Configuration *config);
bool check_convergence(const Population *pop, double threshold, 
                      int stagnation_counter);
void sort_population_by_fitness(Population *pop);
Chromosome* copy_chromosome(const Chromosome *src);
Chromosome* create_random_chromosome(int robot_id, int max_path_length, 
                                    const GridMap *grid);
double calculate_average_fitness(const Population *pop);
int find_best_chromosome(const Population *pop);
int find_worst_chromosome(const Population *pop);
void normalize_fitness(Population *pop);
double calculate_population_diversity(const Population *pop);
double calculate_chromosome_distance(const Chromosome *chrom1, 
                                    const Chromosome *chrom2);
void repair_path(Chromosome *chrom, const GridMap *grid);
Coordinate3D find_nearest_valid_cell(const GridMap *grid, const Coordinate3D *cell);
Coordinate3D get_random_neighbor(const GridMap *grid, const Coordinate3D *cell);

#endif