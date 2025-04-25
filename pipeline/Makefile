# Makefile for building MPI applications:
# - feature_extraction: handles feature extraction job.
# - similarity_retrieval: handles similarity retrieval job.

# Compiler Settings
CXX = mpicxx
CXXFLAGS = -std=c++17 -O3 -fopenmp -march=native -I./include -I${ONNX_PATH}/include -I/usr/include/opencv4 -I/usr/include/openmpi-x86_64
LDFLAGS = -L${ONNX_PATH}/lib -lonnxruntime -lopenblas -lpthread -lcurl -lfmt \
			-lprometheus-cpp-core \
            -lprometheus-cpp-pull

# Dependency Paths
OPENCV_CFLAGS = $(shell pkg-config --cflags opencv4)
OPENCV_LIBS = $(shell pkg-config --libs opencv4)
ONNX_PATH = /home/almalinux/onnx

# Default target builds both executables.
all: feature_extraction similarity_retrieval

feature_extraction: feature_extraction.cpp
	${CXX} ${CXXFLAGS} ${OPENCV_CFLAGS} $^ -o $@ ${OPENCV_LIBS} ${LDFLAGS}

similarity_retrieval: similarity_retrieval.cpp
	${CXX} ${CXXFLAGS} ${OPENCV_CFLAGS} $^ -o $@ ${OPENCV_LIBS} ${LDFLAGS}

# Clean target to remove executables and object files.
clean:
	rm -f feature_extraction similarity_retrieval benchmark_fe benchmark_sr *.o

.PHONY: all clean

benchmark: benchmark_fe benchmark_sr

IPM_PREFIX = /opt/ipm

benchmark_fe: benchmark/benchmark_fe.cpp
	${CXX} ${CXXFLAGS} ${OPENCV_CFLAGS} $^ -o $@ ${OPENCV_LIBS} ${LDFLAGS} -lbenchmark

benchmark_sr: similarity_retrieval.cpp
	${CXX} ${CXXFLAGS} -DUSE_IPM ${OPENCV_CFLAGS} $^ -o $@ ${OPENCV_LIBS} ${LDFLAGS} -L$(IPM_PREFIX)/lib -Wl,-rpath,$(IPM_PREFIX)/lib \
	-lipm -lpapi -lrt -ldl