#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <filesystem>
#include <cstdlib>
#include <curl/curl.h> 
#include <fmt/core.h>
#include <fmt/ranges.h>           // for fmt::join
#include "io_utils.h"             // get_image_urls_from_tsv, download_image
#include "preprocessing.h"        // preprocess_image, convert_to_tensor
#include "inference.h"            // create_ort_session, run_inference
#include "logging.h"              // LOG_I, LOG_W, LOG_E
#include "metrics.h"              // Collector
#include "producer_consumer.h"

using namespace std;

struct ProcessingTask {
    string url;
    cv::Mat image;
    bool is_valid = false;
};

void perform_feature_extraction(const string& shardFilename,
                              int taskId,
                              const string& featuresDir,
                              metrics::Collector& collector)
{
    // Stage 1: Log start
    LOG_I("Task {}: [1] Requesting shard file '{}' from BeeGFS.",
          taskId, shardFilename);

    string outFilename = featuresDir + "/features_" + to_string(taskId) + ".tsv";
    LOG_I("Task {}: [1] Writing features to file: {}.",
          taskId, outFilename);

    ofstream featureFile(outFilename, ios::out | ios::trunc);
    if (!featureFile) {
        LOG_E("Task {}: Could not open feature output file '{}' for writing.",
              taskId, outFilename);
        return;
    }

    // Stage 2: Read URLs
    LOG_I("Task {}: [2] Reading image URLs from {}.",
          taskId, shardFilename);
    vector<string> imageUrls = get_image_urls_from_tsv(shardFilename);

    auto session = create_ort_session("/beegfs/almalinux/models/model.onnx");

    // ================== Stage 3: Producer-Consumer Pattern ==================
    pc::ConcurrentQueue<ProcessingTask> queue(128);  // The queue can cache up to 128 tasks
    atomic<bool> download_complete{false};

    // Producer thread: Multi-threaded downloading
    thread producer([&] {
        #pragma omp parallel for num_threads(18)  // Use 18 download threads
        for (size_t i = 0; i < imageUrls.size(); ++i) {
            const auto& url = imageUrls[i];
            ProcessingTask task;
            task.url = url;
            task.is_valid = download_image(url, task.image);
            
            if (!task.is_valid) {
                LOG_W("Task {}: [3a] Failed to download {}", taskId, url);
                continue;
            }

            // Blocking push until successful
            while (!queue.push(task)) {
                this_thread::sleep_for(10ms);
            }
        }
        download_complete = true;
    });

    // Consumer thread pool (using 3 CPU cores)
    #pragma omp parallel num_threads(3)  // Specify 3 consumer threads
    {
        #pragma omp single  // Only one thread executes task distribution
        {
            while (!download_complete || !queue.empty()) {
                ProcessingTask task;
                if (queue.try_pop(task)) {
                    #pragma omp task firstprivate(task)  // Create a task
                    {
                        // Process a single task
                        if (task.is_valid) {
                            const int num_aug = 4;
                            auto aug_images = preprocess_image_with_aug(task.image, num_aug);
                            auto input_tensor = convert_to_tensor(aug_images);
                            auto features = run_batch_inference(session, input_tensor);
                            // compute the mean of the features
                            vector<float> mean_features(features[0].size(), 0.0f);
                            for (const auto& feature : features) {
                                for (size_t j = 0; j < feature.size(); ++j) {
                                    mean_features[j] += feature[j];
                                }
                            }
                            for (auto& val : mean_features) {
                                val /= num_aug;
                            }

                            string feat_str = fmt::format("{}", fmt::join(mean_features, ","));
                            
                            #pragma omp critical(writeFeatures)
                            {
                                featureFile << task.url << '\t' << feat_str << '\n';
                                // collector.incCounter("feature_extraction_completed");
                            }
                        }
                    }
                } else {
                    #pragma omp taskyield  // Yield CPU when the queue is empty
                }
            }
        }
    } 

    // Wait for threads to complete
    producer.join();

    // Stage 4: Completion
    featureFile.close();
    LOG_I("Task {}: [4] Completed feature extraction for shard '{}'.",
          taskId, shardFilename);
}

int main(int argc, char* argv[])
{
    if (argc < 2) {
        LOG_E("Usage: {} <shard_tsv>", argv[0]);
        return 1;
    }
    string shardFile = argv[1];

    const std::string dir  = "/var/lib/node_exporter/textfile_collector";
    const std::string file = "custom_metrics.prom";

    metrics::Collector collector(dir, file);

    // Determine task ID from SLURM array
    int taskId = 0;
    if (const char* arr = getenv("SLURM_ARRAY_TASK_ID")) {
        taskId = stoi(arr);
    }
    LOG_I("Task {} initialized.", taskId);

    // Set up shared directories
    string sharedPath   = getenv("SHARED_PATH") ? getenv("SHARED_PATH")
                                                 : "/beegfs/almalinux";
    string featuresPath = sharedPath + "/features";
    filesystem::create_directories(featuresPath);

    LOG_I("Task {}: Starting Feature Extraction Job on {}.",
          taskId, shardFile);
    perform_feature_extraction(shardFile, taskId, featuresPath, collector);

    collector.writeMetrics();

    LOG_I("Task {}: Exiting Feature Extraction Job.", taskId);
    return 0;
}