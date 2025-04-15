# Makefile for building MPI applications:
# - feature_extraction: handles feature extraction job.
# - similarity_retrieval: handles similarity retrieval job.

# Use mpic++ as the compiler to enable MPI support.
CXX      = mpic++
CXXFLAGS = -Wall -O2 -std=c++17

# Default target builds both executables.
all: feature_extraction similarity_retrieval

feature_extraction: feature_extraction.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^

similarity_retrieval: similarity_retrieval.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^

# Clean target to remove executables and object files.
clean:
	rm -f feature_extraction similarity_retrieval *.o

.PHONY: all clean