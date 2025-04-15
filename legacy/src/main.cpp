// main.cpp
#include "distributed_tools.h"
#include "image_downloader.h"
#include "image_processor.h"
#include "inference_engine.h"
#include <fstream>
#include <filesystem>

int main(int argc, char** argv) {
    // Initialize MPI environment
    auto cluster = ClusterEnv::init();
    std::cout << "Process " << cluster.rank << "/" << cluster.size << " initialized\n";
    
    // Create necessary directories
    std::filesystem::create_directories(cluster.shared_path + "/images");
    std::filesystem::create_directories(cluster.shared_path + "/features");
    
    // Load TSV file
    std::vector<std::string> urls;
    std::ifstream fin(cluster.shared_path + "/open-images-dataset-train0.tsv");  // Changed to .tsv extension
    std::string line;

    // Skip file header
    std::getline(fin, line);

    // Extract first column from each line
    // for testing, only use the first 20 lines
    while (std::getline(fin, line) && urls.size() < 20) {
        size_t tab_pos = line.find('\t');
        urls.push_back((tab_pos != std::string::npos) ? 
                    line.substr(0, tab_pos) : line);
    }

std::cout << "Process " << cluster.rank << ": Loaded " << urls.size() << " URLs\n";
    // Allocate tasks
    auto my_tasks = allocate_tasks(urls.size(), cluster.rank, cluster.size);
    std::cout << "Process " << cluster.rank << ": Assigned " << my_tasks.size() << " tasks\n";
    
    // Create model session (independent for each process)
    auto session = create_ort_session(cluster.shared_path + "/models/resnet50.onnx");
    std::cout << "Process " << cluster.rank << ": Created ONNX session\n";
    
    #pragma omp parallel for
    for (int task_id : my_tasks) {
        try {
            // Download image
            std::string img_path = cluster.shared_path + "/images/img_" + 
                                 std::to_string(task_id) + ".jpg";
            if (!download_image(urls[task_id], img_path)) {
                std::cerr << "Process " << cluster.rank << ": Failed to download image " << task_id << "\n";
                continue;
            }
            
            // Process image
            cv::Mat image = cv::imread(img_path);
            if (image.empty()) {
                std::cerr << "Process " << cluster.rank << ": Failed to read image " << task_id << "\n";
                continue;
            }
            auto processed = preprocess_image(image);
            auto input_tensor = convert_to_tensor(processed);
            
            // Run inference
            auto features = run_inference(session, input_tensor);
            
            // Save results
            std::string output_path = cluster.shared_path + "/features/feat_" +
                                    std::to_string(task_id) + ".bin";
            std::ofstream fout(output_path, std::ios::binary);
            fout.write(reinterpret_cast<char*>(features.data()), 
                     features.size() * sizeof(float));
        } catch (const std::exception& e) {
            std::cerr << "Process " << cluster.rank << ": Error processing task " << task_id 
                      << ": " << e.what() << "\n";
        }
    }
    std::cout << "Process " << cluster.rank << ": Completed all tasks\n";
    
    MPI_Finalize();
    return 0;
}