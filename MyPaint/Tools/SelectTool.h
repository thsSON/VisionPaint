#pragma once

#include "Tools/Tool.h"

// 사각형 선택. 선택 영역 밖을 끌면 새로 선택하고, 안을 끌면 픽셀을 떼어 내 옮긴다.
// 선택 영역 밖을 누르면 떠 있던 이미지를 내려놓는다. (상태는 CSelection이 가진다)
class CSelectTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;
    bool UsesSelection() const override { return true; }

private:
    enum class Mode
    {
        None,
        Marquee, // 새 선택 영역 그리기
        Move,    // 선택 영역 옮기기
    };

    Mode m_mode = Mode::None;
    CPoint m_anchor; // Marquee: 시작점, Move: 선택 영역 왼쪽 위에서 잡은 점까지의 거리
};
