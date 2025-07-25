# Makefile for SO2 Project

# Define common variables
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Iinclude -MMD -MP
LDFLAGS =
TARGET_DIR = target
BIN_DIR = bin
PROJECT_NAME = so2_project

# Directories
SRCDIR = src
INCDIR = include

# Find all .cpp files in the source directory
SOURCES = $(shell find $(SRCDIR) -name "*.cpp")

# Define object files directory and names
# Object files will be placed in $(TARGET_DIR)
OBJECTS = $(patsubst $(SRCDIR)/%.cpp,$(TARGET_DIR)/%.o,$(SOURCES))

# Define dependency files directory and names
# Dependency files will be placed in $(TARGET_DIR)
DEPS = $(patsubst $(SRCDIR)/%.cpp,$(TARGET_DIR)/%.d,$(SOURCES))

# Define the executable path
EXECUTABLE = $(BIN_DIR)/$(PROJECT_NAME)

.PHONY: all clean debug

all: directories $(EXECUTABLE)

debug: CXXFLAGS += -g -DDEBUG
debug: all

directories:
	@mkdir -p $(TARGET_DIR)
	@mkdir -p $(BIN_DIR)

# Rule to build the executable
$(EXECUTABLE): $(OBJECTS)
	@echo "Linking $@"
	$(CXX) $(OBJECTS) -o $@ $(LDFLAGS)

# Rule to compile .cpp files into .o files
# The -MMD -MP flags automatically generate dependency (.d) files
$(TARGET_DIR)/%.o: $(SRCDIR)/%.cpp $(TARGET_DIR)/%.d
	@echo "Compiling $<"
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Include dependency files
# This ensures that if a header file changes, affected .cpp files are recompiled
-include $(DEPS)

clean:
	@echo "Cleaning project..."
	@rm -rf $(TARGET_DIR) $(BIN_DIR)
	@echo "Clean complete."
