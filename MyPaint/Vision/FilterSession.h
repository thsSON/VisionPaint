#pragma once

#include "ImageProc/Filter.h"

#include <functional>

class CPaintDocument;
class CCanvasView;

// 이미지 처리(필터 하나 또는 파이프라인)를 문서에 적용하는 과정 (대상 결정 → 미리보기 반복 → 확정 또는 취소).
//
// 대상:
//   - 떠 있는 선택 영역(옮기거나 붙여 넣은 이미지)이 있으면 그 이미지 전체
//   - 선택 영역이 있으면 그 사각형(ROI). 3×3 필터는 ROI 바로 바깥 픽셀을 이웃으로 읽는다.
//   - 없으면 캔버스 전체
// Begin에서 원본을 복사해 두고, Apply는 매번 원본에서 다시 계산하므로 미리보기를 몇 번 해도 결과가 같다.
// 캔버스에 적용한 결과는 Commit에서 실행 취소 기록 한 단계가 된다.
class CFilterSession
{
public:
    // src를 읽어 dst의 roi를 쓰는 처리 (ImageProc::ApplyFilter, Pipeline::Run)
    using Operation = std::function<void(const ImageProc::ImageView& src, const ImageProc::ImageView& dst,
                                         const ImageProc::Rect& roi)>;

    CFilterSession(CPaintDocument& document, CCanvasView& canvas);
    ~CFilterSession();

    CFilterSession(const CFilterSession&) = delete;
    CFilterSession& operator=(const CFilterSession&) = delete;

    // margin: 처리가 읽는 이웃 범위. ROI 바깥으로 그만큼 원본을 확보한다.
    // 대상이 없거나 메모리가 부족하면 false.
    bool Begin(int margin);
    // 원본에서 다시 계산해 대상에 쓰고 화면을 갱신한다. 처리 시간(ms)을 돌려준다.
    // 메모리가 부족하면 std::bad_alloc (대상은 원본 그대로).
    double Apply(const Operation& operation);
    // 대상을 원본으로 되돌린다. (미리보기 끄기, 취소) 세션은 계속 쓸 수 있다.
    void Restore();
    // 결과를 확정한다. 캔버스에 실행 취소 기록을 남겼으면 true.
    // (떠 있는 선택 영역은 내려놓을 때 기록되므로 false)
    bool Commit();

    bool OnSelection() const { return m_mode != Mode::Canvas; }
    CSize TargetSize() const { return CSize(m_roi.width, m_roi.height); }
    // 화면·로그용 대상 설명. 예: "301 × 211px, 선택 영역"
    CString TargetText() const;
    // 로그용. 예: "640x400 ROI(260,120,301,211)", "640x400", "floating 120x80"
    CString LogTarget() const;

private:
    enum class Mode
    {
        Canvas,    // 캔버스 전체
        Region,    // 캔버스의 선택 영역
        Floating,  // 떠 있는 선택 영역 이미지
    };

    ImageProc::ImageView TargetView() const;
    void Redraw();

    CPaintDocument& m_document;
    CCanvasView& m_canvas;

    Mode m_mode = Mode::Canvas;
    CRect m_area;               // 원본으로 복사한 부분 (대상 좌표계). ROI + 필터 이웃 범위
    ImageProc::Rect m_roi;      // 필터를 적용할 부분 (m_area 기준 좌표)
    CRect m_roiCanvas;          // 캔버스 좌표의 ROI (Canvas/Region)
    ImageProc::Image m_original;
    bool m_changed = false;     // 대상이 원본과 다를 수 있음
    bool m_finished = false;
};
