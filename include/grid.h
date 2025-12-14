#ifndef GRID_H
#define GRID_H

#include "types.h"

bool init_grid_map(GridMap *grid, int width, int height, int depth);

void free_grid_map(GridMap *grid);

bool generate_random_grid(GridMap *grid, double obstacle_density, 
                         int num_survivors, int max_risk_level);

bool load_grid_from_file(GridMap *grid, const char *filename);

bool save_grid_to_file(const GridMap *grid, const char *filename);

bool is_cell_valid(const GridMap *grid, int x, int y, int z);

bool is_obstacle(const GridMap *grid, int x, int y, int z);

bool has_survivor(const GridMap *grid, int x, int y, int z, int *survivor_id);

int get_cell_risk(const GridMap *grid, int x, int y, int z);

int get_survivor_priority(const GridMap *grid, int survivor_id);

bool place_survivor(GridMap *grid, int x, int y, int z, int priority);

bool place_obstacle(GridMap *grid, int x, int y, int z, int risk_level);

bool remove_survivor(GridMap *grid, int survivor_id);

void print_grid(const GridMap *grid, int z_level);

double calculate_distance(const Coordinate3D *a, const Coordinate3D *b);

int get_neighbor_cells(const GridMap *grid, const Coordinate3D *cell, 
                      Coordinate3D *neighbors, bool include_diagonals);

bool check_path_collision(const GridMap *grid, const Coordinate3D *path1, 
                         int len1, const Coordinate3D *path2, int len2);

Coordinate3D* generate_random_path(const GridMap *grid, int max_length, 
                                  int *actual_length);

int coordinate_to_index(const GridMap *grid, const Coordinate3D *coord);

Coordinate3D index_to_coordinate(const GridMap *grid, int index);

#endif 