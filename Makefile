include project.config

CXX       = riscv64-linux-gnu-g++
CXXFLAGS  = -std=c++17 -MMD -MP -static -fpermissive -I$(INCLUDE_DIR)
LDFLAGS   = -static
AR        = riscv64-linux-gnu-ar

ROOT_DIR    = project
SRC_DIR     = $(ROOT_DIR)/src
INCLUDE_DIR = $(ROOT_DIR)/include
TARGET_DIR  = target

MAKEFLAGS  += --silent

# --- Source discovery ---
COMPONENT_MAINS   = $(wildcard $(SRC_DIR)/components/*/*/main.cpp)
COMMON_SOURCES    = $(filter-out $(COMPONENT_MAINS),$(wildcard $(SRC_DIR)/**/*.cpp))

COMMON_OBJS       = $(patsubst $(SRC_DIR)/%.cpp,$(TARGET_DIR)/%.o,$(COMMON_SOURCES))
COMMON_LIB        = $(TARGET_DIR)/libcommon.a

COMPONENT_BINS    = $(patsubst $(SRC_DIR)/components/%/main.cpp,$(TARGET_DIR)/components/%/main,$(COMPONENT_MAINS))

# Map each component dir to its non-main cpp files
define component_objs
$1_OBJS := $(patsubst $(SRC_DIR)/%.cpp,$(TARGET_DIR)/%.o,$(filter-out $1/main.cpp,$(wildcard $1/*.cpp)))
endef

$(foreach compdir,$(sort $(dir $(COMPONENT_MAINS))),$(eval $(call component_objs,$(compdir))))

# --- Build rules ---
.PHONY: all clean

all: $(COMMON_LIB) $(COMPONENT_BINS)
	@echo "==> Build complete!"
	@scripts/execute $(DEF_MACHINES_NUMBER)
	@python3 analysis.py

# Common library
$(COMMON_LIB): $(COMMON_OBJS)
	@mkdir -p $(dir $@)
	@$(AR) rcs $@ $^

# Compile cpp -> o
$(TARGET_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -c $< -o $@

# Component binaries (explicit dependencies)
$(TARGET_DIR)/components/actuators/accelerator/main: $(SRC_DIR)/components/actuators/accelerator/main.cpp $(TARGET_DIR)/components/actuators/accelerator/Accelerator.o $(COMMON_LIB)
	@echo "Building: components/actuators/accelerator"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

$(TARGET_DIR)/components/actuators/brake/main: $(SRC_DIR)/components/actuators/brake/main.cpp $(TARGET_DIR)/components/actuators/brake/Brake.o $(COMMON_LIB)
	@echo "Building: components/actuators/brake"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

$(TARGET_DIR)/components/gateways/gateway/main: $(SRC_DIR)/components/gateways/gateway/main.cpp $(TARGET_DIR)/components/gateways/gateway/gateway.o $(COMMON_LIB)
	@echo "Building: components/gateways/gateway"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

$(TARGET_DIR)/components/sensors/acceleration_sensor/main: $(SRC_DIR)/components/sensors/acceleration_sensor/main.cpp $(TARGET_DIR)/components/sensors/acceleration_sensor/AccelerationSensor.o $(COMMON_LIB)
	@echo "Building: components/sensors/acceleration_sensor"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

$(TARGET_DIR)/components/sensors/speed_sensor/main: $(SRC_DIR)/components/sensors/speed_sensor/main.cpp $(TARGET_DIR)/components/sensors/speed_sensor/SpeedSensor.o $(COMMON_LIB)
	@echo "Building: components/sensors/speed_sensor"
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

# Clean
clean:
	@echo "CLEAN"
	@rm -rf $(TARGET_DIR)

# Include dependencies
-include $(wildcard $(TARGET_DIR)/**/*.d)
