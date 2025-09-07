include project.config

# --- Compiler and Flags ---
CXX = riscv64-linux-gnu-g++
CXXFLAGS = -std=c++17 -MMD -MP -static #-Wall -Wextra -Wpedantic
LDFLAGS = -static

# --- Project Structure ---
ROOT_DIR    = project
SRC_DIR     = $(ROOT_DIR)/src
INCLUDE_DIR = $(ROOT_DIR)/include
TARGET_DIR  = target

CXXFLAGS += -I$(INCLUDE_DIR)
MAKEFLAGS += --silent

# --- Source File Discovery ---
# Find all main.cpp files: src/components/{type}/{name}/main.cpp
COMPONENT_MAINS = $(wildcard $(SRC_DIR)/components/*/*/main.cpp)

# Find all component source files (excluding main.cpp): src/components/{type}/{name}/*.cpp
COMPONENT_SOURCES = $(filter-out $(COMPONENT_MAINS),$(wildcard $(SRC_DIR)/components/*/*/*.cpp))

# Find all common source files (API files)
COMMON_SOURCES = $(shell find $(SRC_DIR) -name "*.cpp" -not -path "$(SRC_DIR)/components/*")

# Generate output binary targets: target/components/{type}/{name}/main
COMPONENT_BINS = $(patsubst $(SRC_DIR)/components/%/main.cpp,$(TARGET_DIR)/components/%/main,$(COMPONENT_MAINS))

# --- Build Rules ---
.PHONY: all clean

all: $(COMPONENT_BINS)
	@echo "==> Build complete!"
	@scripts/execute $(DEF_MACHINES_NUMBER)
	@python3 analysis.py

# --- Define the rules for specific components ---

# Rule for actuators/accelerator
$(TARGET_DIR)/components/actuators/accelerator/main: $(SRC_DIR)/components/actuators/accelerator/main.cpp $(SRC_DIR)/components/actuators/accelerator/Accelerator.cpp $(COMMON_SOURCES)
	@echo "Building: components/actuators/accelerator"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

# Rule for actuators/brake
$(TARGET_DIR)/components/actuators/brake/main: $(SRC_DIR)/components/actuators/brake/main.cpp $(SRC_DIR)/components/actuators/brake/Brake.cpp $(COMMON_SOURCES)
	@echo "Building: components/actuators/brake"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

# Rule for gateways/ecu
$(TARGET_DIR)/components/gateways/ecu/main: $(SRC_DIR)/components/gateways/ecu/main.cpp $(SRC_DIR)/components/gateways/ecu/ecu.cpp $(COMMON_SOURCES)
	@echo "Building: components/gateways/ecu"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

# Rule for sensors/acceleration_sensor
$(TARGET_DIR)/components/sensors/acceleration_sensor/main: $(SRC_DIR)/components/sensors/acceleration_sensor/main.cpp $(SRC_DIR)/components/sensors/acceleration_sensor/AccelerationSensor.cpp $(COMMON_SOURCES)
	@echo "Building: components/sensors/acceleration_sensor"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

# Rule for sensors/speed_sensor
$(TARGET_DIR)/components/sensors/speed_sensor/main: $(SRC_DIR)/components/sensors/speed_sensor/main.cpp $(SRC_DIR)/components/sensors/speed_sensor/SpeedSensor.cpp $(COMMON_SOURCES)
	@echo "Building: components/sensors/speed_sensor"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

# Clean target
clean:
	@echo "CLEAN"
	@rm -rf $(TARGET_DIR)

# Include dependency files
-include $(shell find $(TARGET_DIR) -name "*.d" 2>/dev/null)
