#include "core/thread_pool.hpp"

#include <algorithm>

namespace tr {

ThreadPool::ThreadPool(int threads) {
    int extra = std::max(1, threads) - 1;
    workers_.reserve(extra);
    for (int i = 0; i < extra; ++i) workers_.emplace_back([this, i] { workerLoop(i + 1); });
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    for (auto& t : workers_) t.join();
}

int ThreadPool::hardwareThreads() {
    unsigned n = std::thread::hardware_concurrency();
    return n == 0 ? 4 : static_cast<int>(n);
}

void ThreadPool::parallelFor(int count, const std::function<void(int, int)>& fn) {
    if (count <= 0) return;
    if (workers_.empty() || count == 1) {
        for (int i = 0; i < count; ++i) fn(i, 0);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        job_ = &fn;
        count_ = count;
        next_.store(0, std::memory_order_relaxed);
        pending_ = static_cast<int>(workers_.size());
        ++generation_;
    }
    wake_.notify_all();

    // The calling thread works too (worker index 0).
    for (;;) {
        int i = next_.fetch_add(1, std::memory_order_relaxed);
        if (i >= count) break;
        fn(i, 0);
    }

    std::unique_lock<std::mutex> lock(mutex_);
    done_.wait(lock, [this] { return pending_ == 0; });
    job_ = nullptr;
}

void ThreadPool::workerLoop(int workerIndex) {
    uint64_t seen = 0;
    for (;;) {
        const std::function<void(int, int)>* job = nullptr;
        int count = 0;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [&] { return stop_ || generation_ != seen; });
            if (stop_) return;
            seen = generation_;
            job = job_;
            count = count_;
        }
        for (;;) {
            int i = next_.fetch_add(1, std::memory_order_relaxed);
            if (i >= count) break;
            (*job)(i, workerIndex);
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (--pending_ == 0) done_.notify_one();
        }
    }
}

}  // namespace tr
