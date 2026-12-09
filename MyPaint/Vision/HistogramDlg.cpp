#include "pch.h"
#include "Vision/HistogramDlg.h"
#include "Infra/Logger.h"
#include "Vision/VisionSettings.h"
#include "Resource.h"

#include <cmath>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    constexpr UINT_PTR kUpdateTimer = 1;
    constexpr UINT kUpdateDelayMs = 120; // 선택 영역을 끄는 동안처럼 연달아 불리면 마지막에 한 번만 계산

    const COLORREF kBackground = RGB(255, 255, 255);
    const COLORREF kGrid = RGB(230, 230, 230);
    const COLORREF kAxisText = RGB(110, 110, 110);
    const COLORREF kOtsuColor = RGB(30, 100, 220);
    const COLORREF kMarkerColor = RGB(220, 40, 40);

    COLORREF ChannelColor(CHistogramGraph::Channel channel)
    {
        switch (channel)
        {
        case CHistogramGraph::Channel::Red: return RGB(220, 60, 60);
        case CHistogramGraph::Channel::Green: return RGB(40, 160, 70);
        case CHistogramGraph::Channel::Blue: return RGB(50, 90, 220);
        default: return RGB(90, 90, 90);
        }
    }

    const ImageProc::Bins& BinsOf(const ImageProc::Histogram& h, CHistogramGraph::Channel channel)
    {
        switch (channel)
        {
        case CHistogramGraph::Channel::Red: return h.red;
        case CHistogramGraph::Channel::Green: return h.green;
        case CHistogramGraph::Channel::Blue: return h.blue;
        default: return h.gray;
        }
    }

    // 1234567 → "1,234,567"
    CString WithSeparators(uint64_t value)
    {
        CString digits;
        digits.Format(L"%llu", value);
        CString out;
        const int n = digits.GetLength();
        for (int i = 0; i < n; ++i)
        {
            if (i > 0 && (n - i) % 3 == 0)
                out += L',';
            out += digits[i];
        }
        return out;
    }

    int ScaleForWindow(HWND hwnd, int dip)
    {
        return ::MulDiv(dip, static_cast<int>(::GetDpiForWindow(hwnd)), 96);
    }
}

// ---------------------------------------------------------------------------
// 그래프
// ---------------------------------------------------------------------------

BEGIN_MESSAGE_MAP(CHistogramGraph, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
END_MESSAGE_MAP()

BOOL CHistogramGraph::Create(CWnd* parent, const CRect& rect, UINT id)
{
    const CString className = AfxRegisterWndClass(CS_HREDRAW | CS_VREDRAW, ::LoadCursor(nullptr, IDC_CROSS));
    return CWnd::CreateEx(WS_EX_CLIENTEDGE, className, L"", WS_CHILD | WS_VISIBLE, rect, parent, id);
}

void CHistogramGraph::SetData(const ImageProc::Histogram& histogram, int otsu)
{
    m_histogram = histogram;
    m_otsu = otsu;
    Invalidate(FALSE);
}

void CHistogramGraph::SetChannel(Channel channel)
{
    m_channel = channel;
    Invalidate(FALSE);
}

void CHistogramGraph::SetLogScale(bool logScale)
{
    m_logScale = logScale;
    Invalidate(FALSE);
}

void CHistogramGraph::SetMarker(int value)
{
    if (m_marker == value)
        return;
    m_marker = value;
    if (GetSafeHwnd() != nullptr)
        Invalidate(FALSE);
}

CRect CHistogramGraph::PlotRect() const
{
    CRect client;
    GetClientRect(&client);
    const int pad = ScaleForWindow(m_hWnd, 8);
    return CRect(client.left + pad, client.top + ScaleForWindow(m_hWnd, 16), client.right - pad,
                 client.bottom - ScaleForWindow(m_hWnd, 18));
}

int CHistogramGraph::XOf(int value, const CRect& plot) const
{
    return plot.left + ::MulDiv(value, plot.Width(), 256);
}

int CHistogramGraph::ValueAt(CPoint point) const
{
    const CRect plot = PlotRect();
    if (point.x < plot.left || point.x >= plot.right || plot.Width() <= 0)
        return -1;
    return (std::min)(255, static_cast<int>((point.x - plot.left) * 256 / plot.Width()));
}

double CHistogramGraph::Scaled(uint64_t count) const
{
    return m_logScale ? std::log1p(static_cast<double>(count)) : static_cast<double>(count);
}

BOOL CHistogramGraph::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE;
}

void CHistogramGraph::OnPaint()
{
    CPaintDC paintDC(this);
    CRect client;
    GetClientRect(&client);

    CDC dc;
    dc.CreateCompatibleDC(&paintDC);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&paintDC, client.Width(), client.Height());
    CBitmap* oldBitmap = dc.SelectObject(&bitmap);
    CFont* oldFont = dc.SelectObject(GetParent()->GetFont());
    dc.FillSolidRect(client, kBackground);
    dc.SetBkMode(TRANSPARENT);

    const CRect plot = PlotRect();

    // 눈금 (0, 64, 128, 192, 255)
    dc.SetTextColor(kAxisText);
    for (int value : { 0, 64, 128, 192, 255 })
    {
        const int x = XOf(value, plot) + (value == 255 ? plot.Width() / 512 : 0);
        dc.FillSolidRect(x, plot.top, 1, plot.Height(), kGrid);
        CString label;
        label.Format(L"%d", value);
        const CSize size = dc.GetTextExtent(label);
        const int labelX = (std::max)(0, (std::min)(static_cast<int>(client.right - size.cx), x - static_cast<int>(size.cx / 2)));
        dc.TextOut(labelX, plot.bottom + 2, label);
    }

    // 표시할 채널과 최댓값
    std::vector<Channel> channels;
    if (m_channel == Channel::Rgb)
        channels = { Channel::Red, Channel::Green, Channel::Blue };
    else
        channels = { m_channel };
    double maxValue = 0;
    for (Channel c : channels)
    {
        for (uint64_t v : BinsOf(m_histogram, c))
            maxValue = (std::max)(maxValue, Scaled(v));
    }

    if (maxValue > 0)
    {
        auto heightOf = [&](uint64_t count) {
            return static_cast<int>(std::lround(Scaled(count) / maxValue * plot.Height()));
        };
        if (m_channel != Channel::Rgb)
        {
            const ImageProc::Bins& bins = BinsOf(m_histogram, m_channel);
            const COLORREF color = ChannelColor(m_channel);
            for (int v = 0; v < 256; ++v)
            {
                const int h = heightOf(bins[v]);
                if (h <= 0)
                    continue;
                const int x0 = XOf(v, plot);
                const int x1 = (std::max)(x0 + 1, XOf(v + 1, plot));
                dc.FillSolidRect(x0, plot.bottom - h, x1 - x0, h, color);
            }
        }
        else
        {
            for (Channel c : channels)
            {
                const ImageProc::Bins& bins = BinsOf(m_histogram, c);
                CPen pen(PS_SOLID, ScaleForWindow(m_hWnd, 1), ChannelColor(c));
                CPen* oldPen = dc.SelectObject(&pen);
                for (int v = 0; v < 256; ++v)
                {
                    const CPoint pt((XOf(v, plot) + XOf(v + 1, plot)) / 2, plot.bottom - heightOf(bins[v]));
                    if (v == 0)
                        dc.MoveTo(pt);
                    else
                        dc.LineTo(pt);
                }
                dc.SelectObject(oldPen);
            }
        }
    }
    else
    {
        dc.SetTextColor(kAxisText);
        dc.DrawText(L"픽셀이 없습니다 (모두 투명)", CRect(plot), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // 임계값 선과 이름
    auto drawLine = [&](int value, COLORREF color, int style, const CString& label, bool right) {
        if (value < 0 || value > 255)
            return;
        const int x = (XOf(value, plot) + XOf(value + 1, plot)) / 2;
        CPen pen(style, 1, color);
        CPen* oldPen = dc.SelectObject(&pen);
        dc.MoveTo(x, plot.top - ScaleForWindow(m_hWnd, 2));
        dc.LineTo(x, plot.bottom);
        dc.SelectObject(oldPen);
        dc.SetTextColor(color);
        const CSize size = dc.GetTextExtent(label);
        int tx = right ? x + 3 : x - static_cast<int>(size.cx) - 3;
        tx = (std::max)(0, (std::min)(static_cast<int>(client.right - size.cx), tx));
        dc.TextOut(tx, client.top + 1, label);
    };
    CString otsuLabel;
    otsuLabel.Format(L"Otsu %d", m_otsu);
    drawLine(m_otsu, kOtsuColor, PS_DOT, otsuLabel, false);
    CString markerLabel;
    markerLabel.Format(L"T %d", m_marker);
    drawLine(m_marker, kMarkerColor, PS_SOLID, markerLabel, true);

    paintDC.BitBlt(0, 0, client.Width(), client.Height(), &dc, 0, 0, SRCCOPY);
    dc.SelectObject(oldFont);
    dc.SelectObject(oldBitmap);
}

void CHistogramGraph::OnMouseMove(UINT nFlags, CPoint point)
{
    CWnd::OnMouseMove(nFlags, point);
    if (!m_tracking)
    {
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, m_hWnd, 0 };
        m_tracking = ::TrackMouseEvent(&tme) != FALSE;
    }
    if (onHover)
        onHover(ValueAt(point));
}

void CHistogramGraph::OnMouseLeave()
{
    m_tracking = false;
    if (onHover)
        onHover(-1);
}

// ---------------------------------------------------------------------------
// 대화 상자
// ---------------------------------------------------------------------------

BEGIN_MESSAGE_MAP(CHistogramDlg, CDialog)
    ON_WM_TIMER()
    ON_CBN_SELCHANGE(IDC_HIST_CHANNEL, &CHistogramDlg::OnChannelChanged)
    ON_BN_CLICKED(IDC_HIST_LOG, &CHistogramDlg::OnLogScaleChanged)
    ON_BN_CLICKED(IDC_HIST_CSV, &CHistogramDlg::OnExportCsv)
END_MESSAGE_MAP()

BOOL CHistogramDlg::Create(CWnd* parent, Source source)
{
    m_source = std::move(source);
    return CDialog::Create(IDD_HISTOGRAM, parent);
}

BOOL CHistogramDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    auto* combo = static_cast<CComboBox*>(GetDlgItem(IDC_HIST_CHANNEL));
    combo->AddString(L"Gray (휘도)");
    combo->AddString(L"R (빨강)");
    combo->AddString(L"G (초록)");
    combo->AddString(L"B (파랑)");
    combo->AddString(L"RGB 겹쳐 보기");
    combo->SetCurSel(0);

    CRect graphRect;
    GetDlgItem(IDC_HIST_GRAPH)->GetWindowRect(&graphRect);
    ScreenToClient(&graphRect);
    m_graph.Create(this, graphRect, IDC_HIST_GRAPH + 100);
    m_graph.onHover = [this](int value) { ShowHover(value); };

    // 주 창 오른쪽 위에 둔다.
    CRect owner;
    GetParent()->GetWindowRect(&owner);
    CRect self;
    GetWindowRect(&self);
    CRect work;
    ::SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
    int x = owner.right - self.Width() - ::MulDiv(24, static_cast<int>(::GetDpiForWindow(m_hWnd)), 96);
    int y = owner.top + ::MulDiv(160, static_cast<int>(::GetDpiForWindow(m_hWnd)), 96);
    x = (std::max)(static_cast<int>(work.left), (std::min)(x, static_cast<int>(work.right) - self.Width()));
    y = (std::max)(static_cast<int>(work.top), (std::min)(y, static_cast<int>(work.bottom) - self.Height()));
    SetWindowPos(nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return TRUE;
}

void CHistogramDlg::ShowAndUpdate()
{
    Recompute();
    ShowWindow(SW_SHOW);
    SetActiveWindow();
}

void CHistogramDlg::RequestUpdate()
{
    if (!IsOpen())
        return;
    SetTimer(kUpdateTimer, kUpdateDelayMs, nullptr); // 다시 부르면 시간이 처음부터 다시 잰다
}

void CHistogramDlg::SetMarker(int value)
{
    m_graph.SetMarker(value);
}

void CHistogramDlg::OnCancel()
{
    KillTimer(kUpdateTimer);
    ShowWindow(SW_HIDE); // 창은 그대로 두고 숨긴다 (다시 열 때 위치와 설정 유지)
}

void CHistogramDlg::OnTimer(UINT_PTR id)
{
    if (id == kUpdateTimer)
    {
        KillTimer(kUpdateTimer);
        Recompute();
        return;
    }
    CDialog::OnTimer(id);
}

void CHistogramDlg::Recompute()
{
    ImageProc::ImageView view;
    ImageProc::Rect roi;
    CString target;
    if (!m_source || !m_source(view, roi, target))
    {
        m_histogram = ImageProc::Histogram();
        target = L"이미지 없음";
    }
    else
    {
        m_histogram = ImageProc::ComputeHistogram(view, roi, VisionSettings::Threads());
    }
    m_otsu = m_histogram.count > 0 ? ImageProc::OtsuThreshold(m_histogram.gray) : -1;
    m_target = target;
    SetDlgItemText(IDC_HIST_TARGET, target);
    m_graph.SetData(m_histogram, m_otsu);
    UpdateStats();
}

const ImageProc::Bins& CHistogramDlg::SelectedBins() const
{
    const int sel = static_cast<const CComboBox*>(GetDlgItem(IDC_HIST_CHANNEL))->GetCurSel();
    return BinsOf(m_histogram, static_cast<CHistogramGraph::Channel>((std::max)(0, sel)));
}

void CHistogramDlg::UpdateStats()
{
    const int sel = static_cast<CComboBox*>(GetDlgItem(IDC_HIST_CHANNEL))->GetCurSel();
    CString text;
    if (m_histogram.count == 0)
    {
        text = L"픽셀 수 0";
    }
    else if (sel == static_cast<int>(CHistogramGraph::Channel::Rgb))
    {
        text.Format(L"픽셀 수 %s", WithSeparators(m_histogram.count).GetString());
        const wchar_t* names[] = { L"R", L"G", L"B" };
        const ImageProc::Bins* bins[] = { &m_histogram.red, &m_histogram.green, &m_histogram.blue };
        for (int i = 0; i < 3; ++i)
        {
            const ImageProc::HistogramStats s = ImageProc::ComputeStats(*bins[i]);
            CString line;
            line.Format(L"\n%s  평균 %.2f   표준편차 %.2f   중앙값 %d   최소 %d   최대 %d", names[i], s.mean, s.stddev,
                        s.median, s.min, s.max);
            text += line;
        }
    }
    else
    {
        const ImageProc::HistogramStats s = ImageProc::ComputeStats(SelectedBins());
        text.Format(L"픽셀 수 %s   최소 %d   최대 %d\n평균 %.2f   표준편차 %.2f   중앙값 %d\nOtsu 임계값 (휘도 기준) %d",
                    WithSeparators(s.count).GetString(), s.min, s.max, s.mean, s.stddev, s.median, m_otsu);
    }
    SetDlgItemText(IDC_HIST_STATS, text);
}

void CHistogramDlg::ShowHover(int value)
{
    CString text;
    const int sel = static_cast<CComboBox*>(GetDlgItem(IDC_HIST_CHANNEL))->GetCurSel();
    if (value >= 0 && sel == static_cast<int>(CHistogramGraph::Channel::Rgb))
    {
        text.Format(L"값 %d:  R %s   G %s   B %s 픽셀", value, WithSeparators(m_histogram.red[value]).GetString(),
                    WithSeparators(m_histogram.green[value]).GetString(),
                    WithSeparators(m_histogram.blue[value]).GetString());
    }
    else if (value >= 0)
    {
        const uint64_t count = SelectedBins()[static_cast<size_t>(value)];
        const double percent = m_histogram.count > 0 ? 100.0 * static_cast<double>(count) / m_histogram.count : 0;
        text.Format(L"값 %d: %s픽셀 (%.2f%%)", value, WithSeparators(count).GetString(), percent);
    }
    SetDlgItemText(IDC_HIST_HOVER, text);
}

void CHistogramDlg::OnChannelChanged()
{
    const int sel = static_cast<CComboBox*>(GetDlgItem(IDC_HIST_CHANNEL))->GetCurSel();
    m_graph.SetChannel(static_cast<CHistogramGraph::Channel>((std::max)(0, sel)));
    UpdateStats();
}

void CHistogramDlg::OnLogScaleChanged()
{
    m_graph.SetLogScale(IsDlgButtonChecked(IDC_HIST_LOG) == BST_CHECKED);
}

void CHistogramDlg::OnExportCsv()
{
    CFileDialog dialog(FALSE, L"csv", L"histogram.csv", OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST,
                       L"CSV 파일 (*.csv)|*.csv|모든 파일 (*.*)|*.*||", this);
    if (dialog.DoModal() != IDOK)
        return;
    const CString path = dialog.GetPathName();

    // 열: 값, Gray, R, G, B (엑셀 등에서 바로 그래프로 그릴 수 있는 형태)
    CStringA csv = "value,gray,red,green,blue\r\n";
    for (int v = 0; v < 256; ++v)
    {
        CStringA line;
        line.Format("%d,%llu,%llu,%llu,%llu\r\n", v, m_histogram.gray[v], m_histogram.red[v], m_histogram.green[v],
                    m_histogram.blue[v]);
        csv += line;
    }

    CFile file;
    CFileException error;
    bool ok = false;
    if (file.Open(path, CFile::modeCreate | CFile::modeWrite | CFile::shareDenyWrite, &error))
    {
        try
        {
            file.Write(csv.GetString(), static_cast<UINT>(csv.GetLength()));
            file.Close();
            ok = true;
        }
        catch (CFileException* e)
        {
            e->Delete();
        }
    }
    Logger::Write(ok ? Logger::Level::Info : Logger::Level::Error, L"Histogram",
                  { L"CSV " + path, m_target, ok ? CString(L"OK") : CString(L"FAILED") });
    if (!ok)
        AfxMessageBox(L"CSV 파일을 저장하지 못했습니다:\n" + path, MB_ICONERROR);
}
