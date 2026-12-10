#pragma once

#include "Tools/Tool.h"

// 텍스트: 끌거나 클릭한 자리에 글 상자를 연다. 입력과 확정은 캔버스 창의 글 상자가 맡는다.
// 글 상자가 열려 있을 때 바깥을 클릭만 하면 지금 글을 확정하기만 하고,
// 바깥에서 끌면 확정한 뒤 그 드래그로 새 글 상자를 연다. (선택 도구와 같은 흐름)
class CTextTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    CRect BoxFor(CPoint pt) const;

    bool m_active = false;       // 왼쪽 버튼으로 시작한 획인지
    bool m_closedText = false;   // 이번 클릭으로 열려 있던 글 상자를 확정했는지
    CPoint m_anchor;
};
