# Compiler Settings
CXX = mpicxx
CXXFLAGS = -std=c++17 -O3 -fopenmp -march=native -I./include -I${ONNX_PATH}/include -I/usr/include/opencv4 -I/usr/include/openmpi-x86_64
LDFLAGS = -L${ONNX_PATH}/lib -lonnxruntime -lopenblas -lpthread -lcurl

# Dependency Paths
OPENCV_CFLAGS = $(shell pkg-config --cflags opencv4)
OPENCV_LIBS = $(shell pkg-config --libs opencv4)
ONNX_PATH = /home/almalinux/onnx

# Targets
TARGET = image_processor
VIEWER = feature_viewer
TEST_PROCS = 4  # 默认测试进程数

all: ${TARGET} ${VIEWER}

${TARGET}: src/main.cpp
	@echo "Building with OpenMP+MPI support"
	${CXX} ${CXXFLAGS} ${OPENCV_CFLAGS} $^ -o $@ ${OPENCV_LIBS} ${LDFLAGS}

${VIEWER}: src/feature_viewer.cpp
	@echo "Building feature viewer"
	${CXX} ${CXXFLAGS} $^ -o $@

test: ${TARGET}
	@echo "Running local test with ${TEST_PROCS} processes"
	mpirun -np ${TEST_PROCS} ./${TARGET}

clean:
	rm -f ${TARGET} ${VIEWER}

.PHONY: all test clean