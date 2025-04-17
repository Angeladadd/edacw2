#include <mpi.h>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <filesystem>

#include "cluster_env.h"
#include "io_utils.h"

using namespace std;


void performFeatureExtraction(const string& shardFilename, int rank, int worldSize) {
    // Stage 1: Acquire TSV shard from BeeGFS.
    cout << "Rank " << rank << ": [1] Requesting shard file '" << shardFilename << "' from BeeGFS." << endl;
    
    // Stage 2: Read the TSV file to get image URLs.
    cout << "Rank " << rank << ": [2] Reading image URLs from " << shardFilename << "." << endl;
    vector<string> imageUrls = getImageUrlsFromTSV(shardFilename);

    
    // Stage 3: Process each image URL.

    // take first 10 URLs for testing
    imageUrls = vector<string>(imageUrls.begin(), imageUrls.begin() + 10);
    for (const string url : imageUrls) {
        cout << "Rank " << rank << ": [3] Processing URL: " << url << "." << endl;

        // Step 3a: Download image from URL.
        cout << "Rank " << rank << ": [3a] Downloading image from URL: " << url << " using HTTP/3." << endl;
        cv::Mat image;
        bool success = download_image(url, image);
        if (!success) {
            cout << "Rank " << rank << ": [3a] Failed to download image from URL: " << url << "." << endl;
            continue; // Skip to the next URL if download fails
        }

        // Step 3b: Run ResNet50 inference.
        cout << "Rank " << rank << ": [3b] Running ResNet50 inference on the downloaded image." << endl;
        // TODO: Insert image processing/inference logic.

        // Step 3c: Write feature to BeeGFS.
        cout << "Rank " << rank << ": [3c] Writing extracted feature for URL: " << url << " to BeeGFS." << endl;
        // TODO: Insert BeeGFS write operation.
        
        cout << "Rank " << rank << ": [3] Finished processing URL: " << url << "." << endl;
    }
    
    // Stage 4: Signal completion for this shard.
    cout << "Rank " << rank << ": [4] Completed feature extraction for shard '" << shardFilename << "'." << endl;
}

int main(int argc, char* argv[]) {
    // TODO: replace the hardcoded path with a command line argument
    string image_url_tsv = "/home/almalinux/beegfs🐝/image_urls.tsv";

    // Initialize MPI environment
    auto cluster = ClusterEnv::init();
    std::cout << "Process " << cluster.rank << "/" << cluster.size << " initialized\n";
    
    // Create necessary directories
    std::filesystem::create_directories(cluster.shared_path + "/images");
    std::filesystem::create_directories(cluster.shared_path + "/features");
    
    cout << "Rank " << cluster.rank << ": Starting Feature Extraction Job on " << cluster.size << " processes." << endl;
    
    performFeatureExtraction(image_url_tsv, cluster.rank, cluster.size);
    
    MPI_Barrier(MPI_COMM_WORLD);
    cout << "Rank " << cluster.rank << ": Exiting Feature Extraction Job." << endl;
    
    MPI_Finalize();
    return 0;
}