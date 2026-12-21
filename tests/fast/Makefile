# The source list is supplied by src/sources.sh via build.sh.
.DEFAULT_GOAL := all
OUT := build/fast
# Exercise Alarm (enabled by the RAITH NULL/desktop profiles) without bringing in external rendering dependencies.
FLAGS := -std=c++17 -O1 -DPOCKET_OS_APP_ALARM=1 -Wall -Wextra -Werror -pedantic -Isrc -Isrc/platform/linux_sdl
OBJECTS := $(patsubst ./%,%,$(SOURCES))
OBJECTS := $(addprefix $(OUT)/,$(OBJECTS:.cpp=.o))
STANDALONE_TESTS := time_display clock_outlines pocketgui_components pocketgui_riddim_workspace wasm_heap
STANDALONE_OBJECTS := $(addprefix $(OUT)/tests/,$(addsuffix .o,$(STANDALONE_TESTS)))

.PHONY: all
all: $(OUT)/unit $(addprefix $(OUT)/,$(STANDALONE_TESTS))

$(OUT)/unit: $(OBJECTS) $(OUT)/configuration
	$(CXX) $(OBJECTS) -o $@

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

# Compile the actual guest allocator under distinct symbols so host libc stays intact.
$(OUT)/tests/wasm_heap_allocator.o: src/platform/atum/interactive/allocator.cpp $(OUT)/configuration
	@mkdir -p $(@D)
	$(CXX) $(FLAGS) -Dmalloc=pocket_test_malloc -Dfree=pocket_test_free -MMD -MP -c $< -o $@

$(OUT)/wasm_heap: $(OUT)/tests/wasm_heap.o $(OUT)/tests/wasm_heap_allocator.o
	$(CXX) $^ -o $@

-include $(OBJECTS:.o=.d) $(STANDALONE_OBJECTS:.o=.d) $(OUT)/tests/wasm_heap_allocator.d
