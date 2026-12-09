#pragma once

#include "ImageProc/Histogram.h"

#include <functional>

// 히스토그램 그래프 (직접 그림). 막대(한 채널) 또는 선(RGB 겹쳐 보기), Otsu 임계값과 표시 선.
class CHistogramGraph : public CWnd
{
public:
    enum class Channel
    {
        Gray,
        Red,
        Green,
        Blue,
        Rgb, // R, G, B를 선으로 겹쳐 그림
    };

    BOOL Create(CWnd* parent, const CRect& rect, UINT id);
    void SetData(const ImageProc::Histogram& histogram, int otsu);
    void SetChannel(Channel channel);
    void SetLogScale(bool logScale);
    // 따로 표시할 임계값 (이진화 대화 상자의 T). -1이면 없음.
    void SetMarker(int value);

    // 커서 아래 값 (그래프 밖이면 -1)
    std::function<void(int)> onHover;

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnMouseLeave();
    DECLARE_MESSAGE_MAP()

private:
    CRect PlotRect() const;
    int ValueAt(CPoint point) const;
    int XOf(int value, const CRect& plot) const;
    double Scaled(uint64_t count) const;

    ImageProc::Histogram m_histogram;
    int m_otsu = -1;
    int m_marker = -1;
    Channel m_channel = Channel::Gray;
    bool m_logScale = false;
    bool m_tracking = false;
};

// 히스토그램 창 (모덜리스). 선택 영역이 있으면 그 영역(ROI)의 히스토그램.
// 캔버스가 바뀌면 RequestUpdate()를 부른다. 짧은 시간에 여러 번 불려도 마지막에 한 번만 계산한다.
class CHistogramDlg : public CDialog
{
public:
    // 계산할 이미지와 영역을 알려 준다. 이미지가 없으면 false. target은 "전체" / "선택 영역" 같은 설명.
    using Source = std::function<bool(ImageProc::ImageView& view, ImageProc::Rect& roi, CString& target)>;

    BOOL Create(CWnd* parent, Source source);
    void ShowAndUpdate();
    void RequestUpdate();
    void SetMarker(int value);
    bool IsOpen() const { return GetSafeHwnd() != nullptr && IsWindowVisible(); }

protected:
    BOOL OnInitDialog() override;
    void OnCancel() override;
    void OnOK() override {}

    afx_msg void OnTimer(UINT_PTR id);
    afx_msg void OnChannelChanged();
    afx_msg void OnLogScaleChanged();
    afx_msg void OnExportCsv();
    DECLARE_MESSAGE_MAP()

private:
    void Recompute();
    void UpdateStats();
    void ShowHover(int value);
    const ImageProc::Bins& SelectedBins() const;

    Source m_source;
    CHistogramGraph m_graph;
    ImageProc::Histogram m_histogram;
    int m_otsu = -1;
    CString m_target;
};
