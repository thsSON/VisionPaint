#include "pch.h"
#include "Vision/BenchmarkDlg.h"
#include "ImageProc/FilterRegistry.h"
#include "ImageProc/Histogram.h"
#include "ImageProc/Parallel.h"
#include "ImageProc/Pipeline.h"
#include "Infra/Logger.h"
#include "Resource.h"

#include <chrono>
#include <functional>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    constexpr UINT WM_START_BENCHMARK = WM_APP + 1;
    const char* kPipelineRecipe = "grayscale, gaussian, threshold:otsu";

    enum Column
    {
        kColumnName,
        kColumnSingle,
        kColumnMulti,
        kColumnSpeedup,
        kColumnSame,
    };

    // 여러 번 재서 가장 짧은 시간 (다른 프로그램, 캐시 상태의 영향을 줄인다)
    double BestOf(int repeats, const std::function<void()>& work)
    {
        double best = 0;
        for (int i = 0; i < repeats; ++i)
        {
            const auto start = std::chrono::steady_clock::now();
            work();
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            best = (i == 0) ? ms : (std::min)(best, ms);
        }
        return best;
    }
}

BEGIN_MESSAGE_MAP(CBenchmarkDlg, CDialog)
    ON_MESSAGE(WM_START_BENCHMARK, &CBenchmarkDlg::OnStartBenchmark)
    ON_BN_CLICKED(IDC_BENCH_RUN, &CBenchmarkDlg::OnRun)
    ON_BN_CLICKED(IDC_BENCH_COPY, &CBenchmarkDlg::OnCopy)
END_MESSAGE_MAP()

CBenchmarkDlg::CBenchmarkDlg(ImageProc::Image&& image, const CString& targetText, CWnd* parent)
    : CDialog(IDD_BENCHMARK, parent), m_image(std::move(image)), m_targetText(targetText)
{
}

BOOL CBenchmarkDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    m_threads = ImageProc::HardwareThreadCount();

    auto* list = static_cast<CListCtrl*>(GetDlgItem(IDC_BENCH_LIST));
    list->SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    CRect rect;
    list->GetClientRect(&rect);
    const int w = rect.Width() - ::GetSystemMetrics(SM_CXVSCROLL);
    CString multiTitle;
    multiTitle.Format(L"%d 스레드 (ms)", m_threads);
    list->InsertColumn(kColumnName, L"작업", LVCFMT_LEFT, w * 40 / 100);
    list->InsertColumn(kColumnSingle, L"1 스레드 (ms)", LVCFMT_RIGHT, w * 17 / 100);
    list->InsertColumn(kColumnMulti, multiTitle, LVCFMT_RIGHT, w * 17 / 100);
    list->InsertColumn(kColumnSpeedup, L"배속", LVCFMT_RIGHT, w * 12 / 100);
    list->InsertColumn(kColumnSame, L"결과", LVCFMT_CENTER, w - w * 86 / 100);

    // 창이 먼저 보이도록 측정은 메시지로 시작한다.
    PostMessage(WM_START_BENCHMARK);
    return TRUE;
}

LRESULT CBenchmarkDlg::OnStartBenchmark(WPARAM, LPARAM)
{
    Run();
    return 0;
}

void CBenchmarkDlg::OnRun()
{
    Run();
}

void CBenchmarkDlg::AddRow(const Row& row)
{
    auto* list = static_cast<CListCtrl*>(GetDlgItem(IDC_BENCH_LIST));
    const int item = list->InsertItem(list->GetItemCount(), row.name);
    CString text;
    text.Format(L"%.1f", row.singleMs);
    list->SetItemText(item, kColumnSingle, text);
    text.Format(L"%.1f", row.multiMs);
    list->SetItemText(item, kColumnMulti, text);
    text.Format(L"×%.1f", row.multiMs > 0 ? row.singleMs / row.multiMs : 0.0);
    list->SetItemText(item, kColumnSpeedup, text);
    list->SetItemText(item, kColumnSame, row.identical ? L"같음" : L"다름!");
    list->EnsureVisible(item, FALSE);
    list->UpdateWindow(); // 측정 중에도 한 줄씩 보이게
}

void CBenchmarkDlg::Run()
{
    CWaitCursor wait;
    auto* list = static_cast<CListCtrl*>(GetDlgItem(IDC_BENCH_LIST));
    list->DeleteAllItems();
    m_rows.clear();
    GetDlgItem(IDC_BENCH_RUN)->EnableWindow(FALSE);
    GetDlgItem(IDC_BENCH_COPY)->EnableWindow(FALSE);

    const int width = m_image.Width();
    const int height = m_image.Height();
    const long long pixels = static_cast<long long>(width) * height;
    const int repeats = pixels > 4000000 ? 3 : 5;
    CString info;
    info.Format(L"측정 중... 대상 %s, %d회 측정한 최솟값", m_targetText.GetString(), repeats);
    SetDlgItemText(IDC_BENCH_INFO, info);
    UpdateWindow();

    CString size;
    size.Format(L"%dx%d", width, height);
    CString threadsText;
    threadsText.Format(L"%d threads", ImageProc::EffectiveThreadCount(m_threads, pixels, height));

    auto record = [&](Row row) {
        AddRow(row);
        m_rows.push_back(row);
        CString times;
        times.Format(L"1 thread %.1f ms | %s %.1f ms | x%.1f", row.singleMs, threadsText.GetString(), row.multiMs,
                     row.multiMs > 0 ? row.singleMs / row.multiMs : 0.0);
        Logger::Write(row.identical ? Logger::Level::Info : Logger::Level::Error, L"Benchmark",
                      { row.name, size, times, row.identical ? CString(L"identical") : CString(L"MISMATCH") });
    };

    bool allSame = true;
    try
    {
        const ImageProc::Rect all{ 0, 0, width, height };
        ImageProc::ImageView src = m_image.View();
        ImageProc::Image single = m_image;
        ImageProc::Image multi = m_image;

        // 등록된 필터 (기본 파라미터, 이진화는 Otsu)
        for (const ImageProc::FilterInfo& filterInfo : ImageProc::FilterRegistry::Instance().Filters())
        {
            std::unique_ptr<ImageProc::FilterBase> filter = filterInfo.create();
            std::string error;
            if (filterInfo.name == "threshold")
                filter->SetParams({ "otsu" }, error);
            Row row;
            row.name = CString(CA2W(ImageProc::StepToRecipe(*filter).c_str(), CP_UTF8));
            row.singleMs = BestOf(repeats, [&] { ImageProc::ApplyFilter(*filter, src, single.View(), all, 1); });
            row.multiMs = BestOf(repeats, [&] { ImageProc::ApplyFilter(*filter, src, multi.View(), all, m_threads); });
            row.identical = single == multi;
            allSame = allSame && row.identical;
            record(row);
        }

        // 히스토그램 (스레드마다 지역 히스토그램 → 합산)
        {
            ImageProc::Histogram h1;
            ImageProc::Histogram hN;
            Row row;
            row.name = L"histogram";
            row.singleMs = BestOf(repeats, [&] { h1 = ImageProc::ComputeHistogram(src, all, 1); });
            row.multiMs = BestOf(repeats, [&] { hN = ImageProc::ComputeHistogram(src, all, m_threads); });
            row.identical = h1.count == hN.count && h1.gray == hN.gray && h1.red == hN.red && h1.green == hN.green
                && h1.blue == hN.blue;
            allSame = allSame && row.identical;
            record(row);
        }

        // 파이프라인 (시연 레시피)
        {
            ImageProc::Pipeline pipeline;
            std::string error;
            pipeline.Parse(kPipelineRecipe, error);
            Row row;
            row.name = CString(L"pipeline: ") + CString(kPipelineRecipe);
            row.singleMs = BestOf(repeats, [&] { pipeline.Run(src, single.View(), all, 1); });
            row.multiMs = BestOf(repeats, [&] { pipeline.Run(src, multi.View(), all, m_threads); });
            row.identical = single == multi;
            allSame = allSame && row.identical;
            record(row);
        }
    }
    catch (const std::bad_alloc&)
    {
        Logger::Write(Logger::Level::Error, L"Benchmark", { size, L"out of memory" });
        SetDlgItemText(IDC_BENCH_INFO, L"메모리가 부족해 벤치마크를 끝내지 못했습니다.");
        GetDlgItem(IDC_BENCH_RUN)->EnableWindow(TRUE);
        return;
    }

    info.Format(L"대상 %s · CPU 스레드 %d개 · %d회 측정한 최솟값 · %s", m_targetText.GetString(), m_threads, repeats,
                allSame ? L"모든 결과가 단일 스레드와 같음" : L"⚠ 결과가 다른 항목이 있습니다");
    SetDlgItemText(IDC_BENCH_INFO, info);
    GetDlgItem(IDC_BENCH_RUN)->EnableWindow(TRUE);
    GetDlgItem(IDC_BENCH_COPY)->EnableWindow(TRUE);
}

void CBenchmarkDlg::OnCopy()
{
    // README에 붙일 수 있는 Markdown 표
    CString text;
    text.Format(L"대상: %d × %dpx, CPU 스레드 %d개 (Release, 최솟값)\r\n\r\n| 작업 | 1 스레드 (ms) | %d 스레드 (ms) | 배속 | 결과 |\r\n|---|---:|---:|---:|:---:|\r\n",
                m_image.Width(), m_image.Height(), m_threads, m_threads);
    for (const Row& row : m_rows)
    {
        CString line;
        line.Format(L"| %s | %.1f | %.1f | ×%.1f | %s |\r\n", row.name.GetString(), row.singleMs, row.multiMs,
                    row.multiMs > 0 ? row.singleMs / row.multiMs : 0.0, row.identical ? L"같음" : L"다름");
        text += line;
    }

    if (!OpenClipboard())
        return;
    ::EmptyClipboard();
    const size_t bytes = (static_cast<size_t>(text.GetLength()) + 1) * sizeof(wchar_t);
    HGLOBAL memory = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory != nullptr)
    {
        void* data = ::GlobalLock(memory);
        memcpy(data, text.GetString(), bytes);
        ::GlobalUnlock(memory);
        if (::SetClipboardData(CF_UNICODETEXT, memory) == nullptr)
            ::GlobalFree(memory);
    }
    ::CloseClipboard();
    SetDlgItemText(IDC_BENCH_INFO, L"표를 클립보드에 복사했습니다 (Markdown).");
}
