#pragma once

#include "ImageProc/Parallel.h"

// 비전 처리 설정 ([비전 > 멀티스레드 사용]). 프로그램 실행 동안만 유지한다.
namespace VisionSettings
{
    inline bool& MultithreadingFlag()
    {
        static bool enabled = true;
        return enabled;
    }

    inline bool Multithreading() { return MultithreadingFlag(); }
    inline void SetMultithreading(bool enabled) { MultithreadingFlag() = enabled; }

    // 처리에 넘길 스레드 수 (끄면 1). 실제로는 작업 크기에 따라 더 줄어든다 (EffectiveThreadCount).
    inline int Threads() { return Multithreading() ? ImageProc::HardwareThreadCount() : 1; }

    // 로그용: 이 크기의 작업에 실제로 쓰는 스레드 수. 예: L"8 threads"
    inline CString ThreadsText(CSize size)
    {
        const int n = ImageProc::EffectiveThreadCount(Threads(), static_cast<long long>(size.cx) * size.cy, size.cy);
        CString text;
        text.Format(n == 1 ? L"%d thread" : L"%d threads", n);
        return text;
    }
}
