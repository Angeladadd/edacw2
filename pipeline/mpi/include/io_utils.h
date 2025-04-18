#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <curl/curl.h>
#include <opencv2/opencv.hpp>

using namespace std;

// Function to extract image URLs from a TSV file
vector<string> get_image_urls_from_tsv(const string &filename) {
    vector<string> urls;
    ifstream fin(filename);
    string line;
    // Extract each line from the TSV file
    while (getline(fin, line)) {
        size_t tab_pos = line.find('\t');
        string url;
        if (tab_pos != string::npos) {
            url = line.substr(0, tab_pos);
        } else {
            url = line;
        }
        // clean up URL
        url.erase(url.find_last_not_of(" \t\n\r") + 1);
        url.erase(0, url.find_first_not_of(" \t\n\r"));
        
        urls.push_back(url);
    }
    return urls;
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

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteToVector);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

    CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        cerr << "curl_easy_perform() failed: " << curl_easy_strerror(res) << "\n";
    }

    curl_easy_cleanup(curl);
    return res == CURLE_OK;
}


// Download image from URL and covert to OpenCV Mat
bool download_image(const std::string& url, cv::Mat& image) {
    std::vector<uchar> buffer;
    if (!download_to_memory(url, buffer)) {
        return false;
    }
    image = cv::imdecode(buffer, cv::IMREAD_COLOR);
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
inline void load_feature_file(
    const std::filesystem::path& shardPath,
    std::vector<std::string>& urls,
    std::vector<std::vector<float>>& feats)
{
    std::ifstream in(shardPath);
    std::string line;
    while (std::getline(in, line)) {
        auto tab = line.find('\t');
        if (tab == std::string::npos) continue;
        urls.push_back(line.substr(0, tab));
        std::string feat_str = line.substr(tab + 1);
        std::vector<float> vec;
        std::istringstream viss(feat_str);
        std::string token;
        while (std::getline(viss, token, ',')) {
            vec.push_back(std::stof(token));
        }
        feats.push_back(std::move(vec));
    }
}
