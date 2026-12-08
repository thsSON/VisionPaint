#pragma once

#include <string>
#include <vector>

namespace ImageProc
{
    // 정답을 아는 작은 이미지로 엔진을 검증한다. 실패한 항목의 설명을 돌려준다(모두 통과하면 빈 목록).
    // 앱은 Debug 빌드에서 시작할 때 실행한다.
    std::vector<std::string> RunSelfTest();
}
