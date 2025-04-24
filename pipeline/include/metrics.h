#ifndef METRIC_COLLECTOR_HPP
#define METRIC_COLLECTOR_HPP

#include <string>
#include <fstream>
#include <map>
#include <mutex>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <atomic>
#include <vector>
#include <thread>
#include <condition_variable>

namespace metrics {

enum class MetricType { GAUGE, COUNTER };

struct Metric {
    MetricType type;
    double value;
    std::map<std::string, std::string> labels;
};

class Collector {
public:
    Collector(const std::string& directory, const std::string& filename)
        : filepath_(directory + "/" + filename),
          running_(true),
          writer_thread_(&Collector::background_writer, this) 
    {
        std::filesystem::create_directories(directory);
    }

    ~Collector() {
        running_ = false;
        cv_.notify_all();
        writer_thread_.join();
    }

    void setGauge(const std::string& name,
                  double value,
                  const std::map<std::string, std::string>& labels = {}) 
    {
        std::lock_guard<std::mutex> lock(active_buffer_mtx_);
        auto& metrics = get_active_buffer();
        const auto key = make_key(name, labels);
        metrics[key] = {MetricType::GAUGE, value, labels};
    }

    void incCounter(const std::string& name,
                    double inc = 1.0,
                    const std::map<std::string, std::string>& labels = {}) 
    {
        if (inc < 0) {
            throw std::invalid_argument("Counter can only be increased");
        }

        std::lock_guard<std::mutex> lock(active_buffer_mtx_);
        auto& metrics = get_active_buffer();
        const auto key = make_key(name, labels);
        
        auto& m = metrics[key];
        m.type = MetricType::COUNTER;
        m.labels = labels;
        m.value += inc;
    }

private:
    using MetricKey = std::pair<std::string, std::string>;
    using MetricBuffer = std::map<MetricKey, Metric>;

    // 双缓冲相关成员
    std::mutex active_buffer_mtx_;
    MetricBuffer buffer_a_;
    MetricBuffer buffer_b_;
    MetricBuffer* active_buffer_ = &buffer_a_;
    std::atomic<MetricBuffer*> pending_buffer_{nullptr};

    // 写入线程控制
    std::atomic<bool> running_;
    std::thread writer_thread_;
    std::mutex write_mtx_;
    std::condition_variable cv_;

    // 其他成员
    std::string filepath_;
    std::map<std::string, MetricType> declared_types_;

    MetricBuffer& get_active_buffer() {
        return *active_buffer_;
    }

    static MetricKey make_key(const std::string& name, 
                            const std::map<std::string, std::string>& labels) {
        std::ostringstream oss;
        for (const auto& [k, v] : labels) {
            oss << k << "=" << v << ",";
        }
        return {name, oss.str()};
    }

    void swap_buffers() {
        std::lock_guard<std::mutex> lock(active_buffer_mtx_);
        pending_buffer_.store(active_buffer_);
        active_buffer_ = (active_buffer_ == &buffer_a_) ? &buffer_b_ : &buffer_a_;
    }

    void background_writer() {
        while (running_) {
            {
                std::unique_lock<std::mutex> lock(write_mtx_);
                cv_.wait_for(lock, std::chrono::seconds(1), [this](){
                    return !running_;
                });
            }

            // 交换缓冲区
            swap_buffers();
            
            // 获取待写入数据
            MetricBuffer* to_write = pending_buffer_.exchange(nullptr);
            if (!to_write) continue;

            // 写入文件
            write_metrics(*to_write);
            to_write->clear();
        }
    }

    void write_metrics(const MetricBuffer& metrics) {
        std::map<std::string, MetricType> local_declared_types;
        std::ostringstream oss;

        // 先收集所有TYPE声明
        for (const auto& [key, metric] : metrics) {
            const auto& name = key.first;
            if (!local_declared_types.count(name)) {
                local_declared_types[name] = metric.type;
            }
        }

        // 写入TYPE声明
        for (const auto& [name, type] : local_declared_types) {
            oss << "# TYPE " << name << " "
                << (type == MetricType::GAUGE ? "gauge" : "counter")
                << "\n";
        }

        // 写入指标值
        for (const auto& [key, metric] : metrics) {
            oss << key.first 
                << format_labels(metric.labels)
                << " "
                << std::fixed << std::setprecision(6)
                << metric.value
                << "\n";
        }

        // 原子写入文件
        std::ofstream ofs(filepath_, std::ios::trunc);
        ofs << oss.str();
    }

    static std::string format_labels(const std::map<std::string, std::string>& labels) {
        if (labels.empty()) return "";
        std::ostringstream oss;
        oss << "{";
        bool first = true;
        for (const auto& [k, v] : labels) {
            if (!first) oss << ",";
            oss << k << "=\"" << v << "\"";
            first = false;
        }
        oss << "}";
        return oss.str();
    }
};

} // namespace metrics

#endif // METRIC_COLLECTOR_HPP