#ifndef CONFIG_H
#define CONFIG_H

#include "types.h"


void init_default_config(Configuration *config);

bool load_config_from_file(Configuration *config, const char *filename);

bool save_config_to_file(Configuration *config, const char *filename);
void print_config(const Configuration *config);

bool validate_config(const Configuration *config);

char* config_to_string(const Configuration *config);

void free_config(Configuration *config);

bool update_config_parameter(Configuration *config, const char *section, 
                            const char *key, const char *value);

char* get_config_value(const Configuration *config, const char *section, const char *key);

#endif 