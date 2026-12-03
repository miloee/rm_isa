CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra
rmsim: sim.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

clean:
	rm -f rmsim

.PHONY: clean
