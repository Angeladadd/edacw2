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

// Function to extract image URLs from a TSV file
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
        // clean up URL
        path.erase(path.find_last_not_of(" \t\n\r") + 1);
        path.erase(0, path.find_first_not_of(" \t\n\r"));
        
        paths.push_back(path);
    }
    return paths;
}



static size_t WriteToVector(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total = size * nmemb;
    auto* buf = static_cast<std::vector<unsigned char>*>(userp);
    unsigned char* data = static_cast<unsigned char*>(contents);
    buf->insert(buf->end(), data, data + total);
    return total;
}

bool download_to_memory(const std::string& url, std::vector<unsigned char>& out) {
    CURL* curl = curl_easy_init();
    if (!curl) return false;

    long http_code = 0;
    out.clear();

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteToVector);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(curl, CURLOPT_HEADER, 0L);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    if (res != CURLE_OK) {
        cerr << "curl_easy_perform() failed: " << curl_easy_strerror(res) << "\n";
    }

    if (http_code == 429) {
        cerr << "HTTP 429 Error: Too Many Requests" << endl;
        curl_easy_cleanup(curl);
        return false;
    }

    if (!out.empty()) {
        string content(out.begin(), out.end());
        if (content.find("<h1>429 Too Many Requests</h1>") != string::npos) {
            cerr << "Found 429 error in response body" << endl;
            curl_easy_cleanup(curl);
            return false;
        }
    }

    curl_easy_cleanup(curl);
    return http_code >= 200 && http_code < 300;
}

bool download_to_memory_with_retry(const std::string& url, std::vector<unsigned char>& out) {
    int max_retries = 3;
    int retry_delay = 10; // 初始延迟10秒

    for (int i = 0; i < max_retries; ++i) {
        if (download_to_memory(url, out)) return true;
        sleep(retry_delay);
        retry_delay *= 2; // 指数退避
    }
    cerr << "Failed to download after retried" <<endl;
    return false;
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
///   <image_url>\t<comma-separated feature values>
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
