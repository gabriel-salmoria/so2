include project.config

# --- Project Structure (define first so flags can use them) ---
ROOT_DIR     := project
SRC_DIR      := $(ROOT_DIR)/src
INCLUDE_DIR  := $(ROOT_DIR)/include
TARGET_DIR   := target

# --- Toolchain and Flags ---
CXX        := riscv64-linux-gnu-g++
AR         := riscv64-linux-gnu-ar
CXXFLAGS   := -std=c++17 -MMD -MP -static -O2 -ffunction-sections -fdata-sections
CXXFLAGS   += -I$(INCLUDE_DIR)
LDFLAGS    := -static -Wl,--gc-sections -s
MAKEFLAGS  += --silent

# --- Source Discovery ---
COMPONENT_MAINS := $(wildcard $(SRC_DIR)/components/*/*/main.cpp)
COMMON_SOURCES  := $(filter-out $(COMPONENT_MAINS),$(wildcard $(SRC_DIR)/**/*.cpp))

COMMON_OBJS     := $(patsubst $(SRC_DIR)/%.cpp,$(TARGET_DIR)/%.o,$(COMMON_SOURCES))
COMMON_LIB      := $(TARGET_DIR)/libcommon.a

COMPONENT_BINS  := $(patsubst $(SRC_DIR)/components/%/main.cpp,$(TARGET_DIR)/components/%/main,$(COMPONENT_MAINS))

# --- Targets ---
.PHONY: all clean

all: $(COMMON_LIB) $(COMPONENT_BINS)
	@echo "==> Build complete!"
	@scripts/execute $(DEF_MACHINES_NUMBER)
	@python3 tests/run_tests.py

clean:
	@echo "CLEAN"
	@rm -rf $(TARGET_DIR)/*

# --- Common Library ---
$(COMMON_LIB): $(COMMON_OBJS)
	@mkdir -p $(dir $@)
	@$(AR) rcs $@ $^

# --- Compile .cpp -> .o ---
$(TARGET_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -c $< -o $@

# --- Component Rules (automatic) ---
define build_component
$(patsubst $(SRC_DIR)/%.cpp,$(TARGET_DIR)/%.o,$(filter-out %/main.cpp,$(wildcard $(1)/*.cpp)))
endef

define component_rule
$2: $1 $(call build_component,$(dir $1)) $(COMMON_LIB)
	@echo "Building: $(subst $(SRC_DIR)/components/,,$(dir $1))"
	@mkdir -p $$(dir $$@)
	@$(CXX) $(CXXFLAGS) $(LDFLAGS) $$^ -o $$@
endef

$(foreach main,$(COMPONENT_MAINS), \
  $(eval $(call component_rule,$(main),$(patsubst $(SRC_DIR)/components/%/main.cpp,$(TARGET_DIR)/components/%/main,$(main)))) \
)

# --- Dependencies ---
-include $(wildcard $(TARGET_DIR)/**/*.d)
