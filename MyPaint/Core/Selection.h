#pragma once

#include "ImageProc/ImageView.h"

#include <functional>

class CPaintDocument;

// 사각형 선택 영역과 "떠 있는" 이미지.
//
// 흐름 (그림판과 같음):
//   SetRect()  : 테두리만 있는 선택 (픽셀은 아직 캔버스에 있음)
//   Lift()     : 선택한 픽셀을 떠 있는 이미지로 떼어 내고 원래 자리는 투명하게 만든다. 기록은 아직 하지 않는다.
//   MoveTo()   : 떠 있는 이미지를 옮긴다.
//   Drop()     : 캔버스에 내려놓고 선택을 해제한다. 떼어 낸 자리와 내려놓은 자리를 합쳐 실행 취소 한 단계로 기록한다.
// 문서의 shadow(마지막 확정 상태)는 Drop 전까지 그대로이므로, 이동 전 상태가 한 번에 기록된다.
class CSelection
{
public:
    bool IsActive() const { return !m_rect.IsRectEmpty(); }
    bool IsFloating() const { return m_floating.IsValid(); }

    // 캔버스 좌표. 떠 있는 이미지는 캔버스 밖으로 일부 나갈 수 있다.
    const CRect& Rect() const { return m_rect; }
    const ImageProc::Image& Floating() const { return m_floating; }
    // 떠 있는 이미지의 픽셀을 직접 바꿀 때 (비전 필터). 크기는 바꿀 수 없다.
    ImageProc::ImageView FloatingView() { return m_floating.View(); }

    void SetRect(const CRect& rect);
    bool Lift(CPaintDocument& document);
    void SetFloating(ImageProc::Image&& image, CPoint topLeft);
    void MoveTo(CPoint topLeft);

    // 떠 있는 이미지에 연산을 적용한다(필요하면 먼저 떼어 냄). 결과 크기로 선택 영역이 바뀐다.
    bool Transform(CPaintDocument& document,
                   const std::function<ImageProc::Image(const ImageProc::ImageView&)>& operation);

    // 문서가 바뀌었으면(기록했으면) true.
    bool Drop(CPaintDocument& document);
    bool Delete(CPaintDocument& document);

    // 선택 영역의 내용 (복사용)
    ImageProc::Image Content(CPaintDocument& document) const;

    // 기록 없이 버린다. 문서가 통째로 바뀌었을 때만 쓴다.
    void Reset();

private:
    CRect m_rect;
    ImageProc::Image m_floating;
    CRect m_source; // 떼어 낸 원래 자리 (Drop 때 함께 기록)
};
