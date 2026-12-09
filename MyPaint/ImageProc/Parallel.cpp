#include "ImageProc/Parallel.h"

#include <algorithm>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace ImageProc
{
    int HardwareThreadCount()
    {
        const unsigned n = std::thread::hardware_concurrency();
        return static_cast<int>((std::max)(1u, (std::min)(n, 64u)));
    }

    int EffectiveThreadCount(int requested, long long pixels, int rows)
    {
        if (requested <= 1 || pixels < kMinPixelsForParallel || rows <= 1)
            return 1;
        return (std::min)(requested, rows);
    }

    void ParallelRows(int begin, int end, int threads, const std::function<void(int, int, int)>& fn)
    {
        const int rows = end - begin;
        if (rows <= 0)
            return;
        threads = (std::max)(1, (std::min)(threads, rows));
        if (threads == 1)
        {
            fn(0, begin, end);
            return;
        }

        // 행 수를 고르게 나눈다: 앞쪽 (rows % threads)개 묶음이 한 줄씩 더 갖는다.
        auto bandBegin = [&](int i) {
            const int base = rows / threads;
            const int extra = rows % threads;
            return begin + i * base + (std::min)(i, extra);
        };

        std::exception_ptr firstError;
        std::mutex errorMutex;
        auto run = [&](int i) {
            try
            {
                fn(i, bandBegin(i), bandBegin(i + 1));
            }
            catch (...)
            {
                std::lock_guard<std::mutex> lock(errorMutex);
                if (!firstError)
                    firstError = std::current_exception();
            }
        };

        std::vector<std::thread> workers;
        workers.reserve(static_cast<size_t>(threads - 1));
        try
        {
            for (int i = 1; i < threads; ++i)
                workers.emplace_back(run, i);
        }
        catch (...)
        {
            // 스레드를 만들지 못하면 남은 묶음은 이 스레드에서 처리한다.
            for (int i = static_cast<int>(workers.size()) + 1; i < threads; ++i)
                run(i);
        }
        run(0);
        for (std::thread& t : workers)
            t.join();
        if (firstError)
            std::rethrow_exception(firstError);
    }
}
