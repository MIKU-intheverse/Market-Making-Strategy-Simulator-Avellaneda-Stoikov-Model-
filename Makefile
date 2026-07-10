CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Iinclude

SRC := src/Simulator.cpp
MAIN_SRC := src/main.cpp
TEST_SRC := tests/test_marketmaker.cpp

.PHONY: all run test clean

all: sim test

sim: $(SRC) $(MAIN_SRC)
	$(CXX) $(CXXFLAGS) $(SRC) $(MAIN_SRC) -o sim

test: $(SRC) $(TEST_SRC)
	$(CXX) $(CXXFLAGS) $(SRC) $(TEST_SRC) -o run_tests
	./run_tests

run: sim
	./sim

clean:
	rm -f sim run_tests sample_trial.csv
