# ==============================================
# Makefile for Rescue GA Project
# ENCS4330 - Real-Time Applications & Embedded Systems
# Birzeit University
# ==============================================

# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra -g -O2 -pthread -D_GNU_SOURCE
LDFLAGS = -lm -pthread

# Directories
SRC_DIR = src
INC_DIR = include
OBJ_DIR = obj
BIN_DIR = bin
CONFIG_DIR = config

# Source files (all .c files in src directory)
SRCS = $(wildcard $(SRC_DIR)/*.c)

# Object files (replace .c with .o and change directory)
OBJS = $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))

# Header files (all .h files in include directory)
HEADERS = $(wildcard $(INC_DIR)/*.h)

# Executable
TARGET = $(BIN_DIR)/rescue_ga

# Default target
all: directories $(TARGET)

# Create necessary directories
directories:
	@mkdir -p $(OBJ_DIR) $(BIN_DIR)

# Link object files to create executable
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
	@echo "========================================"
	@echo "Build successful!"
	@echo "Executable: $(TARGET)"
	@echo "========================================"

# Compile source files to object files
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c $(HEADERS)
	$(CC) $(CFLAGS) -I$(INC_DIR) -c $< -o $@

# Run with default configuration
run: all
	@echo "========================================"
	@echo "Running Rescue GA with config.txt..."
	@echo "========================================"
	@if [ -f $(CONFIG_DIR)/config.txt ]; then \
		./$(TARGET) $(CONFIG_DIR)/config.txt; \
	else \
		echo "ERROR: config.txt not found in $(CONFIG_DIR)/"; \
		echo "Create it first with: make config-sample"; \
		exit 1; \
	fi

# Run without configuration file (uses defaults)
run-default: all
	@echo "========================================"
	@echo "Running Rescue GA with defaults..."
	@echo "========================================"
	./$(TARGET)

# Debug with gdb
debug: all
	@echo "========================================"
	@echo "Starting debug session..."
	@echo "========================================"
	gdb --args $(TARGET) $(CONFIG_DIR)/config.txt

# Clean build files
clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)
	@echo "Cleaned build directories"

# Clean everything including logs
distclean: clean
	rm -f rescue_ga.log results.txt
	@echo "Cleaned all generated files"

# Create sample configuration
config-sample:
	@mkdir -p $(CONFIG_DIR)
	@if [ ! -f $(CONFIG_DIR)/config.txt ]; then \
		echo "# Rescue GA Configuration File" > $(CONFIG_DIR)/config.txt; \
		echo "# Created: $(shell date)" >> $(CONFIG_DIR)/config.txt; \
		echo "" >> $(CONFIG_DIR)/config.txt; \
		echo "# Grid Configuration" >> $(CONFIG_DIR)/config.txt; \
		echo "grid_width = 20" >> $(CONFIG_DIR)/config.txt; \
		echo "grid_height = 20" >> $(CONFIG_DIR)/config.txt; \
		echo "grid_depth = 3" >> $(CONFIG_DIR)/config.txt; \
		echo "obstacle_density = 0.3" >> $(CONFIG_DIR)/config.txt; \
		echo "num_survivors = 10" >> $(CONFIG_DIR)/config.txt; \
		echo "max_risk_level = 10" >> $(CONFIG_DIR)/config.txt; \
		echo "" >> $(CONFIG_DIR)/config.txt; \
		echo "# Genetic Algorithm Parameters" >> $(CONFIG_DIR)/config.txt; \
		echo "population_size = 50" >> $(CONFIG_DIR)/config.txt; \
		echo "max_generations = 100" >> $(CONFIG_DIR)/config.txt; \
		echo "crossover_rate = 0.8" >> $(CONFIG_DIR)/config.txt; \
		echo "mutation_rate = 0.1" >> $(CONFIG_DIR)/config.txt; \
		echo "elitism_percentage = 10.0" >> $(CONFIG_DIR)/config.txt; \
		echo "tournament_size = 3" >> $(CONFIG_DIR)/config.txt; \
		echo "convergence_threshold = 0.001" >> $(CONFIG_DIR)/config.txt; \
		echo "" >> $(CONFIG_DIR)/config.txt; \
		echo "# Robot and Process Configuration" >> $(CONFIG_DIR)/config.txt; \
		echo "num_robots = 2" >> $(CONFIG_DIR)/config.txt; \
		echo "num_worker_processes = 4" >> $(CONFIG_DIR)/config.txt; \
		echo "max_path_length = 100" >> $(CONFIG_DIR)/config.txt; \
		echo "" >> $(CONFIG_DIR)/config.txt; \
		echo "# Fitness Weights" >> $(CONFIG_DIR)/config.txt; \
		echo "weight_survivors = 10.0" >> $(CONFIG_DIR)/config.txt; \
		echo "weight_coverage = 1.0" >> $(CONFIG_DIR)/config.txt; \
		echo "weight_length = 0.5" >> $(CONFIG_DIR)/config.txt; \
		echo "weight_risk = 0.1" >> $(CONFIG_DIR)/config.txt; \
		echo "weight_priority = 2.0" >> $(CONFIG_DIR)/config.txt; \
		echo "" >> $(CONFIG_DIR)/config.txt; \
		echo "# Logging and Output" >> $(CONFIG_DIR)/config.txt; \
		echo "log_level = 2" >> $(CONFIG_DIR)/config.txt; \
		echo "save_best_paths = true" >> $(CONFIG_DIR)/config.txt; \
		echo "results_file = results.txt" >> $(CONFIG_DIR)/config.txt; \
		echo "" >> $(CONFIG_DIR)/config.txt; \
		echo "# Start and End Points" >> $(CONFIG_DIR)/config.txt; \
		echo "start_x = 0" >> $(CONFIG_DIR)/config.txt; \
		echo "start_y = 0" >> $(CONFIG_DIR)/config.txt; \
		echo "start_z = 0" >> $(CONFIG_DIR)/config.txt; \
		echo "end_x = 19" >> $(CONFIG_DIR)/config.txt; \
		echo "end_y = 19" >> $(CONFIG_DIR)/config.txt; \
		echo "end_z = 2" >> $(CONFIG_DIR)/config.txt; \
		echo "" >> $(CONFIG_DIR)/config.txt; \
		echo "# IPC Keys" >> $(CONFIG_DIR)/config.txt; \
		echo "shm_grid_key = 1234" >> $(CONFIG_DIR)/config.txt; \
		echo "msg_queue_key = 5678" >> $(CONFIG_DIR)/config.txt; \
		echo "sem_key = 9012" >> $(CONFIG_DIR)/config.txt; \
		echo "Created sample config at $(CONFIG_DIR)/config.txt"; \
	else \
		echo "config.txt already exists at $(CONFIG_DIR)/"; \
	fi

# Display help
help:
	@echo "========================================"
	@echo "Rescue GA Project - Makefile Targets"
	@echo "========================================"
	@echo "make all           - Build the project (default)"
	@echo "make run           - Build and run with config.txt"
	@echo "make run-default   - Build and run with defaults"
	@echo "make debug         - Build and start debug session"
	@echo "make clean         - Remove build files"
	@echo "make distclean     - Remove all generated files"
	@echo "make config-sample - Create sample configuration"
	@echo "make help          - Display this help message"
	@echo "========================================"

# Phony targets
.PHONY: all directories run run-default debug clean distclean config-sample help
