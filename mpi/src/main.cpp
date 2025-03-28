// main.cpp
#include "distributed_tools.h"
#include "image_downloader.h"
#include "image_processor.h"
#include "inference_engine.h"
#include <fstream>

int main(int argc, char** argv) {
    // 初始化MPI环境
    auto cluster = ClusterEnv::init();
    
    // 加载URL列表
    std::vector<std::string> urls;
    std::ifstream fin(cluster.shared_path + "/urls.txt");
    std::string line;
    while (std::getline(fin, line)) urls.push_back(line);
    
    // 分配任务
    auto my_tasks = allocate_tasks(urls.size(), cluster.rank, cluster.size);
    
    // 创建模型会话（每个进程独立）
    auto session = create_ort_session(cluster.shared_path + "/resnet50.onnx");
    
    #pragma omp parallel for
    for (int task_id : my_tasks) {
        // 下载图片
        std::string img_path = cluster.shared_path + "/images/img_" + 
                             std::to_string(task_id) + ".jpg";
        download_image(urls[task_id], img_path);
        
        // 处理图片
        cv::Mat image = cv::imread(img_path);
        auto processed = preprocess_image(image);
        auto input_tensor = convert_to_tensor(processed);
        
        // 推理
        auto features = run_inference(session, input_tensor);
        
        // 保存结果
        std::string output_path = cluster.shared_path + "/features/feat_" +
                                std::to_string(task_id) + ".bin";
        std::ofstream fout(output_path, std::ios::binary);
        fout.write(reinterpret_cast<char*>(features.data()), 
                 features.size() * sizeof(float));
    }
    
    MPI_Finalize();
    return 0;
}