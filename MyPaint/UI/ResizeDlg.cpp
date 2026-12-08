#include "pch.h"
#include "UI/ResizeDlg.h"
#include "Core/Dib.h"
#include "Resource.h"

#include <cmath>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    constexpr int kMaxDimension = 30000;

    // 대화 상자를 다시 열 때 마지막 선택을 유지한다.
    bool g_byPercent = true;
    bool g_keepRatio = true;
    bool g_bilinear = true;

    int Round(double v)
    {
        return static_cast<int>(std::lround(v));
    }
}

BEGIN_MESSAGE_MAP(CResizeDlg, CDialog)
    ON_BN_CLICKED(IDC_RESIZE_PERCENT, &CResizeDlg::OnModeChanged)
    ON_BN_CLICKED(IDC_RESIZE_PIXELS, &CResizeDlg::OnModeChanged)
    ON_EN_CHANGE(IDC_RESIZE_WIDTH, &CResizeDlg::OnWidthChanged)
    ON_EN_CHANGE(IDC_RESIZE_HEIGHT, &CResizeDlg::OnHeightChanged)
    ON_BN_CLICKED(IDC_RESIZE_KEEP_RATIO, &CResizeDlg::OnKeepRatioChanged)
END_MESSAGE_MAP()

CResizeDlg::CResizeDlg(CSize original, CWnd* parent)
    : CDialog(IDD_RESIZE, parent), m_original(original), m_result(original)
{
}

BOOL CResizeDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    CheckRadioButton(IDC_RESIZE_PERCENT, IDC_RESIZE_PIXELS, g_byPercent ? IDC_RESIZE_PERCENT : IDC_RESIZE_PIXELS);
    CheckDlgButton(IDC_RESIZE_KEEP_RATIO, g_keepRatio ? BST_CHECKED : BST_UNCHECKED);

    auto* combo = static_cast<CComboBox*>(GetDlgItem(IDC_RESIZE_INTERPOLATION));
    combo->AddString(L"Bilinear (부드럽게)");
    combo->AddString(L"Nearest (픽셀 그대로)");
    combo->SetCurSel(g_bilinear ? 0 : 1);

    m_updating = true;
    WriteValue(IDC_RESIZE_WIDTH, g_byPercent ? 100 : m_original.cx);
    WriteValue(IDC_RESIZE_HEIGHT, g_byPercent ? 100 : m_original.cy);
    m_updating = false;
    UpdateUnitsAndInfo();

    auto* width = static_cast<CEdit*>(GetDlgItem(IDC_RESIZE_WIDTH));
    width->SetFocus();
    width->SetSel(0, -1);
    return FALSE; // 포커스를 직접 정했다
}

bool CResizeDlg::ByPercent() const
{
    return IsDlgButtonChecked(IDC_RESIZE_PERCENT) == BST_CHECKED;
}

bool CResizeDlg::KeepRatio() const
{
    return IsDlgButtonChecked(IDC_RESIZE_KEEP_RATIO) == BST_CHECKED;
}

int CResizeDlg::ReadValue(int id) const
{
    BOOL ok = FALSE;
    const UINT value = GetDlgItemInt(id, &ok, FALSE);
    return ok ? static_cast<int>((std::min)(value, 1000000u)) : 0;
}

void CResizeDlg::WriteValue(int id, int value)
{
    SetDlgItemInt(id, static_cast<UINT>(value), FALSE);
}

bool CResizeDlg::ComputeSize(CSize& size) const
{
    const int w = ReadValue(IDC_RESIZE_WIDTH);
    const int h = ReadValue(IDC_RESIZE_HEIGHT);
    if (w <= 0 || h <= 0)
        return false;

    if (ByPercent())
        size = CSize((std::max)(1, Round(m_original.cx * w / 100.0)), (std::max)(1, Round(m_original.cy * h / 100.0)));
    else
        size = CSize(w, h);

    return size.cx <= kMaxDimension && size.cy <= kMaxDimension
        && static_cast<long long>(size.cx) * size.cy <= CDib::kMaxPixels;
}

void CResizeDlg::SyncOther(bool widthChanged)
{
    if (m_updating || !KeepRatio())
        return;

    const int source = ReadValue(widthChanged ? IDC_RESIZE_WIDTH : IDC_RESIZE_HEIGHT);
    if (source <= 0)
        return;

    int other = source; // 백분율이면 가로와 세로가 같은 값
    if (!ByPercent())
    {
        other = widthChanged ? Round(static_cast<double>(source) * m_original.cy / m_original.cx)
                             : Round(static_cast<double>(source) * m_original.cx / m_original.cy);
        other = (std::max)(1, other);
    }

    m_updating = true;
    WriteValue(widthChanged ? IDC_RESIZE_HEIGHT : IDC_RESIZE_WIDTH, other);
    m_updating = false;
}

void CResizeDlg::UpdateUnitsAndInfo()
{
    CString unitW, unitH;
    if (ByPercent())
    {
        unitW = L"%";
        unitH = L"%";
    }
    else
    {
        unitW.Format(L"px (원래 %d)", m_original.cx);
        unitH.Format(L"px (원래 %d)", m_original.cy);
    }
    SetDlgItemText(IDC_RESIZE_WIDTH_UNIT, unitW);
    SetDlgItemText(IDC_RESIZE_HEIGHT_UNIT, unitH);

    CSize size;
    const bool valid = ComputeSize(size);
    CString info;
    if (valid)
        info.Format(L"결과: %d × %d px", size.cx, size.cy);
    else
        info.Format(L"가로·세로는 1~%dpx, 전체 %lld만 픽셀 이하여야 합니다.", kMaxDimension, CDib::kMaxPixels / 10000);
    SetDlgItemText(IDC_RESIZE_INFO, info);
    GetDlgItem(IDOK)->EnableWindow(valid);
}

void CResizeDlg::OnModeChanged()
{
    // 단위를 바꾸면 지금 결과 크기가 유지되도록 값을 환산한다.
    const bool toPercent = ByPercent();
    const int w = ReadValue(IDC_RESIZE_WIDTH);
    const int h = ReadValue(IDC_RESIZE_HEIGHT);

    m_updating = true;
    if (toPercent)
    {
        WriteValue(IDC_RESIZE_WIDTH, (std::max)(1, Round(w * 100.0 / m_original.cx)));
        WriteValue(IDC_RESIZE_HEIGHT, (std::max)(1, Round(h * 100.0 / m_original.cy)));
    }
    else
    {
        WriteValue(IDC_RESIZE_WIDTH, (std::max)(1, Round(m_original.cx * w / 100.0)));
        WriteValue(IDC_RESIZE_HEIGHT, (std::max)(1, Round(m_original.cy * h / 100.0)));
    }
    m_updating = false;
    UpdateUnitsAndInfo();
}

void CResizeDlg::OnWidthChanged()
{
    SyncOther(true);
    if (!m_updating)
        UpdateUnitsAndInfo();
}

void CResizeDlg::OnHeightChanged()
{
    SyncOther(false);
    if (!m_updating)
        UpdateUnitsAndInfo();
}

void CResizeDlg::OnKeepRatioChanged()
{
    SyncOther(true);
    UpdateUnitsAndInfo();
}

void CResizeDlg::OnOK()
{
    CSize size;
    if (!ComputeSize(size))
        return;

    m_result = size;
    const bool bilinear = static_cast<CComboBox*>(GetDlgItem(IDC_RESIZE_INTERPOLATION))->GetCurSel() == 0;
    m_interpolation = bilinear ? ImageProc::Interpolation::Bilinear : ImageProc::Interpolation::Nearest;

    g_byPercent = ByPercent();
    g_keepRatio = KeepRatio();
    g_bilinear = bilinear;
    CDialog::OnOK();
}
