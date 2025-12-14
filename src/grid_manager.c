#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#include "../include/grid.h"
#include "../include/config.h"

extern void log_message(LogLevel level, const char *format, ...);

// ==============================================
// ==============================================
bool init_grid_map(GridMap *grid, int width, int height, int depth) {
    if (!grid || width <= 0 || height <= 0 || depth <= 0) {
        return false;
    }
    
    grid->cells = malloc(depth * sizeof(GridCell***));
    if (!grid->cells) {
        return false;
    }
    
    for (int z = 0; z < depth; z++) {
        grid->cells[z] = malloc(height * sizeof(GridCell**));
        if (!grid->cells[z]) {
            // تحرير الذاكرة المخصصة سابقاً
            for (int i = 0; i < z; i++) {
                free(grid->cells[i]);
            }
            free(grid->cells);
            return false;
        }
        
        for (int y = 0; y < height; y++) {
            grid->cells[z][y] = malloc(width * sizeof(GridCell*));
            if (!grid->cells[z][y]) {
                // تحرير الذاكرة المخصصة سابقاً
                for (int j = 0; j <= y; j++) {
                    free(grid->cells[z][j]);
                }
                free(grid->cells[z]);
                for (int i = 0; i < z; i++) {
                    free(grid->cells[i]);
                }
                free(grid->cells);
                return false;
            }
            
            for (int x = 0; x < width; x++) {
                grid->cells[z][y][x] = malloc(sizeof(GridCell));
                if (!grid->cells[z][y][x]) {
                    // تحرير الذاكرة المخصصة سابقاً
                    for (int k = 0; k <= x; k++) {
                        free(grid->cells[z][y][k]);
                    }
                    free(grid->cells[z][y]);
                    for (int j = 0; j <= y; j++) {
                        free(grid->cells[z][j]);
                    }
                    free(grid->cells[z]);
                    for (int i = 0; i < z; i++) {
                        free(grid->cells[i]);
                    }
                    free(grid->cells);
                    return false;
                }
                
                grid->cells[z][y][x]->x = x;
                grid->cells[z][y][x]->y = y;
                grid->cells[z][y][x]->z = z;
                grid->cells[z][y][x]->is_obstacle = false;
                grid->cells[z][y][x]->has_survivor = false;
                grid->cells[z][y][x]->survivor_id = -1;
                grid->cells[z][y][x]->survivor_priority = 0;
                grid->cells[z][y][x]->risk_level = 0;
                grid->cells[z][y][x]->visited = false;
                grid->cells[z][y][x]->heat_level = 0;
                grid->cells[z][y][x]->co2_level = 0;
            }
        }
    }
    
    grid->width = width;
    grid->height = height;
    grid->depth = depth;
    grid->survivors = NULL;
    grid->num_survivors = 0;
    grid->start_point.x = 0;
    grid->start_point.y = 0;
    grid->start_point.z = 0;
    grid->end_point.x = width - 1;
    grid->end_point.y = height - 1;
    grid->end_point.z = depth - 1;
    grid->total_cells = width * height * depth;
    grid->free_cells = grid->total_cells;
    grid->obstacle_cells = 0;
    grid->initialized = true;
    
    return true;
}

// ==============================================
// ==============================================
void free_grid_map(GridMap *grid) {
    if (!grid || !grid->initialized) {
        return;
    }
    
    // تحرير الذاكرة للخلايا
    for (int z = 0; z < grid->depth; z++) {
        for (int y = 0; y < grid->height; y++) {
            for (int x = 0; x < grid->width; x++) {
                free(grid->cells[z][y][x]);
            }
            free(grid->cells[z][y]);
        }
        free(grid->cells[z]);
    }
    free(grid->cells);
    
    // تحرير الذاكرة للناجين
    if (grid->survivors) {
        free(grid->survivors);
    }
    
    // إعادة تعيين الحقول
    grid->cells = NULL;
    grid->survivors = NULL;
    grid->num_survivors = 0;
    grid->initialized = false;
}

// ==============================================
// ==============================================
bool generate_random_grid(GridMap *grid, double obstacle_density, 
                         int num_survivors, int max_risk_level) {
    if (!grid || !grid->initialized) {
        return false;
    }
    
    if (obstacle_density < 0.0 || obstacle_density > 1.0) {
        obstacle_density = 0.3;  
    }
    
    if (num_survivors < 0) {
        num_survivors = 10;  
    }
    
    if (max_risk_level < 0) {
        max_risk_level = 10;  
    }
    
    grid->obstacle_cells = 0;
    grid->free_cells = grid->total_cells;
    
    int obstacles_to_place = (int)(grid->total_cells * obstacle_density);
    
    for (int i = 0; i < obstacles_to_place; i++) {
        int x = rand() % grid->width;
        int y = rand() % grid->height;
        int z = rand() % grid->depth;
        
        if ((x == grid->start_point.x && y == grid->start_point.y && z == grid->start_point.z) ||
            (x == grid->end_point.x && y == grid->end_point.y && z == grid->end_point.z)) {
            i--;
            continue;
        }
        
        if (!grid->cells[z][y][x]->is_obstacle) {
            grid->cells[z][y][x]->is_obstacle = true;
            grid->cells[z][y][x]->risk_level = (rand() % max_risk_level) + 1;
            grid->obstacle_cells++;
            grid->free_cells--;
        }
    }
    
    if (grid->survivors) {
        free(grid->survivors);
    }
    
    grid->survivors = malloc(num_survivors * sizeof(Survivor));
    if (!grid->survivors) {
        return false;
    }
    
    grid->num_survivors = 0;
    
    for (int i = 0; i < num_survivors; i++) {
        int attempts = 0;
        bool placed = false;
        
        while (attempts < 1000 && !placed) {
            int x = rand() % grid->width;
            int y = rand() % grid->height;
            int z = rand() % grid->depth;
            
            if (!grid->cells[z][y][x]->is_obstacle && 
                !grid->cells[z][y][x]->has_survivor) {
                
                // تخطي نقاط البداية والنهاية
                if ((x == grid->start_point.x && y == grid->start_point.y && z == grid->start_point.z) ||
                    (x == grid->end_point.x && y == grid->end_point.y && z == grid->end_point.z)) {
                    attempts++;
                    continue;
                }
                
                int priority = (rand() % 10) + 1;  // الأولوية من 1 إلى 10
                
                grid->cells[z][y][x]->has_survivor = true;
                grid->cells[z][y][x]->survivor_id = i;
                grid->cells[z][y][x]->survivor_priority = priority;
                
                grid->cells[z][y][x]->heat_level = 20 + (priority * 8);  // 28-100
                grid->cells[z][y][x]->co2_level = 10 + (priority * 9);   // 19-100
                
                // تحديث معلومات الناجي
                grid->survivors[i].id = i;
                grid->survivors[i].location.x = x;
                grid->survivors[i].location.y = y;
                grid->survivors[i].location.z = z;
                grid->survivors[i].priority = priority;
                grid->survivors[i].rescued = false;
                grid->survivors[i].detection_time = time(NULL);
                
                grid->num_survivors++;
                placed = true;
            }
            
            attempts++;
        }
        
        if (!placed) {
            log_message(LOG_WARNING, "Could not place survivor %d after 1000 attempts", i);
        }
    }
    
    log_message(LOG_INFO, "Grid generated: %d obstacles, %d survivors", 
               grid->obstacle_cells, grid->num_survivors);
    
    return true;
}

// ==============================================
// ==============================================
bool is_cell_valid(const GridMap *grid, int x, int y, int z) {
    if (!grid || !grid->initialized) {
        return false;
    }
    
    // التحقق من الحدود
    if (x < 0 || x >= grid->width || 
        y < 0 || y >= grid->height || 
        z < 0 || z >= grid->depth) {
        return false;
    }
    
    // التحقق مما إذا كانت الخلية عائقاً
    if (grid->cells[z][y][x]->is_obstacle) {
        return false;
    }
    
    return true;
}

// ==============================================
// ==============================================
bool is_obstacle(const GridMap *grid, int x, int y, int z) {
    if (!grid || !grid->initialized) {
        return true;  // افتراض أنها عائق لأسباب السلامة
    }
    
    if (x < 0 || x >= grid->width || 
        y < 0 || y >= grid->height || 
        z < 0 || z >= grid->depth) {
        return true;
    }
    
    return grid->cells[z][y][x]->is_obstacle;
}

// ==============================================
// ==============================================
bool has_survivor(const GridMap *grid, int x, int y, int z, int *survivor_id) {
    if (!grid || !grid->initialized) {
        return false;
    }
    
    if (x < 0 || x >= grid->width || 
        y < 0 || y >= grid->height || 
        z < 0 || z >= grid->depth) {
        return false;
    }
    
    bool has_surv = grid->cells[z][y][x]->has_survivor;
    if (has_surv && survivor_id) {
        *survivor_id = grid->cells[z][y][x]->survivor_id;
    }
    
    return has_surv;
}

// ==============================================
// ==============================================
int get_cell_risk(const GridMap *grid, int x, int y, int z) {
    if (!grid || !grid->initialized) {
        return 10;  // أقصى خطورة لأسباب السلامة
    }
    
    if (x < 0 || x >= grid->width || 
        y < 0 || y >= grid->height || 
        z < 0 || z >= grid->depth) {
        return 10;
    }
    
    return grid->cells[z][y][x]->risk_level;
}

// ==============================================
// ==============================================
int get_survivor_priority(const GridMap *grid, int survivor_id) {
    if (!grid || !grid->initialized || survivor_id < 0 || 
        survivor_id >= grid->num_survivors) {
        return 0;
    }
    
    return grid->survivors[survivor_id].priority;
}

// ==============================================
// ==============================================
bool place_survivor(GridMap *grid, int x, int y, int z, int priority) {
    if (!grid || !grid->initialized || !is_cell_valid(grid, x, y, z)) {
        return false;
    }
    
    if (grid->cells[z][y][x]->has_survivor) {
        return false;
    }
    
    if (grid->num_survivors == 0) {
        grid->survivors = malloc(sizeof(Survivor));
    } else {
        Survivor *temp = realloc(grid->survivors, 
                                (grid->num_survivors + 1) * sizeof(Survivor));
        if (!temp) {
            return false;
        }
        grid->survivors = temp;
    }
    
    int survivor_id = grid->num_survivors;
    
    grid->cells[z][y][x]->has_survivor = true;
    grid->cells[z][y][x]->survivor_id = survivor_id;
    grid->cells[z][y][x]->survivor_priority = priority;
    grid->cells[z][y][x]->heat_level = 20 + (priority * 8);
    grid->cells[z][y][x]->co2_level = 10 + (priority * 9);
    
    grid->survivors[survivor_id].id = survivor_id;
    grid->survivors[survivor_id].location.x = x;
    grid->survivors[survivor_id].location.y = y;
    grid->survivors[survivor_id].location.z = z;
    grid->survivors[survivor_id].priority = priority;
    grid->survivors[survivor_id].rescued = false;
    grid->survivors[survivor_id].detection_time = time(NULL);
    
    grid->num_survivors++;
    
    return true;
}

// ==============================================
// ==============================================
bool place_obstacle(GridMap *grid, int x, int y, int z, int risk_level) {
    if (!grid || !grid->initialized) {
        return false;
    }
    
    if (x < 0 || x >= grid->width || 
        y < 0 || y >= grid->height || 
        z < 0 || z >= grid->depth) {
        return false;
    }
    
    if (grid->cells[z][y][x]->has_survivor) {
        return false;
    }
    
    if ((x == grid->start_point.x && y == grid->start_point.y && z == grid->start_point.z) ||
        (x == grid->end_point.x && y == grid->end_point.y && z == grid->end_point.z)) {
        return false;
    }
    
    if (!grid->cells[z][y][x]->is_obstacle) {
        grid->cells[z][y][x]->is_obstacle = true;
        grid->obstacle_cells++;
        grid->free_cells--;
    }
    
    grid->cells[z][y][x]->risk_level = CLAMP(risk_level, 0, 10);
    
    return true;
}

// ==============================================
// ==============================================
bool remove_survivor(GridMap *grid, int survivor_id) {
    if (!grid || !grid->initialized || survivor_id < 0 || 
        survivor_id >= grid->num_survivors) {
        return false;
    }
    
    Survivor *surv = &grid->survivors[survivor_id];
    int x = surv->location.x;
    int y = surv->location.y;
    int z = surv->location.z;
    
    if (x < 0 || x >= grid->width || 
        y < 0 || y >= grid->height || 
        z < 0 || z >= grid->depth) {
        return false;
    }
    
    grid->cells[z][y][x]->has_survivor = false;
    grid->cells[z][y][x]->survivor_id = -1;
    grid->cells[z][y][x]->survivor_priority = 0;
    grid->cells[z][y][x]->heat_level = 0;
    grid->cells[z][y][x]->co2_level = 0;
    
    surv->rescued = true;
    
    return true;
}

// ==============================================
// ==============================================
void print_grid(const GridMap *grid, int z_level) {
    if (!grid || !grid->initialized) {
        printf("Grid not initialized!\n");
        return;
    }
    
    if (z_level < 0 || z_level >= grid->depth) {
        printf("Invalid z-level: %d\n", z_level);
        return;
    }
    
    printf("\nGrid Map (z = %d):\n", z_level);
    printf("Legend: . = free, X = obstacle, S = survivor, R = robot start, E = end\n\n");
    
    printf("    ");
    for (int x = 0; x < grid->width; x++) {
        printf("%2d ", x);
    }
    printf("\n");
    
    printf("   +");
    for (int x = 0; x < grid->width; x++) {
        printf("---");
    }
    printf("+\n");
    
    for (int y = 0; y < grid->height; y++) {
        printf("%2d |", y);
        
        for (int x = 0; x < grid->width; x++) {
            GridCell *cell = grid->cells[z_level][y][x];
            
            if (x == grid->start_point.x && y == grid->start_point.y && z_level == grid->start_point.z) {
                printf(" R ");
            } else if (x == grid->end_point.x && y == grid->end_point.y && z_level == grid->end_point.z) {
                printf(" E ");
            } else if (cell->is_obstacle) {
                printf(" X ");
            } else if (cell->has_survivor) {
                printf(" S%d", cell->survivor_priority);
            } else {
                printf(" . ");
            }
        }
        
        printf("| %d\n", y);
    }
    
    printf("   +");
    for (int x = 0; x < grid->width; x++) {
        printf("---");
    }
    printf("+\n");
    
    printf("    ");
    for (int x = 0; x < grid->width; x++) {
        printf("%2d ", x);
    }
    printf("\n");
    
    printf("\nStatistics for z = %d:\n", z_level);
    printf("  Free cells: %d\n", grid->free_cells / grid->depth);  // تقديري
    printf("  Obstacle cells: %d\n", grid->obstacle_cells / grid->depth);  // تقديري
    printf("  Survivors in this level: ");
    
    int survivors_in_level = 0;
    for (int y = 0; y < grid->height; y++) {
        for (int x = 0; x < grid->width; x++) {
            if (grid->cells[z_level][y][x]->has_survivor) {
                survivors_in_level++;
            }
        }
    }
    printf("%d\n", survivors_in_level);
}

// ==============================================
// ==============================================
double calculate_distance(const Coordinate3D *a, const Coordinate3D *b) {
    if (!a || !b) {
        return 0.0;
    }
    
    int dx = a->x - b->x;
    int dy = a->y - b->y;
    int dz = a->z - b->z;
    
    return sqrt(dx*dx + dy*dy + dz*dz);
}

// ==============================================
// ==============================================
int get_neighbor_cells(const GridMap *grid, const Coordinate3D *cell, 
                      Coordinate3D *neighbors, bool include_diagonals) {
    if (!grid || !grid->initialized || !cell || !neighbors) {
        return 0;
    }
    
    int count = 0;
    int directions[][3] = {
        // الاتجاهات الأساسية (6 اتجاهات)
        {1, 0, 0}, {-1, 0, 0},
        {0, 1, 0}, {0, -1, 0},
        {0, 0, 1}, {0, 0, -1}
    };
    
    int num_directions = 6;
    
    if (include_diagonals) {
       /* int diagonal_dirs[][3] = {
            // المستوى XY
            {1, 1, 0}, {1, -1, 0}, {-1, 1, 0}, {-1, -1, 0},
            // المستوى XZ
            {1, 0, 1}, {1, 0, -1}, {-1, 0, 1}, {-1, 0, -1},
            // المستوى YZ
            {0, 1, 1}, {0, 1, -1}, {0, -1, 1}, {0, -1, -1},
            // القطر الثلاثي الأبعاد
            {1, 1, 1}, {1, 1, -1}, {1, -1, 1}, {1, -1, -1},
            {-1, 1, 1}, {-1, 1, -1}, {-1, -1, 1}, {-1, -1, -1}
        }; */
        
        num_directions = 26;
    }
    
    for (int i = 0; i < num_directions; i++) {
        int nx = cell->x + directions[i][0];
        int ny = cell->y + directions[i][1];
        int nz = cell->z + directions[i][2];
        
        if (is_cell_valid(grid, nx, ny, nz)) {
            neighbors[count].x = nx;
            neighbors[count].y = ny;
            neighbors[count].z = nz;
            count++;
            
            if (count >= 26) {  
                break;
            }
        }
    }
    
    return count;
}

// ==============================================
// ==============================================
bool check_path_collision(const GridMap *grid, const Coordinate3D *path1, 
                         int len1, const Coordinate3D *path2, int len2) {
    if (!grid || !path1 || !path2 || len1 <= 0 || len2 <= 0) {
        return false;
    }
    
    int min_len = MIN(len1, len2);
    
    for (int t = 0; t < min_len; t++) {
        if (path1[t].x == path2[t].x && 
            path1[t].y == path2[t].y && 
            path1[t].z == path2[t].z) {
            return true;  
        }
    }
    
    for (int t = 1; t < min_len; t++) {
        if ((path1[t-1].x == path2[t].x && path1[t].x == path2[t-1].x &&
             path1[t-1].y == path2[t].y && path1[t].y == path2[t-1].y &&
             path1[t-1].z == path2[t].z && path1[t].z == path2[t-1].z)) {
            return true;  
        }
    }
    
    return false;
}

// ==============================================
// ==============================================
Coordinate3D* generate_random_path(const GridMap *grid, int max_length, 
                                  int *actual_length) {
    if (!grid || !grid->initialized || max_length <= 0 || !actual_length) {
        return NULL;
    }
    
    Coordinate3D *path = malloc(max_length * sizeof(Coordinate3D));
    if (!path) {
        return NULL;
    }
    
    path[0] = grid->start_point;
    int current_length = 1;
    
    while (current_length < max_length) {
        Coordinate3D current = path[current_length - 1];
        
        if (current.x == grid->end_point.x &&
            current.y == grid->end_point.y &&
            current.z == grid->end_point.z) {
            break;
        }
        
        Coordinate3D neighbors[26];
        int num_neighbors = get_neighbor_cells(grid, &current, neighbors, false);
        
        if (num_neighbors == 0) {
            // لا توجد خلايا مجاورة صالحة، ننهي المسار
            break;
        }
        
        int chosen = rand() % num_neighbors;
        path[current_length] = neighbors[chosen];
        current_length++;
    }
    
    *actual_length = current_length;
    return path;
}

// ==============================================
// ==============================================
int coordinate_to_index(const GridMap *grid, const Coordinate3D *coord) {
    if (!grid || !grid->initialized || !coord) {
        return -1;
    }
    
    if (coord->x < 0 || coord->x >= grid->width ||
        coord->y < 0 || coord->y >= grid->height ||
        coord->z < 0 || coord->z >= grid->depth) {
        return -1;
    }
    
    return (coord->z * grid->height * grid->width) + 
           (coord->y * grid->width) + 
           coord->x;
}

// ==============================================
// ==============================================
Coordinate3D index_to_coordinate(const GridMap *grid, int index) {
    Coordinate3D coord = {-1, -1, -1};
    
    if (!grid || !grid->initialized || index < 0 || 
        index >= grid->total_cells) {
        return coord;
    }
    
    coord.z = index / (grid->width * grid->height);
    index = index % (grid->width * grid->height);
    coord.y = index / grid->width;
    coord.x = index % grid->width;
    
    return coord;
}