# --- Compiler and Flags ---

# Using riscv64-linux-gnu-g++ for cross-compilation.
# Flags enable C++17, all warnings, dependency generation, and static linking.
CXX = riscv64-linux-gnu-g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -MMD -MP -static
LDFLAGS = -static

# --- Project Structure ---
# Define root directories for source, includes, and build artifacts.
ROOT_DIR   = project
SRC_DIR    = $(ROOT_DIR)/src
INCLUDE_DIR= $(ROOT_DIR)/include
TARGET_DIR = target

# Add the include directory to the compiler flags
CXXFLAGS += -I$(INCLUDE_DIR)

# --- Source File Discovery ---
# Find all .cpp files within the main source directory.
SOURCES = $(shell find $(SRC_DIR) -type f -name "*.cpp")

# Identify the 'main.cpp' for each component. These will become executables.
COMPONENT_MAINS = $(wildcard $(SRC_DIR)/components/*/main.cpp)

# All other .cpp files are considered common code to be shared across components.
COMMON_SOURCES  = $(filter-out $(COMPONENT_MAINS),$(SOURCES))

# --- Target Definitions ---
# Generate object file paths for the common source files, preserving the directory structure under 'target'.
COMMON_OBJECTS = $(patsubst $(ROOT_DIR)/%.cpp,$(TARGET_DIR)/%.o,$(COMMON_SOURCES))

# Generate the final executable names from the component main files.
# e.g., 'project/src/components/ecu/main.cpp' -> 'target/components/ecu/main'
COMPONENT_BINS = $(patsubst $(SRC_DIR)/components/%/main.cpp,$(TARGET_DIR)/components/%/main,$(COMPONENT_MAINS))

# Generate a list of all dependency files (.d) that will be created by the compiler.
DEPS = $(patsubst $(ROOT_DIR)/%.cpp,$(TARGET_DIR)/%.d,$(SOURCES))


# --- Build Rules ---

.PHONY: all clean

# Default target: build all component executables.
all: $(COMPONENT_BINS)

# Rule to build a single component executable.
# Depends on its specific main.o and all common object files.
# e.g., target/components/ecu/main: target/src/components/ecu/main.o $(COMMON_OBJECTS)
$(TARGET_DIR)/components/%/main: $(TARGET_DIR)/src/components/%/main.o $(COMMON_OBJECTS)
	@echo "==> Linking component '$*' -> $@"
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) $^ -o $@

# Generic rule to compile any .cpp file from the project directory into an object file.
# The output path in 'target' mirrors the source path from 'project'.
# e.g., 'target/src/api/nic.o' is created from 'project/src/api/nic.cpp'
$(TARGET_DIR)/%.o: $(ROOT_DIR)/%.cpp
	@echo "==> Compiling $<"
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Include all the generated dependency files.
# The '-' prefix ensures that 'make' doesn't fail if the files don't exist yet.
-include $(DEPS)

# Rule to clean up all build artifacts.
clean:
	@echo "==> Cleaning build artifacts..."
	@rm -rf $(TARGET_DIR)
