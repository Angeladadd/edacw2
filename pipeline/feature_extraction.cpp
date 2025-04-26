#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <filesystem>
#include <cstdlib>
#include <chrono>
#include <sys/stat.h>
#include <fmt/core.h>
#include <fmt/ranges.h> // for fmt::join

#include <prometheus/exposer.h>
#include <prometheus/registry.h>
#include <prometheus/counter.h>
#include <prometheus/gauge.h>

#include "io_utils.h"
#include "preprocessing.h"
#include "inference.h"
#include "logging.h"

using namespace std;
using namespace prometheus;
using namespace std::chrono;


/**
 * @class FeatureExtractor
 * @brief A class for performing feature extraction on images with Prometheus metrics integration.
 *
 * The FeatureExtractor class is responsible for processing images, applying data augmentation,
 * running inference using an ONNX model, and extracting feature vectors. It integrates with
 * Prometheus to record various metrics such as processing times and image counts for profiling
 * and monitoring purposes.
 *
 * Metrics:
 * - Counters:
 *   - processed_images_: Tracks the number of images successfully processed.
 *   - inferenced_images_: Tracks the number of images that underwent inference.
 * - Gauges:
 *   - image_load_time_: Measures the time taken to load images.
 *   - preprocessing_time_: Measures the time spent on preprocessing and augmentation.
 *   - inference_time_: Measures the time taken for inference.
 *   - write_time_: Measures the time taken to write features to the output file.
 *   - total_time_: Measures the total time taken for processing each image.
 *
 * The class provides functionality to:
 * - Initialize Prometheus metrics.
 * - Perform feature extraction on a set of images listed in a shard file.
 * - Log progress and timing information at various stages of the feature extraction pipeline.
 */
class FeatureExtractor
{
    // Prometheus metrics
    Counter *processed_images_;
    Counter *inferenced_images_;
    Counter *loaded_images_;
    Counter *failed_images_;
    Gauge *preprocessing_time_;
    Gauge *inference_time_;
    Gauge *write_time_;
    Gauge *total_time_;
    Gauge *image_load_time_;

public:
    FeatureExtractor(std::shared_ptr<Registry> registry)
    {
        std::vector<std::pair<std::string, Gauge **>> gauges = {
            {"image_load_time", &image_load_time_},
            {"preprocessing_time", &preprocessing_time_},
            {"inference_time", &inference_time_},
            {"write_time", &write_time_},
            {"total_time", &total_time_}};

        for (const auto &[name, gauge] : gauges)
        {
            *gauge = &BuildGauge()
                          .Name(name)
                          .Register(*registry)
                          .Add({{"task", "feature_extraction"}});
        }

        std::vector<std::pair<std::string, Counter **>> counters = {
            {"loaded_images", &loaded_images_},
            {"failed_images", &failed_images_},
            {"processed_images", &processed_images_},
            {"inferenced_images", &inferenced_images_}};

        for (const auto &[name, counter] : counters)
        {
            *counter = &BuildCounter()
                            .Name(name)
                            .Register(*registry)
                            .Add({{"task", "feature_extraction"}});
        }
    }

    /**
     * @brief Perform feature extraction on a set of images listed in a shard file.
     *
     * This function reads image paths from a TSV shard, loads each image, applies
     * data augmentation, runs batch inference using an ONNX model, computes the
     * mean feature vector for each image, and writes the results to an output TSV.
     * It logs progress at four stages (request, read, process, complete) and
     * records timing and count metrics for profiling.
     *
     * Stage breakdown:
     *   1. Request shard file and open output feature file.
     *   2. Read image paths from the shard TSV.
     *   3. For each image path (parallelized with OpenMP):
     *      - Validate file existence and load the image.
     *      - Apply preprocessing and augmentation.
     *      - Convert images to an inference tensor and run batch inference.
     *      - Compute per-image mean features and serialize them.
     *      - Write the features to the output file in a thread-safe manner.
     *      - Update timing and processed-image counters.
     *   4. Close the feature output file and log completion.
     *
     * @param shardFilename  Path to the input TSV file containing image paths.
     * @param taskId         Identifier for the current extraction task (used in logs).
     * @param featuresDir    Directory in which to create the output feature TSV.
     * @param numAug         Number of augmented variants to generate per image.
     */
    void perform_feature_extraction(const string &shardFilename,
                                    int taskId,
                                    const string &featuresDir,
                                    int numAug)
    {
        // Stage 1: Log start
        LOG_I("Task {}: [1] Requesting shard file '{}' from BeeGFS.",
              taskId, shardFilename);

        string outFilename = featuresDir + "/features_" + to_string(taskId) + ".tsv";
        LOG_I("Task {}: [1] Writing features to file: {}.",
              taskId, outFilename);

        ofstream featureFile(outFilename, ios::out | ios::trunc);
        if (!featureFile)
        {
            LOG_E("Task {}: [1] Could not open feature output file '{}' for writing.",
                  taskId, outFilename);
            return;
        }

        // Stage 2: Read image
        LOG_I("Task {}: [2] Reading image paths from {}.",
              taskId, shardFilename);
        vector<string> imagePaths = get_image_path_from_tsv(shardFilename);

        auto session = create_ort_session("/beegfs/almalinux/models/vit_large.onnx");

        // Stage 3: Process each image
        LOG_I("Task {}: [3] Processing images.", taskId);
#pragma omp parallel for
        for (const auto &path : imagePaths)
        {

            auto start = high_resolution_clock::now();
            auto very_start = start;
            // Load image
            struct stat buffer;
            if (stat(path.c_str(), &buffer) != 0)
            {
                LOG_W("Task {}: [3] File not found: {}", taskId, path);
                failed_images_->Increment();
                continue;
            }
            cv::Mat image = cv::imread(path);
            if (image.empty())
            {
                LOG_W("Task {}: [3] Failed to read image from path: {}", taskId, path);
                failed_images_->Increment();
                continue;
            }
            image_load_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
            loaded_images_->Increment();
            start = high_resolution_clock::now();

            // Preprocess image
            auto aug_images = preprocess_image_with_aug(image, numAug);
            preprocessing_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
            auto input_tensor = convert_to_tensor(aug_images);
            start = high_resolution_clock::now();

            // Run inference
            auto features = run_batch_inference(session, input_tensor);
            inference_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
            inferenced_images_->Increment(aug_images.size());

            vector<float> mean_features(features[0].size(), 0.0f);
            for (const auto &feature : features)
            {
                for (size_t j = 0; j < feature.size(); ++j)
                {
                    mean_features[j] += feature[j];
                }
            }
            for (auto &val : mean_features)
            {
                val /= features.size();
            }
            string feat_str = fmt::format("{}", fmt::join(mean_features, ","));

            start = high_resolution_clock::now();
#pragma omp critical(writeFeatures)
            {
                featureFile << path << '\t' << feat_str << '\n';
            }
            write_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - start).count());
            processed_images_->Increment();

            total_time_->Set(duration_cast<milliseconds>(high_resolution_clock::now() - very_start).count());
        }

        // Stage 4: Completion
        featureFile.close();
        LOG_I("Task {}: [4] Completed feature extraction for shard '{}'.",
              taskId, shardFilename);
    }
};

int main(int argc, char *argv[])
{
    // Process command-line arguments
    if (argc < 4)
    {
        LOG_E("Usage: {} <shard_tsv> <feature_dir> numAug", argv[0]);
        return 1;
    }
    string shardFile = argv[1];
    string featureDir = argv[2];
    int numAug = atoi(argv[3]);

    // Determine task ID from SLURM array
    int taskId = 0;
    if (const char *arr = getenv("SLURM_ARRAY_TASK_ID"))
    {
        taskId = stoi(arr);
    }
    LOG_I("Task {} initialized.", taskId);

    // Set up shared directories
    filesystem::create_directories(featureDir);

    LOG_I("Task {}: Starting Feature Extraction Job on {}.",
          taskId, shardFile);

    // Initialize Prometheus metrics
    Exposer exposer{"0.0.0.0:1984"};
    auto registry = std::make_shared<Registry>();
    FeatureExtractor service = FeatureExtractor(registry);
    exposer.RegisterCollectable(registry);

    service.perform_feature_extraction(shardFile, taskId, featureDir, numAug);

    LOG_I("Task {}: Exiting Feature Extraction Job.", taskId);
    return 0;
}