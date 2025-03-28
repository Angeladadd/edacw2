// inference_engine.h
#pragma once
#include <onnxruntime_cxx_api.h>
#include <vector>

inline Ort::Session create_ort_session(const std::string& model_path) {
    static Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "InferenceEngine");
    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(1);
    return Ort::Session(env, model_path.c_str(), options);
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