#include <iostream>
#include <fstream>
#include <vector>
#include <iomanip>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <feature_file_path>\n";
        return 1;
    }

    std::string file_path = argv[1];
    std::ifstream fin(file_path, std::ios::binary);
    if (!fin) {
        std::cerr << "Failed to open file: " << file_path << "\n";
        return 1;
    }

    // Read the binary file
    std::vector<float> features;
    fin.seekg(0, std::ios::end);
    size_t size = fin.tellg();
    fin.seekg(0, std::ios::beg);
    
    features.resize(size / sizeof(float));
    fin.read(reinterpret_cast<char*>(features.data()), size);

    // Display feature vector information
    std::cout << "Feature vector from: " << file_path << "\n";
    std::cout << "Vector size: " << features.size() << " elements\n";
    std::cout << "First 10 elements:\n";
    
    for (size_t i = 0; i < std::min(size_t(10), features.size()); ++i) {
        std::cout << std::fixed << std::setprecision(6) << features[i] << " ";
    }
    std::cout << "\n";

    // Calculate and display statistics
    float sum = 0.0f, min_val = features[0], max_val = features[0];
    for (float val : features) {
        sum += val;
        min_val = std::min(min_val, val);
        max_val = std::max(max_val, val);
    }
    float mean = sum / features.size();

    std::cout << "\nStatistics:\n";
    std::cout << "Mean: " << mean << "\n";
    std::cout << "Min: " << min_val << "\n";
    std::cout << "Max: " << max_val << "\n";

    return 0;
} 