#pragma once
#include <curl/curl.h>
#include <fstream>
#include <string>

inline size_t write_callback(void* ptr, size_t size, size_t nmemb, FILE* stream) {
    return fwrite(ptr, size, nmemb, stream);
}

inline bool download_image(const std::string& url, const std::string& save_path) {
    CURL* curl = curl_easy_init();
    if (!curl) return false;

    FILE* fp = fopen(save_path.c_str(), "wb");
    if (!fp) return false;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    fclose(fp);

    return res == CURLE_OK;
}

inline void batch_download(const std::vector<std::string>& urls, 
                          const std::string& output_dir = "images") {
    system(("mkdir -p " + output_dir).c_str());
    
    #pragma omp parallel for
    for (size_t i = 0; i < urls.size(); ++i) {
        std::string path = output_dir + "/img_" + std::to_string(i) + ".jpg";
        if (!download_image(urls[i], path)) {
            std::cerr << "Failed to download: " << urls[i] << "\n";
        }
    }
}