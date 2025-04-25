#pragma once
#include <onnxruntime_cxx_api.h>
#include <vector>

constexpr int64_t CHANNELS = 3;
constexpr int64_t HEIGHT = 384;
constexpr int64_t WIDTH = 384;

// Create an ONNX Runtime session
inline Ort::Session create_ort_session(const std::string& model_path) {
    static Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "InferenceEngine");
    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(1);
    return Ort::Session(env, model_path.c_str(), options);
}



/**
 * @brief Runs batch inference on a given ONNX model session.
 *
 * This function takes a batch of input data, processes it through the ONNX runtime session,
 * and returns the inference results as a 2D vector of floats.
 *
 * @param session The ONNX runtime session used for inference.
 * @param batch_input A flattened vector containing the batch input data in the format [N*C*H*W],
 *                    where N is the batch size, C is the number of channels, H is the height, 
 *                    and W is the width of each input sample.
 * @param input_name The name of the input node in the ONNX model. Defaults to "input".
 * @param output_name The name of the output node in the ONNX model. Defaults to "output".
 * @param batch_size The number of samples in the batch. If set to -1, the batch size is 
 *                   automatically inferred from the size of the input data.
 * 
 * @return A 2D vector of floats, where each inner vector contains the inference results 
 *         for a single sample in the batch.
 *
 * @throws std::runtime_error If the input data size is not divisible by the size of a single image.
 * @throws std::runtime_error If the output tensor shape is invalid or does not match the batch size.
 * @throws std::runtime_error If the total number of output elements does not match the expected size.
 *
 * @note The function assumes that the constants CHANNELS, HEIGHT, and WIDTH are defined and 
 *       represent the dimensions of a single input sample.
 * @note OpenCV assertions (CV_Assert) are used for validation and will terminate the program 
 *       if conditions are not met.
 */
inline std::vector<std::vector<float>> run_batch_inference(
    Ort::Session& session,
    const std::vector<float>& batch_input,  // Flattened batch input [N*C*H*W]
    const char* input_name = "input",       // Input node name
    const char* output_name = "output",     // Output node name
    int64_t batch_size = -1                // Set to -1 to automatically infer batch size
) {
    // Parameter validation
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

    for (int64_t b = 0; b < batch_size; ++b) {
        const int64_t offset = b * elements_per_sample;
        batch_results[b].assign(
            output_data + offset,
            output_data + offset + elements_per_sample
        );
    }

    return batch_results;
}

// Run inference on a single image
inline std::vector<float> run_inference(
    Ort::Session& session,
    const std::vector<float>& input_tensor,
    const char* input_name = "input",
    const char* output_name = "output") 
{
    Ort::MemoryInfo memory_info = Ort::MemoryInfo::CreateCpu(
        OrtArenaAllocator, OrtMemTypeDefault);

    std::vector<int64_t> input_shape = {1, 3, HEIGHT, WIDTH};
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