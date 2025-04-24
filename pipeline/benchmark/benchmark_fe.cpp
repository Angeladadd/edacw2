// Benchmark for feature extraction

#include <benchmark/benchmark.h>
#include <opencv2/opencv.hpp>
#include "preprocessing.h"  // preprocess_image_with_aug, convert_to_tensor
#include "inference.h"      // create_ort_session, run_batch_inference

// Global ORT environment and session pointers
static Ort::Env* ort_env = nullptr;
static Ort::Session* ort_session = nullptr;

// Initialize ORT environment and session once
static void InitializeOrt() {
    if (!ort_env) {
        ort_env = new Ort::Env(ORT_LOGGING_LEVEL_WARNING, "benchmark");
    }
    if (!ort_session) {
        Ort::SessionOptions options;
        options.SetIntraOpNumThreads(1);
        ort_session = new Ort::Session(*ort_env, "/beegfs/almalinux/models/vit_large.onnx", options);
    }
}

// Benchmark: image preprocessing + tensor conversion
static void BM_Preprocess(benchmark::State& state) {
    InitializeOrt();
    cv::Mat img = cv::imread("/beegfs/almalinux/images/n01693334_10456.JPEG", cv::IMREAD_COLOR);
    int numAug = state.range(0);
    for (auto _ : state) {
        auto aug_images = preprocess_image_with_aug(img, numAug);
        auto input_tensor = convert_to_tensor(aug_images);
        benchmark::DoNotOptimize(input_tensor);
    }
}
BENCHMARK(BM_Preprocess)
    ->Arg(1)->Arg(4)->Arg(8)->Arg(16)
    ->Unit(benchmark::kMillisecond);

// Benchmark: inference on a batch of images
static void BM_Inference(benchmark::State& state) {
    InitializeOrt();
    cv::Mat img = cv::imread("/beegfs/almalinux/images/n01693334_10456.JPEG", cv::IMREAD_COLOR);
    int batchSize = state.range(0);
    std::vector<cv::Mat> batch(batchSize, img);
    // Preprocess the batch of images
    auto aug_images = preprocess_image_with_aug(img, 0);
    auto tensor = convert_to_tensor(aug_images);
    for (auto _ : state) {
        auto feats = run_batch_inference(*ort_session, tensor);
        benchmark::DoNotOptimize(feats);
    }
}
BENCHMARK(BM_Inference)
    ->Arg(1)->Arg(4)->Arg(8)->Arg(16)
    ->Unit(benchmark::kMillisecond);

BENCHMARK_MAIN();