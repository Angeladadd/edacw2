// feature_extractor.cpp
#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <filesystem>
#include <cstdlib>
#include <fmt/core.h>
#include <fmt/ranges.h>           // for fmt::join
#include "io_utils.h"             // get_image_urls_from_tsv, download_image
#include "preprocessing.h"        // preprocess_image, convert_to_tensor
#include "inference.h"            // create_ort_session, run_inference
#include "logging.h"              // LOG_I, LOG_W, LOG_E
#include "metrics.h"              // Collector

using namespace std;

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

    auto session = create_ort_session("/beegfs/almalinux/models/resnet50.onnx");

    // Stage 3: Process each URL
    #pragma omp parallel for
    for (const auto& url : imageUrls) {
        LOG_I("Task {}: [3] Processing URL: {}.", taskId, url);

        // 3a: Download image
        LOG_I("Task {}: [3a] Downloading image from URL: {} using HTTP/3.",
              taskId, url);
        cv::Mat image;
        if (!download_image(url, image)) {
            LOG_W("Task {}: [3a] Failed to download image from URL: {}.",
                  taskId, url);
            continue;
        }

        // 3b: Preprocess image
        LOG_I("Task {}: [3b] Preprocessing image.", taskId);
        auto preprocessedImage = preprocess_image(image);
        auto input_tensor      = convert_to_tensor(preprocessedImage);
        LOG_I("Task {}: [3b] Image preprocessed.", taskId);

        // 3c: Run inference
        LOG_I("Task {}: [3c] Running ResNet50 inference on the downloaded image.",
              taskId);
        auto features = run_inference(session, input_tensor);
        LOG_I("Task {}: [3c] Inference completed.", taskId);

        // 3d: Write feature
        LOG_I("Task {}: [3d] Writing extracted feature for URL: {} to BeeGFS.",
              taskId, url);
        string feat_str = fmt::format("{}", fmt::join(features, ","));
        #pragma omp critical(writeFeatures)
        {
            featureFile << url << '\t' << feat_str << '\n';
        }
        LOG_I("Task {}: [3d] Wrote features for URL: {}.", taskId, url);

        LOG_I("Task {}: [3] Finished processing URL: {}.", taskId, url);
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