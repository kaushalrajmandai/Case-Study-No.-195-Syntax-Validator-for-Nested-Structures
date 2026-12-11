CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra

all: validate test_validator benchmark

validate: validator_cli.cpp validator.cpp validator.hpp
	$(CXX) $(CXXFLAGS) -o $@ validator_cli.cpp validator.cpp

test_validator: test_validator.cpp validator.cpp oracle.cpp validator.hpp oracle.hpp generators.hpp stack_variants.hpp
	$(CXX) $(CXXFLAGS) -o $@ test_validator.cpp validator.cpp oracle.cpp

benchmark: benchmark.cpp validator.cpp oracle.cpp validator.hpp oracle.hpp generators.hpp stack_variants.hpp
	$(CXX) $(CXXFLAGS) -o $@ benchmark.cpp validator.cpp oracle.cpp

test: test_validator
	./test_validator

# writes results/raw.jsonl, then Python (matplotlib) turns it into tables and figures
bench: benchmark
	./benchmark
	python3 make_figures.py

clean:
	rm -f validate test_validator benchmark
