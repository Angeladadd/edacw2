#pragma once
#include <mpi.h>
#include <string>
#include <vector>

// MPI environment initialization
struct ClusterEnv {
    int rank;
    int size;
    std::string shared_path;

    static ClusterEnv init() {
        static bool initialized = false;
        static ClusterEnv env;
        
        if (!initialized) {
            MPI_Init(nullptr, nullptr);
            MPI_Comm_rank(MPI_COMM_WORLD, &env.rank);
            MPI_Comm_size(MPI_COMM_WORLD, &env.size);
            const char* path = std::getenv("SHARED_PATH");
            env.shared_path = path ? path : "/beegfs/almalinux";
            initialized = true;
        }
        return env;
    }
};

// Allocate tasks for each MPI rank based on the total number of tasks
inline std::vector<int> allocate_tasks(int total, int rank, int size) {
    const int base = total / size;
    const int remainder = total % size;
    const int start = rank * base + std::min(rank, remainder);
    const int end = start + base + (rank < remainder ? 1 : 0);
    
    std::vector<int> tasks;
    for (int i = start; i < end; ++i) {
        tasks.push_back(i);
    }
    return tasks;
}