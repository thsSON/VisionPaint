#include "pch.h"
#include "Infra/CommandLineRunner.h"
#include "Core/CanvasBackground.h"
#include "Core/Dib.h"
#include "ImageProc/Parallel.h"
#include "ImageProc/Pipeline.h"
#include "Infra/Logger.h"
#include "Utils/ImageIO.h"

#include <chrono>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    // 부모 콘솔에 붙거나(cmd, PowerShell), 표준 출력이 파일/파이프로 리디렉션돼 있으면 그곳에 쓴다.
    class Output
    {
    public:
        Output()
        {
            m_handle = ::GetStdHandle(STD_OUTPUT_HANDLE);
            if (m_handle == nullptr || m_handle == INVALID_HANDLE_VALUE)
            {
                if (::AttachConsole(ATTACH_PARENT_PROCESS))
                    m_handle = ::GetStdHandle(STD_OUTPUT_HANDLE);
            }
            DWORD mode = 0;
            m_console = m_handle != nullptr && m_handle != INVALID_HANDLE_VALUE && ::GetConsoleMode(m_handle, &mode);
        }

        void Line(const CString& text)
        {
            if (m_handle == nullptr || m_handle == INVALID_HANDLE_VALUE)
                return;
            const CString line = text + L"\r\n";
            DWORD written = 0;
            if (m_console)
            {
                ::WriteConsoleW(m_handle, line.GetString(), static_cast<DWORD>(line.GetLength()), &written, nullptr);
            }
            else
            {
                const CStringA utf8(CW2A(line, CP_UTF8));
                ::WriteFile(m_handle, utf8.GetString(), static_cast<DWORD>(utf8.GetLength()), &written, nullptr);
            }
        }

    private:
        HANDLE m_handle = nullptr;
        bool m_console = false;
    };

    CString FromUtf8(const std::string& text)
    {
        return CString(CA2W(text.c_str(), CP_UTF8));
    }

    void PrintUsage(Output& out)
    {
        out.Line(L"MyPaint 명령줄 일괄 처리");
        out.Line(L"  MyPaint.exe --pipeline \"<레시피>\" <입력 그림> <출력 그림> [--threads N]");
        out.Line(L"  예: MyPaint.exe --pipeline \"grayscale, gaussian, threshold:otsu\" in.png out.png");
        out.Line(L"  --threads N : 스레드 수 (기본: CPU 스레드 수, 1이면 단일 스레드)");
        out.Line(L"  종료 코드: 0 성공, 1 인자/레시피 오류, 2 파일 입출력 오류, 3 처리 오류");
    }
}

namespace CommandLineRunner
{
    bool IsCommandLineMode(int argc, wchar_t** argv)
    {
        if (argc < 2)
            return false;
        const CString first = argv[1];
        return first == L"--pipeline" || first == L"--help" || first == L"/?";
    }

    int Run(int argc, wchar_t** argv)
    {
        Output out;
        Logger::Initialize();

        const CString first = argv[1];
        if (first != L"--pipeline")
        {
            PrintUsage(out);
            return kOk;
        }

        // 인자: --pipeline <레시피> <입력> <출력> [--threads N]
        if (argc != 5 && argc != 7)
        {
            out.Line(L"오류: 인자 개수가 맞지 않습니다.");
            PrintUsage(out);
            return kArgumentError;
        }
        const CString recipeText = argv[2];
        const CString input = argv[3];
        const CString output = argv[4];
        int threads = ImageProc::HardwareThreadCount();
        if (argc == 7)
        {
            wchar_t* end = nullptr;
            const long value = wcstol(argv[6], &end, 10);
            if (CString(argv[5]) != L"--threads" || end == nullptr || *end != L'\0' || value < 1 || value > 64)
            {
                out.Line(L"오류: --threads 뒤에는 1~64 사이의 수가 와야 합니다.");
                return kArgumentError;
            }
            threads = static_cast<int>(value);
        }
        if (!ImageIO::IsSupportedExtension(output))
        {
            out.Line(L"오류: 출력 파일 형식을 알 수 없습니다 (.png .jpg .bmp .gif .tif): " + output);
            return kArgumentError;
        }

        ImageProc::Pipeline pipeline;
        std::string parseError;
        if (!pipeline.Parse(std::string(CW2A(recipeText, CP_UTF8)), parseError) || pipeline.Empty())
        {
            const CString message = pipeline.Empty() && parseError.empty() ? CString(L"레시피가 비어 있습니다")
                                                                            : FromUtf8(parseError);
            out.Line(L"레시피 오류: " + message);
            Logger::Write(Logger::Level::Error, L"Batch", { recipeText, message });
            return kArgumentError;
        }

        CDib canvas;
        bool hasTransparency = false;
        CString error;
        if (!ImageIO::Load(input, canvas, hasTransparency, error))
        {
            out.Line(L"열기 실패: " + error);
            Logger::Write(Logger::Level::Error, L"Batch", { input, error });
            return kIoError;
        }

        std::vector<ImageProc::Pipeline::StepResult> results;
        double ms = 0;
        try
        {
            // 원본 사본(src) → 캔버스(dst)
            const ImageProc::ImageView view = canvas.View();
            ImageProc::Image src = ImageProc::Image::CopyOf(view);
            const auto start = std::chrono::steady_clock::now();
            results = pipeline.Run(src.View(), view, ImageProc::Rect{ 0, 0, view.width, view.height }, threads);
            ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
        catch (const std::bad_alloc&)
        {
            out.Line(L"처리 실패: 메모리가 부족합니다.");
            Logger::Write(Logger::Level::Error, L"Batch", { recipeText, input, L"out of memory" });
            return kProcessingError;
        }

        // 투명한 픽셀이 있던 그림이면 투명 배경으로 저장한다 (PNG/TIFF는 알파 유지)
        CanvasBackground background;
        background.transparent = hasTransparency;
        if (!ImageIO::Save(output, canvas, background, error))
        {
            out.Line(L"저장 실패: " + error);
            Logger::Write(Logger::Level::Error, L"Batch", { output, error });
            return kIoError;
        }

        const int used = ImageProc::EffectiveThreadCount(threads, static_cast<long long>(canvas.Width()) * canvas.Height(),
                                                         canvas.Height());
        CString size;
        size.Format(L"%dx%d", canvas.Width(), canvas.Height());
        CString threadText;
        threadText.Format(used == 1 ? L"%d thread" : L"%d threads", used);
        CString time;
        time.Format(L"%.1f ms", ms);
        const CString described = FromUtf8(pipeline.Describe(results));
        Logger::Write(Logger::Level::Info, L"Batch", { described, input + L" -> " + output, size, threadText, time, L"OK" });

        out.Line(L"완료: " + described);
        out.Line(L"  " + input + L" -> " + output + L"  (" + size + L", " + threadText + L", " + time + L")");
        for (size_t i = 0; i < results.size(); ++i)
        {
            CString line;
            line.Format(L"  %zu. %s  %.1f ms", i + 1, FromUtf8(ImageProc::StepToRecipe(*pipeline.Steps()[i])).GetString(),
                        results[i].ms);
            if (!results[i].autoInfo.empty())
                line += L"  (" + FromUtf8(results[i].autoInfo) + L")";
            out.Line(line);
        }
        return kOk;
    }
}
