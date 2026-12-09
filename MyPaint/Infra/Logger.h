#pragma once

// 작업 로그. 한 줄에 한 작업:
//   2026-12-09 14:03:21.512 | INFO  | Pipeline | grayscale,gaussian,threshold:otsu(T=117) | 1920x1080 ROI(100,80,640,480) | 1 thread | 6.8 ms | OK
//
// - 위치: 실행 파일 옆 logs\MyPaint_YYYYMMDD.log. 쓸 수 없으면 %LOCALAPPDATA%\MyPaint\logs.
// - 날짜별 파일, UTF-8. 시작할 때 30일 지난 파일을 지운다.
// - 로그 쓰기가 실패해도 프로그램 동작에는 영향이 없다 (예외를 내보내지 않고 조용히 넘어간다).
// - 그리기 획 하나하나는 기록하지 않는다. 대상: 비전 연산, 파이프라인, 파일 열기/저장, 오류.
namespace Logger
{
    enum class Level
    {
        Info,
        Warn,
        Error,
    };

    // 프로그램 시작 때 한 번. 폴더를 정하고 오래된 파일을 정리한다.
    void Initialize();
    // fields는 " | "로 이어 붙인다.
    void Write(Level level, const CString& operation, std::initializer_list<CString> fields);
    // 지금 쓰는 로그 폴더 (Initialize 전이거나 쓸 곳이 없으면 빈 문자열)
    CString Folder();
}
