#pragma once
#include <opencv2/opencv.hpp>
#include <vector>
#include <random>

const int IMAGE_WIDTH = 384;

// Image rotation function (automatically adjusts canvas)
cv::Mat rotate_image(const cv::Mat& src, double angle, 
                    const cv::Scalar& bg_color = cv::Scalar(0,0,0)) {
    cv::Point2f center(src.cols/2.0f, src.rows/2.0f);
    cv::Mat rot_mat = cv::getRotationMatrix2D(center, angle, 1.0);
    
    // Calculate the boundary after rotation
    cv::Rect2f bbox = cv::RotatedRect(cv::Point2f(), src.size(), angle)
                     .boundingRect2f();
    
    // Adjust the rotation matrix
    rot_mat.at<double>(0,2) += bbox.width/2.0 - src.cols/2.0;
    rot_mat.at<double>(1,2) += bbox.height/2.0 - src.rows/2.0;

    cv::Mat dst;
    cv::warpAffine(src, dst, rot_mat, bbox.size(), 
                  cv::INTER_LINEAR, cv::BORDER_CONSTANT, bg_color);
    return dst;
}

inline cv::Mat preprocess_image(cv::Mat& image) {
    cv::Mat resized, rgb, normalized;
    
    // Resize to IMAGE_WIDTHxIMAGE_WIDTH
    cv::resize(image, resized, cv::Size(IMAGE_WIDTH, IMAGE_WIDTH));
    
    // BGR to RGB
    cv::cvtColor(resized, rgb, cv::COLOR_BGR2RGB);
    
    // Normalization
    rgb.convertTo(normalized, CV_32FC3, 1.0/255.0);
    cv::subtract(normalized, cv::Scalar(0.485, 0.456, 0.406), normalized);
    cv::divide(normalized, cv::Scalar(0.229, 0.224, 0.225), normalized);
    
    return normalized;
}

// Enhanced preprocessing function (returns multiple augmented results)
inline std::vector<cv::Mat> preprocess_image_with_aug(cv::Mat& image, int num_aug = 5) {
    std::vector<cv::Mat> results;

    if (num_aug <= 0) {
        results.push_back(preprocess_image(image).clone());
        return results;
    }
    
    // Random number generator
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> scale_dist(0.7, 1.3);  // Scaling range
    std::uniform_real_distribution<> angle_dist(-15, 15);   // Rotation angle range
    std::bernoulli_distribution flip_dist{0.5};             // 50% probability of flipping

    for (int i = 0; i < num_aug; ++i) {
        cv::Mat processed = image.clone();

        // Random scaling (maintaining aspect ratio)
        double scale = scale_dist(gen);
        cv::resize(processed, processed, cv::Size(), scale, scale);

        // Random rotation (with automatic canvas adjustment)
        double angle = angle_dist(gen);
        processed = rotate_image(processed, angle);

        // Random flipping
        if (flip_dist(gen)) {
            cv::flip(processed, processed, 1);  // Horizontal flip
        }

        results.push_back(preprocess_image(processed).clone());
    }

    return results;
}

inline std::vector<float> convert_to_tensor(const std::vector<cv::Mat>& images) {
    const int batch_size = images.size();
    std::vector<float> tensor(batch_size * 3 * IMAGE_WIDTH * IMAGE_WIDTH);

    for (int b = 0; b < batch_size; ++b) {
        CV_Assert(images[b].rows == IMAGE_WIDTH && images[b].cols == IMAGE_WIDTH);
        CV_Assert(images[b].type() == CV_32FC3);

        const cv::Mat& image = images[b];
        for (int c = 0; c < 3; ++c) {
            for (int h = 0; h < IMAGE_WIDTH; ++h) {
                const cv::Vec3f* row_ptr = image.ptr<cv::Vec3f>(h);
                for (int w = 0; w < IMAGE_WIDTH; ++w) {
                    const int index = b * (3 * IMAGE_WIDTH * IMAGE_WIDTH) 
                                    + c * (IMAGE_WIDTH * IMAGE_WIDTH) 
                                    + h * IMAGE_WIDTH 
                                    + w;
                    tensor[index] = row_ptr[w][c];
                }
            }
        }
    }
    return tensor;
}