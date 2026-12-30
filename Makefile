CXX ?= c++
CXXFLAGS ?= -O3 -Wall -Wextra -pedantic
CPPFLAGS += -Iinclude
LIB = build/libpath_newton.a

.PHONY: all test clean
all: $(LIB) build/solve

build:
	mkdir -p $@

build/%.o: src/%.cpp include/path_newton.hpp | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -c $< -o $@

$(LIB): build/path_newton.o build/tntp.o
	$(AR) rcs $@ $^

build/solve: examples/solve.cpp $(LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 $^ -o $@

build/test: tests/test.cpp $(LIB)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 $^ -o $@

test: build/test
	./build/test

clean:
	rm -rf build
