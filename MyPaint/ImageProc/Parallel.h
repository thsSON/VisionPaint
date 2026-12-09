#pragma once

// 행 묶음(band) 병렬 실행.
//
// 이미지를 위에서 아래로 겹치지 않는 행 묶음으로 나눠 스레드마다 하나씩 맡긴다.
// - 입력은 읽기 전용, 출력 행은 겹치지 않으므로 잠금이 필요 없다.
// - 3×3 필터는 위아래 한 줄을 더 읽지만 입력(src)만 읽으므로 묶음 경계에서도 결과가 단일 스레드와 같다.
// - 픽셀 수가 적으면 스레드를 만드는 비용이 더 커서 단일 스레드로 처리한다.

#include <functional>

namespace ImageProc
{
    // 이 픽셀 수보다 작으면 단일 스레드 (256 × 256)
    constexpr long long kMinPixelsForParallel = 256LL * 256LL;

    // 하드웨어 스레드 수 (1 이상, 최대 64)
    int HardwareThreadCount();

    // 요청한 스레드 수를 작업 크기에 맞춘다: 작은 작업은 1, 행 수보다 많이 나누지 않는다.
    int EffectiveThreadCount(int requested, long long pixels, int rows);

    // [begin, end) 행을 threads개 묶음으로 나눠 fn(묶음 번호, 묶음 시작, 묶음 끝)을 실행한다.
    // 묶음 번호는 0부터 (위쪽부터). 실제 묶음 수는 min(threads, 행 수).
    // 첫 묶음은 부른 스레드에서 실행한다. 작업 중 예외가 나면 모든 스레드를 기다린 뒤 첫 예외를 다시 던진다.
    void ParallelRows(int begin, int end, int threads, const std::function<void(int, int, int)>& fn);
}
