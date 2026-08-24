CXX       = g++
CXXFLAGS  = -std=c++11 -Wall -Wextra -Wpedantic -MMD -MP
BUILD_DIR = build
TARGET    = $(BUILD_DIR)/at-server

SRC = main.cpp match.cpp dict.cpp at.cpp tty.cpp util.cpp selftest.cpp server.cpp
OBJ = $(SRC:%.cpp=$(BUILD_DIR)/%.o)
DEP = $(OBJ:.o=.d)

.PHONY: all clean test format format-check

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(BUILD_DIR)/%.o: %.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

test: $(TARGET)
	./$(TARGET) --selftest

format:
	clang-format -i $(SRC) $(wildcard *.h)

format-check:
	clang-format --dry-run --Werror $(SRC) $(wildcard *.h)

clean:
	rm -rf $(BUILD_DIR)

-include $(DEP)
