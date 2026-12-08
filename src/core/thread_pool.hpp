// thread_pool.hpp - Persistent worker threads with a dynamic parallel-for.
// Only the C++ standard library is used so it builds the same on macOS and
// Windows (no OpenMP dependency).
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace tr {

class ThreadPool {
public:
    // `threads` is the total degree of parallelism, including the calling thread.
    explicit ThreadPool(int threads);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    int size() const { return static_cast<int>(workers_.size()) + 1; }

    // Runs fn(item, workerIndex) for item in [0, count). Items are handed out
    // dynamically through an atomic counter, so uneven work balances itself.
    // workerIndex is in [0, size()) and is unique per participating thread.
    void parallelFor(int count, const std::function<void(int, int)>& fn);

    static int hardwareThreads();

private:
    void workerLoop(int workerIndex);

    std::vector<std::thread> workers_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::condition_variable done_;
    const std::function<void(int, int)>* job_ = nullptr;
    std::atomic<int> next_{0};
    int count_ = 0;
    int pending_ = 0;
    uint64_t generation_ = 0;
    bool stop_ = false;
};

}  // namespace tr
