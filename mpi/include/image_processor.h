// image_processor.h
#pragma once
#include <opencv2/opencv.hpp>
#include <vector>

inline cv::Mat preprocess_image(cv::Mat& image) {
    cv::Mat resized, rgb, normalized;
    
    // Resize to 224x224
    cv::resize(image, resized, cv::Size(224, 224));
    
    // BGR to RGB
    cv::cvtColor(resized, rgb, cv::COLOR_BGR2RGB);
    
    // Normalization
    rgb.convertTo(normalized, CV_32FC3, 1.0/255.0);
    cv::subtract(normalized, cv::Scalar(0.485, 0.456, 0.406), normalized);
    cv::divide(normalized, cv::Scalar(0.229, 0.224, 0.225), normalized);
    
    return normalized;
}

inline std::vector<float> convert_to_tensor(const cv::Mat& image) {
    std::vector<float> tensor(1 * 3 * 224 * 224);
    for (int c = 0; c < 3; ++c) {
        for (int h = 0; h < 224; ++h) {
            for (int w = 0; w < 224; ++w) {
                tensor[c * 224 * 224 + h * 224 + w] = 
                    image.at<cv::Vec3f>(h, w)[c];
            }
        }
    }
    return tensor;
}