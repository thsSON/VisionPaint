#pragma once

class CPaintDocument;

enum class MouseButton
{
    Left,
    Right,
};

// 도구 패널에서 고르는 값. 모든 도구가 공유한다.
struct ToolSettings
{
    COLORREF primaryColor = RGB(0, 0, 0);       // 왼쪽 버튼으로 그리는 색
    COLORREF secondaryColor = RGB(255, 255, 255); // 오른쪽 버튼으로 그리는 색
    int lineWidth = 1;
};

// 도구가 마우스 이벤트 하나를 처리하는 동안 쓰는 정보. 좌표는 모두 캔버스 좌표다.
struct ToolContext
{
    CPaintDocument& document;
    const ToolSettings& settings;
    MouseButton button;
    std::function<void(const CRect&)> invalidateCanvas; // 캔버스 좌표 영역을 다시 그리게 한다

    COLORREF ActiveColor() const
    {
        return button == MouseButton::Left ? settings.primaryColor : settings.secondaryColor;
    }
};

// 그리기 도구 (Strategy 패턴). 캔버스 창은 현재 도구가 무엇인지 모른 채 이벤트만 전달한다.
class ITool
{
public:
    virtual ~ITool() = default;

    virtual void OnBegin(ToolContext& ctx, CPoint pt) = 0;
    virtual void OnDrag(ToolContext& ctx, CPoint pt) = 0;
    // 캔버스를 바꿨으면 true를 돌려준다.
    virtual bool OnEnd(ToolContext& ctx, CPoint pt) = 0;
};
