.DEFAULT_GOAL := all
FLAGS := -std=c++17 $(OPT) -Wall -Wextra -Werror -pedantic -Isrc -Isrc/platform/linux_console
OBJECTS := $(addprefix $(OUT)/,$(patsubst %.cpp,%.o,$(patsubst ./%,%,$(SOURCES))))

.PHONY: all
all: $(OUT)/PocketOS

$(OUT)/PocketOS: $(OBJECTS) $(OUT)/configuration
	$(CXX) $(OPT) $(OBJECTS) -o $@

$(OUT)/%.o: %.cpp $(OUT)/configuration
	@mkdir -p $(@D)
	$(CXX) $(FLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)
