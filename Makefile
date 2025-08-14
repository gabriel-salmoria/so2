# Makefile for SO2 Project

# Define common variables
CXX = riscv64-linux-gnu-g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Iinclude -MMD -MP -static
LDFLAGS = -static
TARGET_DIR = target
BIN_DIR = bin
PROJECT_NAME = so2_project

# Directories
SRCDIR = src
INCDIR = include

# Find all .cpp files in the source directory
SOURCES = $(shell find $(SRCDIR) -type f -name "*.cpp")

# Define object files directory and names
OBJECTS = $(patsubst $(SRCDIR)/%.cpp,$(TARGET_DIR)/%.o,$(SOURCES))

# Define dependency files directory and names
DEPS = $(patsubst $(SRCDIR)/%.cpp,$(TARGET_DIR)/%.d,$(SOURCES))

# Define the executable path
EXECUTABLE = $(BIN_DIR)/$(PROJECT_NAME)

.PHONY: all clean debug hello

all: directories $(EXECUTABLE)

debug: CXXFLAGS += -g -DDEBUG
debug: all

hello: directories $(TARGET_DIR)/main

directories:
	@mkdir -p $(TARGET_DIR) $(BIN_DIR)

# Rule to build the general executable statically
$(EXECUTABLE): $(OBJECTS)
	@echo "Linking $@ statically"
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)

# Rule to build the 'hello' target statically
$(TARGET_DIR)/main: $(TARGET_DIR)/hello/hello_world.o
	@echo "Linking hello executable statically: $@"
	$(CXX) $< -o $@ $(LDFLAGS)

# Rule to compile .cpp files into .o files
$(TARGET_DIR)/%.o: $(SRCDIR)/%.cpp
	@echo "Compiling $<"
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Include dependency files
-include $(DEPS)

clean:
	@echo "Cleaning project..."
	@rm -rf $(TARGET_DIR) $(BIN_DIR)
	@echo "Clean complete."
