// feature_extractor.cpp
#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <filesystem>
#include <cstdlib>
#include <chrono>
#include <sys/stat.h> 
#include <fmt/core.h>
#include <fmt/ranges.h>           // for fmt::join

#include <prometheus/exposer.h>
#include <prometheus/registry.h>
#include <prometheus/counter.h>
#include <prometheus/gauge.h>

#include "io_utils.h"             // get_image_urls_from_tsv, download_image
#include "preprocessing.h"       // preprocess_image, convert_to_tensor
#include "inference.h"            // create_ort_session, run_inference
#include "logging.h"              // LOG_I, LOG_W, LOG_E

using namespace std;
using namespace prometheus;
using namespace std::chrono;

class FeatureExtractor {
    Counter* processed_images_;
    Counter* inferenced_images_;
    Gauge*   preprocessing_time_;
    Gauge*   inference_time_;
    Gauge*   write_time_;
    Gauge*   total_time_;
    Gauge*   image_load_time_;

    public:
    FeatureExtractor(std::shared_ptr<Registry> registry) {
        processed_images_ = &BuildCounter()
            .Name("processed_images")
            .Help("Number of processed images")
            .Register(*registry).Add({{"task", "feature_extraction"}});
        inferenced_images_ = &BuildCounter()
            .Name("inferenced_images")
            .Help("Number of inferenced images")
            .Register(*registry).Add({{"task", "feature_extraction"}});
        image_load_time_ = &BuildGauge()
            .Name("image_load_time")
            .Help("Time taken to load images")
            .Register(*registry).Add({{"task", "feature_extraction"}});
        preprocessing_time_ = &BuildGauge()
            .Name("preprocessing_time")
            .Help("Time taken for preprocessing")
            .Register(*registry).Add({{"task", "feature_extraction"}});
        inference_time_ = &BuildGauge()
            .Name("inference_time")
            .Help("Time taken for inference")
            .Register(*registry).Add({{"task", "feature_extraction"}});
        
        write_time_ = &BuildGauge()
            .Name("write_time")
            .Help("Time taken for writing features")
            .Register(*registry).Add({{"task", "feature_extraction"}});
        total_time_ = &BuildGauge()
            .Name("total_time")
            .Help("Total time taken for feature extraction")
            .Register(*registry).Add({{"task", "feature_extraction"}});
    }

    void perform_feature_extraction(const string& shardFilename,
                              int taskId,
                              const string& featuresDir,
                              int numAug)
    {
        // Stage 1: Log start
        LOG_I("Task {}: [1] Requesting shard file '{}' from BeeGFS.",
            taskId, shardFilename);

        string outFilename = featuresDir + "/features_" + to_string(taskId) + ".tsv";
        LOG_I("Task {}: [1] Writing features to file: {}.",
            taskId, outFilename);

        ofstream featureFile(outFilename, ios::out | ios::trunc);
        if (!featureFile) {
            LOG_E("Task {}: [1] Could not open feature output file '{}' for writing.",
                taskId, outFilename);
            return;
        }

        // Stage 2: Read URLs
        LOG_I("Task {}: [2] Reading image paths from {}.",
            taskId, shardFilename);
        vector<string> imagePaths = get_image_path_from_tsv(shardFilename);

        auto session = create_ort_session("/beegfs/almalinux/models/vit_large.onnx");

        // Stage 3: Process each URL
        LOG_I("Task {}: [3] Processing images.", taskId);
        #pragma omp parallel for
        for (const auto& path : imagePaths) {

            auto start = steady_clock::now();
            auto very_start = start;
            // Load image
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
            image_load_time_->Set( duration_cast<milliseconds>(steady_clock::now() - start).count());
            start = steady_clock::now();

            // Preprocess image
            auto aug_images = preprocess_image_with_aug(image, numAug);
            preprocessing_time_->Set( duration_cast<milliseconds>(steady_clock::now() - start).count());
            auto input_tensor = convert_to_tensor(aug_images);
            start = steady_clock::now();

            // Run inference
            auto features = run_batch_inference(session, input_tensor);
            inference_time_->Set( duration_cast<milliseconds>(steady_clock::now() - start).count());
            inferenced_images_->Increment(aug_images.size());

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

            start = steady_clock::now();
            #pragma omp critical(writeFeatures)
            {
                featureFile << path << '\t' << feat_str << '\n';
            }
            write_time_->Set( duration_cast<milliseconds>(steady_clock::now() - start).count());
            processed_images_->Increment();
            
            total_time_->Set( duration_cast<milliseconds>(steady_clock::now() - very_start).count());
        }

        // Stage 4: Completion
        featureFile.close();
        LOG_I("Task {}: [4] Completed feature extraction for shard '{}'.",
            taskId, shardFilename);
    }
};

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

    // Initialize Prometheus metrics
    // 1) 启动 HTTP 暴露器，监听 8080 端口
    Exposer exposer{"0.0.0.0:1984"};

    // 2) 创建一个 Registry 用于存放所有指标
    auto registry = std::make_shared<Registry>();
    FeatureExtractor service = FeatureExtractor(registry);
    exposer.RegisterCollectable(registry);

    service.perform_feature_extraction(shardFile, taskId, featuresPath, numAug);

    LOG_I("Task {}: Exiting Feature Extraction Job.", taskId);
    return 0;
}