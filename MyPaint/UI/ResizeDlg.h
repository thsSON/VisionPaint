#pragma once

#include "ImageProc/Geometry.h"

// 이미지 크기 조정 대화 상자. 백분율 또는 픽셀로 입력하고, 비율 유지와 보간 방식을 고른다.
class CResizeDlg : public CDialog
{
public:
    CResizeDlg(CSize original, CWnd* parent);

    CSize ResultSize() const { return m_result; }
    ImageProc::Interpolation ResultInterpolation() const { return m_interpolation; }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;

    afx_msg void OnModeChanged();
    afx_msg void OnWidthChanged();
    afx_msg void OnHeightChanged();
    afx_msg void OnKeepRatioChanged();

    DECLARE_MESSAGE_MAP()

private:
    bool ByPercent() const;
    bool KeepRatio() const;
    int ReadValue(int id) const;
    void WriteValue(int id, int value);
    // 입력값으로 결과 크기를 계산한다. 범위를 벗어나면 false.
    bool ComputeSize(CSize& size) const;
    void SyncOther(bool widthChanged);
    void UpdateUnitsAndInfo();

    CSize m_original;
    CSize m_result;
    ImageProc::Interpolation m_interpolation = ImageProc::Interpolation::Bilinear;
    bool m_updating = false; // 코드에서 값을 바꾸는 중에는 EN_CHANGE를 무시한다
};
