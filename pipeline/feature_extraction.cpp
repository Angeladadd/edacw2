// feature_extractor.cpp
#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <filesystem>
#include <cstdlib>
#include <sys/stat.h> 
#include <fmt/core.h>
#include <fmt/ranges.h>           // for fmt::join
#include "io_utils.h"             // get_image_urls_from_tsv, download_image
#include "preprocessing.h"       // preprocess_image, convert_to_tensor
#include "inference.h"            // create_ort_session, run_inference
#include "logging.h"              // LOG_I, LOG_W, LOG_E
#include "metrics.h"              // Collector

using namespace std;

void perform_feature_extraction(const string& shardFilename,
                              int taskId,
                              const string& featuresDir,
                              int numAug,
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
    vector<string> imagePaths = get_image_path_from_tsv(shardFilename);

    auto session = create_ort_session("/beegfs/almalinux/models/vit_large.onnx");

    // Stage 3: Process each URL
    LOG_I("Task {}: [3] Processing images.", taskId);
    #pragma omp parallel for
    for (const auto& path : imagePaths) {

        // 检查文件是否存在
        struct stat buffer;
        if (stat(path.c_str(), &buffer) != 0) {
            LOG_W("Task {}: [3] File not found: {}", taskId, path);
            continue;
        }
        cv::Mat image = cv::imread(path);
        if (image.empty()) {
            LOG_W("Task {}: [3] Failed to read image from path: {}", taskId, path);
            continue;
        }

        auto aug_images = preprocess_image_with_aug(image, numAug);
        auto input_tensor = convert_to_tensor(aug_images);
        auto features = run_batch_inference(session, input_tensor);
        vector<float> mean_features(features[0].size(), 0.0f);
        for (const auto& feature : features) {
            for (size_t j = 0; j < feature.size(); ++j) {
                mean_features[j] += feature[j];
            }
        }
        for (auto& val : mean_features) {
            val /= features.size();
        }
        string feat_str = fmt::format("{}", fmt::join(mean_features, ","));
        #pragma omp critical(writeFeatures)
        {
            featureFile << path << '\t' << feat_str << '\n';
        }
        // collector.incCounter("feature_extraction_completed");
    }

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
    int numAug = 0;
    if (argc > 2) {
        numAug = stoi(argv[2]);
    }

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
    perform_feature_extraction(shardFile, taskId, featuresPath, numAug, collector);

    collector.writeMetrics();

    LOG_I("Task {}: Exiting Feature Extraction Job.", taskId);
    return 0;
}