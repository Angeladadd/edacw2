#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <curl/curl.h>
#include <opencv2/opencv.hpp>
#include <fmt/core.h>
#include <fmt/ranges.h>
#include <unistd.h>
#include <filesystem>

#include "logging.h"

using namespace std;

namespace fmt {
    template <> 
    struct formatter<std::filesystem::path> : formatter<std::string> {
        template <typename FormatContext>
        auto format(const std::filesystem::path& p, FormatContext& ctx) {
            return formatter<std::string>::format(p.string(), ctx);
        }
    };
}

// Function to extract image paths from a TSV file
vector<string> get_image_path_from_tsv(const string &filename) {
    vector<string> paths;
    ifstream fin(filename);
    string line;
    // Extract each line from the TSV file
    while (getline(fin, line)) {
        size_t tab_pos = line.find('\t');
        string path;
        if (tab_pos != string::npos) {
            path = line.substr(0, tab_pos);
        } else {
            path = line;
        }
        // clean up path
        path.erase(path.find_last_not_of(" \t\n\r") + 1);
        path.erase(0, path.find_first_not_of(" \t\n\r"));
        
        paths.push_back(path);
    }
    return paths;
}

// Download image from URL and covert to OpenCV Mat
bool download_image(const string& url, cv::Mat& image) {
    vector<uchar> buffer;
    if (!download_to_memory_with_retry(url, buffer)) {
        return false;
    }
    cout << "decoding image"<< endl;
    fmt::print("image {}", buffer);
    image = cv::imdecode(buffer, cv::IMREAD_COLOR);
    // fmt::print("decoded image: {}", image);
    return !image.empty();
}

/// Lists and sorts all "features_*.tsv" files in `featuresDir`.
inline std::vector<std::filesystem::path> list_feature_shards(const std::string& featuresDir) {
    namespace fs = std::filesystem;
    std::vector<fs::path> shards;
    for (auto& entry : fs::directory_iterator(featuresDir)) {
        if (entry.path().extension() == ".tsv" &&
            entry.path().stem().string().rfind("features_", 0) == 0) {
            shards.push_back(entry.path());
        }
    }
    std::sort(shards.begin(), shards.end());
    return shards;
}

/// Loads a single shard file (tsv) of format:
///   <image_path>\t<comma-separated feature values>
/// Appends entries to `urls` and `feats`.
inline vector<pair<string, vector<float>>> load_feature_file(
    const std::filesystem::path& shardPath, int D)
{
    namespace fs = std::filesystem;
    if (!fs::exists(shardPath)) {
        LOG_E("Shard file {} does not exist", shardPath);
        return {};
    }
    ifstream in(shardPath);
    string line;
    vector<pair<string, vector<float>>> features;
    while (std::getline(in, line)) {
        auto tab = line.find('\t');
        if (tab == string::npos) continue;
        string url = line.substr(0, tab);
        string feat_str = line.substr(tab + 1);
        vector<float> feat;
        istringstream iss(feat_str);
        string token;
        while (getline(iss, token, ',')) {
            feat.push_back(stof(token));
        }
        if (feat.size() != D) {
            LOG_E("Feature dimension mismatch in {}: expected {}, got {}",
                shardPath.string(), D, feat.size());
            continue;
        }
        features.emplace_back(url, feat);
    }
    return features;
}
