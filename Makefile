CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -g -Wall -Wextra -Wpedantic
BUILD ?= build

LIB_SOURCES := $(filter-out src/main.cpp,$(wildcard src/*.cpp))
LIB_OBJECTS := $(patsubst src/%.cpp,$(BUILD)/%.o,$(LIB_SOURCES))

.PHONY: all test resolution-example sanitize clean
all: $(BUILD)/bminor

$(BUILD)/bminor: $(LIB_OBJECTS) $(BUILD)/main.o
	$(CXX) $(CXXFLAGS) $^ $(LDFLAGS) -o $@

$(BUILD)/tests: $(LIB_OBJECTS) $(BUILD)/tests.o
	$(CXX) $(CXXFLAGS) $^ $(LDFLAGS) -o $@

$(BUILD)/symbol-tests: $(LIB_OBJECTS) $(BUILD)/symbol-tests.o
	$(CXX) $(CXXFLAGS) $^ $(LDFLAGS) -o $@

$(BUILD)/symbol-tests.o: tests/symbol_tests.cpp
	@mkdir -p $(BUILD)
	$(CXX) -Iinclude $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

resolution-example: $(BUILD)/resolve-example

$(BUILD)/resolve-example: $(LIB_OBJECTS) $(BUILD)/resolution-driver.o
	$(CXX) $(CXXFLAGS) $^ $(LDFLAGS) -o $@

$(BUILD)/resolution-driver.o: examples/resolution_driver.cpp
	@mkdir -p $(BUILD)
	$(CXX) -Iinclude $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.o: src/%.cpp
	@mkdir -p $(BUILD)
	$(CXX) -Iinclude $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/tests.o: tests/tests.cpp
	@mkdir -p $(BUILD)
	$(CXX) -Iinclude $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

test: $(BUILD)/tests $(BUILD)/symbol-tests
	"$(abspath $(BUILD)/tests)"
	"$(abspath $(BUILD)/symbol-tests)"

sanitize:
	$(MAKE) BUILD=build-sanitize CXXFLAGS="-std=c++17 -O1 -g -Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-omit-frame-pointer" all test

clean:
	rm -rf $(BUILD)

-include $(wildcard $(BUILD)/*.d)
