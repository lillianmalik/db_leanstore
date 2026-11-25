# SRC := src
# OBJ := obj
# BIN := bin
# EXECUTABLE := leanstore

# SRCS := $(wildcard $(SRC)/*.cpp)
# OBJS := $(patsubst $(SRC)/%.cpp,$(OBJ)/%.o,$(SRCS))
# INCS := -Iinclude/
# DIRS := $(OBJ)/ $(BIN)/
# EXEC := $(BIN)/$(EXECUTABLE)

# CXX = g++
# CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -g $(INCS)
# LDFLAGS :=

# all: $(EXEC)

# $(EXEC): $(OBJS)
# 	$(CXX) $(CXXFLAGS) $(OBJS) $(LDFLAGS) -o $(EXEC)

# $(OBJ)/%.o: $(SRC)/%.cpp
# 	$(CXX) $(CXXFLAGS) -c $< -o $@

# run: $(EXEC)
# 	./$(EXEC)

# clean:
# 	rm $(OBJ)/*.o $(EXEC)

# $(shell mkdir -p $(DIRS))

# .PHONY: run clean all


SRC := src
OBJ := obj
BIN := bin

INCS := -Iinclude/
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -g $(INCS)
LDFLAGS :=

DIRS := $(OBJ)/ $(OBJ)/benchmark/ $(BIN)/

# regular correctness-test executable
EXECUTABLE := $(BIN)/leanstore

TEST_SRCS := $(wildcard $(SRC)/*.cpp)
TEST_OBJS := $(patsubst $(SRC)/%.cpp,$(OBJ)/%.o,$(TEST_SRCS))

# separate performance benchmark executable
BENCH_EXECUTABLE := $(BIN)/benchmark

BENCH_CORE_SRCS := $(filter-out $(SRC)/main.cpp,$(wildcard $(SRC)/*.cpp))
BENCH_NESTED_SRCS := $(wildcard $(SRC)/benchmark/*.cpp)

BENCH_CORE_OBJS := $(patsubst $(SRC)/%.cpp,$(OBJ)/benchmark/core_%.o,$(BENCH_CORE_SRCS))
BENCH_NESTED_OBJS := $(patsubst $(SRC)/benchmark/%.cpp,$(OBJ)/benchmark/%.o,$(BENCH_NESTED_SRCS))

BENCH_OBJS := $(BENCH_CORE_OBJS) $(BENCH_NESTED_OBJS)

all: $(EXECUTABLE)

# correctness
$(EXECUTABLE): $(TEST_OBJS)
	$(CXX) $(CXXFLAGS) $(TEST_OBJS) $(LDFLAGS) -o $@

$(OBJ)/%.o: $(SRC)/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# benchmarks
$(BENCH_EXECUTABLE): $(BENCH_OBJS)
	$(CXX) $(CXXFLAGS) $(BENCH_OBJS) $(LDFLAGS) -o $@

$(OBJ)/benchmark/core_%.o: $(SRC)/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJ)/benchmark/%.o: $(SRC)/benchmark/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

run: $(EXECUTABLE)
	./$(EXECUTABLE)

benchmark: $(BENCH_EXECUTABLE)
	./$(BENCH_EXECUTABLE)

clean:
	rm -f $(OBJ)/*.o $(OBJ)/benchmark/*.o $(EXECUTABLE) $(BENCH_EXECUTABLE)

$(shell mkdir -p $(DIRS))

.PHONY: all run benchmark clean