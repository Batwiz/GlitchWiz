#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace glitchwiz
{

/** Lock-free single-producer single-consumer ring buffer for UI <-> Audio communication. */
template <typename T, std::size_t Capacity>
class LockFreeQueue
{
    static_assert(Capacity >= 2 && ((Capacity & (Capacity - 1)) == 0),
                  "Capacity must be a power of 2 >= 2");

public:
    bool push(const T& item) noexcept
    {
        const std::size_t w = writeIndex_.load(std::memory_order_relaxed);
        const std::size_t next = (w + 1) & (Capacity - 1);
        if (next == readIndex_.load(std::memory_order_acquire))
            return false;
        buffer_[w] = item;
        writeIndex_.store(next, std::memory_order_release);
        return true;
    }

    bool pop(T& out) noexcept
    {
        const std::size_t r = readIndex_.load(std::memory_order_relaxed);
        if (r == writeIndex_.load(std::memory_order_acquire))
            return false;
        out = buffer_[r];
        readIndex_.store((r + 1) & (Capacity - 1), std::memory_order_release);
        return true;
    }

    void clear() noexcept
    {
        readIndex_.store(writeIndex_.load(std::memory_order_relaxed), std::memory_order_release);
    }

private:
    std::array<T, Capacity> buffer_ {};
    std::atomic<std::size_t> readIndex_ { 0 };
    std::atomic<std::size_t> writeIndex_ { 0 };
};

} // namespace glitchwiz
