# The source list is supplied by src/sources.sh via build.sh.
.DEFAULT_GOAL := all
OUT := build/fast
FLAGS := -std=c++17 -O1 -Wall -Wextra -Werror -pedantic -Isrc -Isrc/platform/linux_sdl
OBJECTS := $(patsubst ./%,%,$(SOURCES))
OBJECTS := $(addprefix $(OUT)/,$(OBJECTS:.cpp=.o))
GRAPHICS_TESTS := time_display clock_outlines pocketgui_components pocketgui_riddim_workspace
GRAPHICS_OBJECTS := $(addprefix $(OUT)/tests/,$(addsuffix .o,$(GRAPHICS_TESTS)))

.PHONY: all
all: $(OUT)/unit $(addprefix $(OUT)/,$(GRAPHICS_TESTS))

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

-include $(OBJECTS:.o=.d) $(GRAPHICS_OBJECTS:.o=.d)
