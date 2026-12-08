#pragma once

#include "Tools/Tool.h"

// 캔버스의 색을 집어 왼쪽 버튼은 색 1, 오른쪽 버튼은 색 2로 정한다.
// 끝나면 이전 도구로 돌아간다 (그림판과 같은 동작, 처리는 대화 상자가 한다).
class CPickerTool : public ITool
{
public:
    void OnBegin(ToolContext& ctx, CPoint pt) override;
    void OnDrag(ToolContext& ctx, CPoint pt) override;
    void OnEnd(ToolContext& ctx, CPoint pt) override;

private:
    static void Pick(ToolContext& ctx, CPoint pt);
};
