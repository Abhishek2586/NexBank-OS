/*
 * memory_pool.h — Custom Memory Pool Allocator
 * OS Concept: Memory Management
 *
 * Instead of calling new/delete (heap fragmentation),
 * we allocate a fixed pool upfront and hand out chunks.
 * This simulates OS-level memory paging / slab allocation.
 */

#pragma once
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <pthread.h>
#include <iostream>
#include <vector>

struct PoolBlock {
    size_t offset;
    size_t size;
    bool   in_use;
};

class MemoryPool {
public:
    explicit MemoryPool(size_t total_bytes)
        : total_(total_bytes), used_(0) {
        pool_ = new char[total_bytes];
        memset(pool_, 0, total_bytes);
        pthread_mutex_init(&pool_mutex_, nullptr);
        std::cout << "[MemPool] Allocated " << total_bytes
                  << " bytes (" << total_bytes / 1024 << " KB)\n";
    }

    ~MemoryPool() {
        delete[] pool_;
        pthread_mutex_destroy(&pool_mutex_);
    }

    // Allocate T from pool
    template<typename T>
    T* allocate() {
        size_t sz = sizeof(T);
        pthread_mutex_lock(&pool_mutex_);

        if (used_ + sz > total_) {
            pthread_mutex_unlock(&pool_mutex_);
            throw std::runtime_error("[MemPool] Out of memory!");
        }

        T* ptr = reinterpret_cast<T*>(pool_ + used_);
        new(ptr) T();  // placement new

        PoolBlock blk{used_, sz, true};
        blocks_.push_back(blk);

        used_ += sz;
        std::cout << "[MemPool] Allocated " << sz
                  << " bytes at offset " << (used_ - sz)
                  << " | Used: " << used_ << "/" << total_ << "\n";

        pthread_mutex_unlock(&pool_mutex_);
        return ptr;
    }

    size_t used()  const { return used_; }
    size_t total() const { return total_; }

    double usagePercent() const {
        return (double)used_ / total_ * 100.0;
    }

    int blockCount() const { return (int)blocks_.size(); }

private:
    char*   pool_;
    size_t  total_;
    size_t  used_;
    std::vector<PoolBlock> blocks_;
    pthread_mutex_t pool_mutex_;
};
