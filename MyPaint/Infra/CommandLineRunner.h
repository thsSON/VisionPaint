#pragma once

// 창 없이 레시피를 적용하는 명령줄 일괄 처리.
//
//   MyPaint.exe --pipeline "grayscale, gaussian, threshold:otsu" in.png out.png [--threads N]
//   MyPaint.exe --help
//
// 종료 코드: 0 성공 / 1 인자·레시피 오류 / 2 파일 입출력 오류 / 3 처리 오류(메모리 부족 등)
// 결과는 부모 콘솔(있으면)이나 리디렉션된 표준 출력에 쓰고, 로그 파일에도 남긴다.
// MyPaint.exe는 창 프로그램이라 cmd에서는 끝날 때까지 기다리지 않는다:
//   cmd:        start /wait "" MyPaint.exe --pipeline ...
//   PowerShell: Start-Process MyPaint.exe -ArgumentList ... -Wait   (또는 결과를 파이프로 받으면 기다린다)
namespace CommandLineRunner
{
    enum ExitCode
    {
        kOk = 0,
        kArgumentError = 1,
        kIoError = 2,
        kProcessingError = 3,
    };

    // 명령줄 모드로 실행해야 하는 인자인지 (--pipeline, --help)
    bool IsCommandLineMode(int argc, wchar_t** argv);
    // 처리하고 종료 코드를 돌려준다.
    int Run(int argc, wchar_t** argv);
}
