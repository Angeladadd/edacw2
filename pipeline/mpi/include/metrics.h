#ifndef METRIC_COLLECTOR_HPP
#define METRIC_COLLECTOR_HPP

#include <string>
#include <fstream>
#include <unordered_map>
#include <map>
#include <mutex>
#include <filesystem>
#include <sstream>
#include <iomanip>

namespace metrics {

enum class MetricType { GAUGE, COUNTER };

struct Metric {
    MetricType type;
    double value;
    std::map<std::string,std::string> labels;
};

class Collector {
public:
    // ctor will mkdir -p `directory` and set the output filepath
    Collector(const std::string& directory, const std::string& filename)
        : filepath_{ directory + "/" + filename } 
    {
        std::filesystem::create_directories(directory);
    }

    // Sets (or replaces) a gauge
    void setGauge(const std::string& name,
                  double value,
                  const std::map<std::string,std::string>& labels = {})
    {
        std::lock_guard<std::mutex> lock(mtx_);
        metrics_[name] = Metric{ MetricType::GAUGE, value, labels };
    }

    // Increments a counter (creates it at 0 if missing)
    void incCounter(const std::string& name,
                    double inc = 1.0,
                    const std::map<std::string,std::string>& labels = {})
    {
        std::lock_guard<std::mutex> lock(mtx_);
        auto &m = metrics_[name];
        m.type = MetricType::COUNTER;
        if (m.labels.empty()) 
            m.labels = labels;
        m.value += inc;
    }

    // Atomically dump all metrics to the textfile
    void writeMetrics()
    {
        std::lock_guard<std::mutex> lock(mtx_);
        std::ofstream ofs(filepath_, std::ios::trunc);
        for (auto& [name, m] : metrics_) {
            ofs << "# TYPE " << name << " "
                << (m.type == MetricType::GAUGE ? "gauge" : "counter")
                << "\n";
            ofs << name
                << formatLabels(m.labels)
                << " "
                << std::fixed << std::setprecision(6)
                << m.value
                << "\n";
        }
    }

private:
    std::string filepath_;
    std::mutex mtx_;
    std::unordered_map<std::string,Metric> metrics_;

    // helper: {k="v",…}
    static std::string formatLabels(const std::map<std::string,std::string>& labels) {
        if (labels.empty()) return "";
        std::ostringstream oss;
        oss << "{";
        bool first = true;
        for (auto& [k,v] : labels) {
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