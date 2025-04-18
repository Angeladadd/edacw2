#pragma once
#ifndef PRODUCER_CONSUMER_HPP
#define PRODUCER_CONSUMER_HPP

#include <queue>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <functional>
#include <atomic>
#include <vector>
#include <stdexcept>

namespace pc {

// 线程安全队列（支持最大容量限制）
template <typename T>
class ConcurrentQueue {
public:
    explicit ConcurrentQueue(size_t max_size = 0) : max_size_(max_size) {}

    bool push(const T& item) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (max_size_ > 0 && queue_.size() >= max_size_) {
            return false;
        }
        queue_.push(item);
        lock.unlock();
        cond_.notify_one();
        return true;
    }

    bool try_pop(T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            return false;
        }
        item = queue_.front();
        queue_.pop();
        return true;
    }

    void wait_and_pop(T& item) {
        std::unique_lock<std::mutex> lock(mutex_);
        cond_.wait(lock, [this] { return !queue_.empty() || stopped_; });
        if (stopped_) {
            throw std::runtime_error("Queue operation stopped");
        }
        item = queue_.front();
        queue_.pop();
    }

    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopped_ = true;
        }
        cond_.notify_all();
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }

private:
    std::queue<T> queue_;
    mutable std::mutex mutex_;
    std::condition_variable cond_;
    size_t max_size_;
    std::atomic<bool> stopped_{false};
};

// 生产者-消费者管理器
template <typename TaskType>
class Pipeline {
public:
    using ProducerFunc = std::function<void(ConcurrentQueue<TaskType>&)>;
    using ConsumerFunc = std::function<void(TaskType&&)>;

    Pipeline(
        ProducerFunc producer,
        ConsumerFunc consumer,
        size_t queue_size = 0,
        size_t num_consumers = std::thread::hardware_concurrency()
    ) : queue_(queue_size),
        producer_(std::move(producer)),
        consumer_(std::move(consumer)),
        num_consumers_(num_consumers) {}

    void start() {
        if (running_) {
            throw std::runtime_error("Pipeline already running");
        }
        running_ = true;
        
        // 启动生产者线程
        producer_thread_ = std::thread([this] {
            try {
                producer_(queue_);
            } catch (...) {
                queue_.stop();
                throw;
            }
            queue_.stop();  // 生产完成时停止队列
        });

        // 启动消费者线程池
        for (size_t i = 0; i < num_consumers_; ++i) {
            consumers_.emplace_back([this] {
                while (true) {
                    try {
                        TaskType task;
                        queue_.wait_and_pop(task);
                        consumer_(std::move(task));
                    } catch (const std::runtime_error& e) {
                        if (queue_.empty()) break;  // 队列已停止且为空
                    }
                }
            });
        }
    }

    void wait() {
        if (producer_thread_.joinable()) {
            producer_thread_.join();
        }
        for (auto& t : consumers_) {
            if (t.joinable()) {
                t.join();
            }
        }
        running_ = false;
    }

    ~Pipeline() {
        if (running_) {
            queue_.stop();
            wait();
        }
    }

private:
    ConcurrentQueue<TaskType> queue_;
    ProducerFunc producer_;
    ConsumerFunc consumer_;
    std::thread producer_thread_;
    std::vector<std::thread> consumers_;
    size_t num_consumers_;
    std::atomic<bool> running_{false};
};

} // namespace pc

#endif // PRODUCER_CONSUMER_HPP