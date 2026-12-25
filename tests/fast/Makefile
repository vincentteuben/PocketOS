# The source list is supplied by src/sources.sh via build.sh.
.DEFAULT_GOAL := all
OUT := build/fast
# Exercise Alarm (enabled by the RAITH NULL/desktop profiles) without bringing in external rendering dependencies.
FLAGS := -std=c++17 -O1 -DPOCKETOS_CONTRACT_BACKENDS=1 -DPOCKET_OS_APP_ALARM=1 -DPOCKETOS_GRAPHICS_RETAINED_REGIONS=1 -DPOCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS=64 -DPOCKETOS_GRAPHICS_GLYPH_CACHE_EDGE=48 -DPOCKETOS_GRAPHICS_LARGE_GLYPH_CACHE_SLOTS=16 -Wall -Wextra -Werror -pedantic -Isrc -Isrc/platform/linux_sdl
OBJECTS := $(patsubst ./%,%,$(SOURCES))
OBJECTS := $(addprefix $(OUT)/,$(OBJECTS:.cpp=.o))
GRAPHICS_TESTS := native_graphics time_display clock_outlines pocketgui_components pocketgui_riddim_workspace
GRAPHICS_OBJECTS := $(addprefix $(OUT)/tests/,$(addsuffix .o,$(GRAPHICS_TESTS)))

.PHONY: all
all: $(OUT)/unit $(OUT)/vm_contract_bridge $(OUT)/pvm_fuzz $(OUT)/pvm_contract_examples $(addprefix $(OUT)/,$(GRAPHICS_TESTS))

$(OUT)/unit: $(OBJECTS) $(OUT)/configuration
	$(CXX) $(OBJECTS) -o $@

$(OUT)/pvm_contract_examples: $(OUT)/tests/pvm_contract_examples.o $(OUT)/src/vm/vm.o
	$(CXX) $^ -o $@

$(OUT)/pvm_fuzz: $(OUT)/tests/pvm_fuzz.o $(OUT)/src/vm/vm.o
	$(CXX) $^ -o $@

$(OUT)/vm_contract_bridge: $(OUT)/tests/vm_contract_bridge.o $(OUT)/src/vm/vm.o
	$(CXX) $^ -o $@

$(OUT)/%.o: %.cpp $(OUT)/configuration
	@mkdir -p $(@D)
	$(CXX) $(FLAGS) -MMD -MP -c $< -o $@

$(OUT)/time_display: $(OUT)/tests/time_display.o
	$(CXX) $< -o $@

$(OUT)/clock_outlines: $(OUT)/tests/clock_outlines.o
	$(CXX) $< -o $@

$(OUT)/pocketgui_components: $(OUT)/tests/pocketgui_components.o $(OUT)/src/core/gui_objects.o
	$(CXX) $^ -o $@

$(OUT)/pocketgui_riddim_workspace: $(OUT)/tests/pocketgui_riddim_workspace.o $(OUT)/src/core/gui_objects.o
	$(CXX) $^ -o $@

$(OUT)/native_graphics: $(OUT)/tests/native_graphics.o $(OUT)/src/graphics/rasta/src/rasta.o $(OUT)/src/graphics/kehmra/src/kehmra.o $(OUT)/src/graphics/fenix/fenix3d.o
	$(CXX) $^ -o $@

-include $(OBJECTS:.o=.d) $(GRAPHICS_OBJECTS:.o=.d) $(OUT)/tests/pvm_fuzz.d $(OUT)/tests/vm_contract_bridge.d $(OUT)/tests/pvm_contract_examples.d
