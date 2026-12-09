#pragma once

#include "Tools/Tool.h"

// 텍스트: 끌거나 클릭한 자리에 글 상자를 연다. 입력과 확정은 캔버스 창의 글 상자가 맡는다.
// 글 상자가 열려 있을 때 캔버스를 누르면 지금 글을 확정하기만 한다. (그림판과 같은 동작)
class CTextTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    CRect BoxFor(CPoint pt) const;

    bool m_active = false; // 이번 클릭이 새 글 상자를 여는 클릭인지
    CPoint m_anchor;
};
