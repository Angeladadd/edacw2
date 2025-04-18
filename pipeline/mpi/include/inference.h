#pragma once
#include <onnxruntime_cxx_api.h>
#include <vector>

inline Ort::Session create_ort_session(const std::string& model_path) {
    static Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "InferenceEngine");
    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(1);
    return Ort::Session(env, model_path.c_str(), options);
}


inline std::vector<std::vector<float>> run_batch_inference(
    Ort::Session& session,
    const std::vector<float>& batch_input,  // Flattened batch input [N*C*H*W]
    const char* input_name = "input",       // Input node name
    const char* output_name = "output",     // Output node name
    int64_t batch_size = -1                // Set to -1 to automatically infer batch size
) {
    // Parameter validation
    constexpr int64_t CHANNELS = 3;
    constexpr int64_t HEIGHT = 224;
    constexpr int64_t WIDTH = 224;
    const int64_t single_image_size = CHANNELS * HEIGHT * WIDTH;

    // Automatically infer batch size
    if (batch_size == -1) {
        batch_size = static_cast<int64_t>(batch_input.size()) / single_image_size;
        CV_Assert(batch_input.size() % single_image_size == 0); // OpenCV assertion
    }

    // Create input Tensor
    Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(
        OrtArenaAllocator, OrtMemTypeDefault);
    
    std::vector<int64_t> input_shape = {batch_size, CHANNELS, HEIGHT, WIDTH};
    Ort::Value input_tensor = Ort::Value::CreateTensor<float>(
        memory_info,
        const_cast<float*>(batch_input.data()),
        batch_input.size(),
        input_shape.data(),
        input_shape.size()
    );

    // Perform inference
    auto outputs = session.Run(
        Ort::RunOptions{nullptr},
        &input_name,
        &input_tensor,
        1,
        &output_name,
        1
    );

    // Process output Tensor
    const float* output_data = outputs[0].GetTensorData<float>();
    auto output_shape = outputs[0].GetTensorTypeAndShapeInfo().GetShape();
    
    // Validate output shape
    const int64_t output_dim = output_shape.size();
    CV_Assert(output_dim >= 1);
    CV_Assert(output_shape[0] == batch_size); // The first dimension must match the batch size

    // Calculate the number of output elements per sample
    const int64_t elements_per_sample = 
        std::accumulate(output_shape.begin() + 1, output_shape.end(), 
                       1, std::multiplies<int64_t>());

    // Organize results into a 2D vector
    std::vector<std::vector<float>> batch_results(batch_size);
    const int64_t total_elements = outputs[0].GetTensorTypeAndShapeInfo().GetElementCount();
    CV_Assert(total_elements == batch_size * elements_per_sample);

    #pragma omp parallel for schedule(static)  // Parallelize result filling
    for (int64_t b = 0; b < batch_size; ++b) {
        const int64_t offset = b * elements_per_sample;
        batch_results[b].assign(
            output_data + offset,
            output_data + offset + elements_per_sample
        );
    }

    return batch_results;
}

inline std::vector<float> run_inference(
    Ort::Session& session,
    const std::vector<float>& input_tensor,
    const char* input_name = "input",
    const char* output_name = "output") 
{
    Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(
        OrtArenaAllocator, OrtMemTypeDefault);

    std::vector<int64_t> input_shape = {1, 3, 224, 224};
    Ort::Value input_tensor_ort = Ort::Value::CreateTensor<float>(
        memory_info, const_cast<float*>(input_tensor.data()), input_tensor.size(),
        input_shape.data(), input_shape.size());

    auto outputs = session.Run(Ort::RunOptions{nullptr},
        &input_name, &input_tensor_ort, 1,
        &output_name, 1);

    float* output_data = outputs[0].GetTensorMutableData<float>();
    size_t output_size = outputs[0].GetTensorTypeAndShapeInfo().GetElementCount();
    
    return std::vector<float>(output_data, output_data + output_size);
}