#include "pch.h"
#include "Vision/FilterDlg.h"
#include "Vision/FilterSession.h"
#include "Vision/VisionSettings.h"
#include "Resource.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    // 레이아웃 (대화 상자 단위, DLU)
    constexpr int kDialogWidth = 270;
    constexpr int kMargin = 7;
    constexpr int kLabelWidth = 78;
    constexpr int kEditWidth = 36;
    constexpr int kValueRowHeight = 20;
    constexpr int kFlagRowHeight = 15;

    constexpr UINT kFirstControlId = 3000; // 행마다 4개: 이름, 슬라이더, 숫자 입력, 체크 상자
    constexpr UINT kIdsPerRow = 4;

    bool g_previewEnabled = true; // 다음에 열 때도 유지

    bool ParseInt(const CString& text, int& value)
    {
        CString t = text;
        t.Trim();
        if (t.IsEmpty() || t == L"-" || t == L"+")
            return false;
        wchar_t* end = nullptr;
        const long v = wcstol(t, &end, 10);
        if (end == nullptr || *end != L'\0')
            return false;
        value = static_cast<int>((std::max)(-1000000L, (std::min)(1000000L, v)));
        return true;
    }
}

BEGIN_MESSAGE_MAP(CFilterDlg, CDialog)
    ON_WM_HSCROLL()
    ON_BN_CLICKED(IDC_FILTER_PREVIEW, &CFilterDlg::OnPreviewToggled)
END_MESSAGE_MAP()

CFilterDlg::CFilterDlg(ImageProc::FilterBase& filter, CFilterSession* session, const CString& targetText, CWnd* parent)
    : CDialog(IDD_FILTER, parent), m_filter(filter), m_session(session), m_targetText(targetText)
{
    for (size_t i = 0; i < filter.Params().size(); ++i)
        m_initialValues.push_back(filter.Value(i));
}

void CFilterDlg::OnCancel()
{
    for (size_t i = 0; i < m_initialValues.size(); ++i)
        m_filter.SetValue(i, m_initialValues[i]);
    CDialog::OnCancel();
}

BOOL CFilterDlg::OnInitDialog()
{
    CDialog::OnInitDialog();
    SetWindowText(m_filter.DisplayName().c_str());

    CreateRows();
    CheckDlgButton(IDC_FILTER_PREVIEW, g_previewEnabled ? BST_CHECKED : BST_UNCHECKED);
    if (m_session == nullptr)
        GetDlgItem(IDC_FILTER_PREVIEW)->ShowWindow(SW_HIDE);
    SyncControls();
    RunPreview();

    // 첫 슬라이더에 포커스
    for (Row& row : m_rows)
    {
        if (row.slider)
        {
            row.slider->SetFocus();
            return FALSE;
        }
    }
    return TRUE;
}

void CFilterDlg::CreateRows()
{
    auto toPixels = [this](int x, int y, int w, int h) {
        CRect r(x, y, x + w, y + h);
        MapDialogRect(&r);
        return r;
    };
    CFont* font = GetFont();
    const int contentWidth = kDialogWidth - 2 * kMargin;

    int y = kMargin;
    const std::vector<ImageProc::ParamSpec>& specs = m_filter.Params();
    // 파라미터가 많으면(사용자 정의 커널 11개) 행 간격을 줄여 화면에 들어가게 한다.
    const int valueRowHeight = specs.size() > 6 ? 16 : kValueRowHeight;
    for (size_t i = 0; i < specs.size(); ++i)
    {
        const ImageProc::ParamSpec& spec = specs[i];
        const UINT baseId = kFirstControlId + static_cast<UINT>(i) * kIdsPerRow;
        Row row;
        row.param = i;
        if (spec.isFlag)
        {
            row.check = std::make_unique<CButton>();
            row.check->Create(spec.label.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                              toPixels(kMargin, y, contentWidth, 10), this, baseId + 3);
            row.check->SetFont(font);
            y += kFlagRowHeight;
        }
        else
        {
            const int sliderX = kMargin + kLabelWidth;
            const int sliderWidth = contentWidth - kLabelWidth - kEditWidth - 4;
            row.label = std::make_unique<CStatic>();
            row.label->Create(spec.label.c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT,
                              toPixels(kMargin, y + 3, kLabelWidth - 4, 8), this, baseId);
            row.label->SetFont(font);

            row.slider = std::make_unique<CSliderCtrl>();
            row.slider->Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_NOTICKS,
                               toPixels(sliderX, y, sliderWidth, 14), this, baseId + 1);
            row.slider->SetRange(spec.minValue, spec.maxValue, TRUE); // 다시 그리지 않으면 0이 왼쪽 끝에 그려진 채로 남는다
            row.slider->SetPageSize((std::max)(1, (spec.maxValue - spec.minValue) / 20));

            row.edit = std::make_unique<CEdit>();
            row.edit->CreateEx(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | ES_RIGHT,
                               toPixels(kMargin + contentWidth - kEditWidth, y + 1, kEditWidth, 12), this, baseId + 2);
            row.edit->SetFont(font);
            row.edit->SetLimitText(6);
            y += valueRowHeight;
        }
        m_rows.push_back(std::move(row));
    }

    // 고정 컨트롤(미리보기, 정보, 확인/취소)을 행 아래로 옮기고 대화 상자 높이를 맞춘다.
    y += 4;
    GetDlgItem(IDC_FILTER_PREVIEW)->MoveWindow(toPixels(kMargin, y, contentWidth, 10));
    y += 14;
    GetDlgItem(IDC_FILTER_INFO)->MoveWindow(toPixels(kMargin, y, contentWidth, 18));
    y += 22;
    GetDlgItem(IDOK)->MoveWindow(toPixels(kDialogWidth - kMargin - 104, y, 50, 14));
    GetDlgItem(IDCANCEL)->MoveWindow(toPixels(kDialogWidth - kMargin - 50, y, 50, 14));
    y += 14 + kMargin;

    // 탭 순서: 행 컨트롤 → 미리보기 → 확인 → 취소
    CWnd* previous = nullptr;
    for (Row& row : m_rows)
    {
        for (CWnd* w : { static_cast<CWnd*>(row.slider.get()), static_cast<CWnd*>(row.edit.get()),
                         static_cast<CWnd*>(row.check.get()) })
        {
            if (w == nullptr)
                continue;
            if (previous != nullptr)
                w->SetWindowPos(previous, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            previous = w;
        }
    }
    for (UINT id : { static_cast<UINT>(IDC_FILTER_PREVIEW), static_cast<UINT>(IDOK), static_cast<UINT>(IDCANCEL) })
    {
        CWnd* w = GetDlgItem(id);
        if (previous != nullptr)
            w->SetWindowPos(previous, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        previous = w;
    }

    CRect client = toPixels(0, 0, kDialogWidth, y);
    CRect window;
    GetWindowRect(&window);
    CRect currentClient;
    GetClientRect(&currentClient);
    const int extraW = window.Width() - currentClient.Width();
    const int extraH = window.Height() - currentClient.Height();
    SetWindowPos(nullptr, 0, 0, client.Width() + extraW, client.Height() + extraH, SWP_NOMOVE | SWP_NOZORDER);
    CenterWindow();
}

bool CFilterDlg::PreviewEnabled() const
{
    return IsDlgButtonChecked(IDC_FILTER_PREVIEW) == BST_CHECKED;
}

void CFilterDlg::SyncControls()
{
    m_updating = true;
    const std::vector<ImageProc::ParamSpec>& specs = m_filter.Params();
    for (Row& row : m_rows)
    {
        const ImageProc::ParamSpec& spec = specs[row.param];
        if (row.check)
        {
            row.check->SetCheck(m_filter.Value(row.param) != 0 ? BST_CHECKED : BST_UNCHECKED);
            continue;
        }
        // 플래그가 켜져 자동으로 정해지는 값은 결과 값을 보여 주고 입력은 막는다.
        const bool automatic = spec.autoWhenFlag >= 0 && m_filter.Value(static_cast<size_t>(spec.autoWhenFlag)) != 0;
        const int value = automatic ? m_filter.EffectiveValue(row.param) : m_filter.Value(row.param);
        row.slider->SetPos(value);
        row.slider->EnableWindow(!automatic);
        row.edit->EnableWindow(!automatic);

        // 입력 중인 칸은 같은 값이면 그대로 둔다 ("-" 입력 중 등)
        CString text;
        row.edit->GetWindowText(text);
        int shown = 0;
        if (!ParseInt(text, shown) || shown != value)
        {
            text.Format(L"%d", value);
            row.edit->SetWindowText(text);
        }
    }
    m_updating = false;
}

void CFilterDlg::OnValueChanged(size_t rowIndex, int value)
{
    const size_t param = m_rows[rowIndex].param;
    const int before = m_filter.Value(param);
    m_filter.SetValue(param, value);
    if (m_filter.Value(param) == before)
    {
        if (m_filter.Value(param) != value)
            SyncControls(); // 범위 밖 입력은 잘린 값으로 보여 준다
        return;
    }
    RunPreview();
    SyncControls();
}

void CFilterDlg::RunPreview()
{
    CString info;
    if (m_session == nullptr)
    {
        SetDlgItemText(IDC_FILTER_INFO, m_targetText);
        return;
    }
    if (PreviewEnabled())
    {
        CWaitCursor wait;
        double ms = 0;
        try
        {
            ImageProc::FilterBase& filter = m_filter;
            const int threads = VisionSettings::Threads();
            ms = m_session->Apply([&filter, threads](const ImageProc::ImageView& src, const ImageProc::ImageView& dst,
                                                     const ImageProc::Rect& roi) {
                ImageProc::ApplyFilter(filter, src, dst, roi, threads);
            });
        }
        catch (const std::bad_alloc&)
        {
            SetDlgItemText(IDC_FILTER_INFO, L"메모리가 부족해 미리보기를 만들지 못했습니다.");
            return;
        }
        info.Format(L"%s · 처리 시간 %.1f ms", m_targetText.GetString(), ms);
        const std::string autoInfo = m_filter.AutoInfo();
        if (!autoInfo.empty())
            info += L" · " + CString(CA2W(autoInfo.c_str(), CP_UTF8));
        SyncControls(); // 자동 값(Otsu T) 갱신
        if (onPreview)
            onPreview(m_filter);
    }
    else
    {
        m_session->Restore();
        info.Format(L"%s · 미리보기 꺼짐 (확인을 누르면 적용)", m_targetText.GetString());
    }
    SetDlgItemText(IDC_FILTER_INFO, info);
}

void CFilterDlg::OnPreviewToggled()
{
    g_previewEnabled = PreviewEnabled();
    RunPreview();
}

void CFilterDlg::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    CDialog::OnHScroll(nSBCode, nPos, pScrollBar);
    if (m_updating || pScrollBar == nullptr)
        return;
    for (size_t i = 0; i < m_rows.size(); ++i)
    {
        if (m_rows[i].slider && m_rows[i].slider->GetSafeHwnd() == pScrollBar->GetSafeHwnd())
        {
            OnValueChanged(i, m_rows[i].slider->GetPos());
            return;
        }
    }
}

BOOL CFilterDlg::OnCommand(WPARAM wParam, LPARAM lParam)
{
    const UINT id = LOWORD(wParam);
    const UINT code = HIWORD(wParam);
    if (!m_updating && id >= kFirstControlId && id < kFirstControlId + kIdsPerRow * m_rows.size())
    {
        const size_t rowIndex = (id - kFirstControlId) / kIdsPerRow;
        Row& row = m_rows[rowIndex];
        const UINT kind = (id - kFirstControlId) % kIdsPerRow;
        if (kind == 2 && code == EN_CHANGE && row.edit)
        {
            CString text;
            row.edit->GetWindowText(text);
            int value = 0;
            if (ParseInt(text, value))
                OnValueChanged(rowIndex, value);
            return TRUE;
        }
        if (kind == 3 && code == BN_CLICKED && row.check)
        {
            OnValueChanged(rowIndex, row.check->GetCheck() == BST_CHECKED ? 1 : 0);
            return TRUE;
        }
    }
    return CDialog::OnCommand(wParam, lParam);
}
