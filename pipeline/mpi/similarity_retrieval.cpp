#include <mpi.h>
#include <iostream>
#include <vector>
#include <string>
#include <utility>

using namespace std;

// Define a structure to hold similarity results.
struct SimilarityResult {
    string imageUrl;                                // Image URL.
    vector<pair<string, double>> similarImages;     // List of (other image URL, similarity score) pairs.
};

vector<SimilarityResult> computeLocalTopK(int rank) {
    cout << "Rank " << rank << ": [1] Computing local TopK similarity results." << endl;
    vector<SimilarityResult> localResults;
    
    // TODO: Insert logic to read local feature data from BeeGFS and compute similarity.
    // For demonstration, create a dummy similarity result.
    SimilarityResult dummy;
    dummy.imageUrl = "dummy_image_from_rank_" + to_string(rank);
    dummy.similarImages.push_back(make_pair("dummy_similar_image", 0.99));
    localResults.push_back(dummy);
    
    cout << "Rank " << rank << ": [1] Completed local TopK computation." << endl;
    return localResults;
}

vector<SimilarityResult> mergeGlobalTopK(const vector< vector<SimilarityResult> >& allLocalResults) {
    cout << "Rank 0: [2] Merging local TopK results to compute global TopK." << endl;
    vector<SimilarityResult> globalResults;
    
    // TODO: Replace with merging logic (e.g., multi-way merge using min-heap).
    // For demonstration, concatenate all results.
    for (const auto &local : allLocalResults) {
        for (const auto &result : local) {
            globalResults.push_back(result);
        }
    }
    
    cout << "Rank 0: [2] Global TopK merge complete." << endl;
    return globalResults;
}

void performSimilarityRetrieval(int rank, int worldSize) {
    // Stage 1: Each process computes its local TopK similarity.
    vector<SimilarityResult> localTopK = computeLocalTopK(rank);
    
    // Stage 2: Master (rank 0) gathers local TopK results.
    if (rank == 0) {
        cout << "Rank 0: [3] Gathering local TopK results from all ranks." << endl;
        vector< vector<SimilarityResult> > allLocalResults(worldSize);
        allLocalResults[0] = localTopK;
        
        // TODO: For each non-master rank, receive local results (using MPI_Recv or MPI_Gather).
        cout << "Rank 0: [3] (Dummy) Collected local TopK results from other ranks." << endl;
        
        // Stage 3: Merge the collected results into a global TopK.
        vector<SimilarityResult> globalTopK = mergeGlobalTopK(allLocalResults);
        
        // Stage 4: Write the global TopK results to BeeGFS.
        cout << "Rank 0: [4] Storing global TopK results to BeeGFS." << endl;
        // TODO: Insert BeeGFS write operation for global results.
    } else {
        // Non-master ranks send their local TopK results to rank 0.
        cout << "Rank " << rank << ": [3] Sending local TopK results to Rank 0." << endl;
        // TODO: Serialize and send localTopK using MPI_Send.
    }
    
    MPI_Barrier(MPI_COMM_WORLD);
    cout << "Rank " << rank << ": [5] Finalizing Similarity Retrieval Job." << endl;
}

int main(int argc, char* argv[]) {
    MPI_Init(&argc, &argv);
    
    int rank, worldSize;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &worldSize);
    
    cout << "Rank " << rank << ": Starting Similarity Retrieval Job on " << worldSize << " processes." << endl;
    
    performSimilarityRetrieval(rank, worldSize);
    
    cout << "Rank " << rank << ": Exiting Similarity Retrieval Job." << endl;
    MPI_Finalize();
    return 0;
}