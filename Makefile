# Compiler and flags
CXX = riscv64-linux-gnu-g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Iinclude -MMD -MP -static
LDFLAGS = -static

TARGET_DIR = target
SRCDIR = src

# Find all .cpp files
SOURCES = $(shell find $(SRCDIR) -type f -name "*.cpp")

# Split sources: component mains vs common code
COMPONENT_MAINS = $(wildcard $(SRCDIR)/components/*/main.cpp)
COMMON_SOURCES  = $(filter-out $(COMPONENT_MAINS),$(SOURCES))

# Objects for common code
COMMON_OBJECTS = $(patsubst $(SRCDIR)/%.cpp,$(TARGET_DIR)/%.o,$(COMMON_SOURCES))
COMMON_DEPS    = $(patsubst $(SRCDIR)/%.cpp,$(TARGET_DIR)/%.d,$(COMMON_SOURCES))

# Component executables
COMPONENT_BINS = $(patsubst $(SRCDIR)/components/%/main.cpp,$(TARGET_DIR)/components/%/main,$(COMPONENT_MAINS))

.PHONY: all clean components

all: directories components

components: $(COMPONENT_BINS)

directories:
	@mkdir -p $(TARGET_DIR)

# Rule: build each component executable
$(TARGET_DIR)/components/%/main: $(TARGET_DIR)/components/%/main.o $(COMMON_OBJECTS)
	@echo "Linking component $* ..."
	@mkdir -p $(dir $@)
	$(CXX) $^ -o $@ $(LDFLAGS)

# Compile cpp → o
$(TARGET_DIR)/%.o: $(SRCDIR)/%.cpp
	@echo "Compiling $<"
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Dependencies
-include $(COMMON_DEPS)

clean:
	@echo "Cleaning..."
	@rm -rf $(TARGET_DIR)
