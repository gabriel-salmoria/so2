
include project.config

# --- Compiler and Flags ---

CXX = riscv64-linux-gnu-g++
CXXFLAGS = -std=c++17  -MMD -MP -static #-Wall -Wextra -Wpedantic
LDFLAGS = -static

# --- Project Structure ---
ROOT_DIR    = project
SRC_DIR     = $(ROOT_DIR)/src
INCLUDE_DIR = $(ROOT_DIR)/include
TARGET_DIR  = target

CXXFLAGS += -I$(INCLUDE_DIR)
MAKEFLAGS += --silent

# --- Source File Discovery ---
SOURCES         = $(shell find $(SRC_DIR) -type f -name "*.cpp")
COMPONENT_MAINS = $(wildcard $(SRC_DIR)/components/*/main.cpp)
COMMON_SOURCES  = $(filter-out $(COMPONENT_MAINS),$(SOURCES))

# --- Target Definitions ---
COMMON_OBJECTS  = $(patsubst $(ROOT_DIR)/%.cpp,$(TARGET_DIR)/%.o,$(COMMON_SOURCES))
COMPONENT_BINS  = $(patsubst $(SRC_DIR)/components/%/main.cpp,$(TARGET_DIR)/components/%/main,$(COMPONENT_MAINS))
DEPS            = $(patsubst $(ROOT_DIR)/%.cpp,$(TARGET_DIR)/%.d,$(SOURCES))

# --- Colors (optional) ---
# YELLOW = \033[1;33m
# GREEN  = \033[1;32m
# RED    = \033[1;31m
# RESET  = \033[0m

# --- Build Rules ---
.PHONY: all clean

all: $(COMPONENT_BINS)
	@echo "==> Build complete!"
	@scripts/execute $(DEF_MACHINES_NUMBER)
	@python3 analysis.py

# Rule for linking each component binary
$(TARGET_DIR)/components/%/main: $(TARGET_DIR)/src/components/%/main.o $(COMMON_OBJECTS)
	@echo "LD  components/$*"
	@mkdir -p $(dir $@)
	@$(CXX) $(LDFLAGS) $^ -o $@

# Rule for compiling any .cpp to .o under target/
$(TARGET_DIR)/%.o: $(ROOT_DIR)/%.cpp
	@echo "CC  $(patsubst $(ROOT_DIR)/%,%,$(basename $<))"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -c $< -o $@

# Dependency includes
-include $(DEPS)

# Clean target
clean:
	@echo "CLEAN"
	@rm -rf $(TARGET_DIR)
