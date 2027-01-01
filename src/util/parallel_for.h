// run(i) for every i < n on up to `threads` threads (this one too); returns when all are done. run must not throw and the
// calls must not depend on each other
#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

namespace hotd::util {

template <class F>
void parallelFor(size_t n, unsigned threads, const F& run)
{
    std::atomic<size_t> next{0};
    auto work = [&] {
        for (size_t i = next++; i < n; i = next++) run(i);
    };
    const size_t want = std::min<size_t>(std::max(1u, threads), n);
    std::vector<std::thread> pool;
    for (size_t t = 1; t < want; ++t) pool.emplace_back(work);
    work();
    for (std::thread& t : pool) t.join();
}

// the PC's threads for a load: half of them while a game or a menu is on the screen (a worker's), at most 8
inline unsigned loadThreads(bool background)
{
    const unsigned hw = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
    return background ? std::max(1u, hw / 2) : hw;
}

} // namespace hotd::util
