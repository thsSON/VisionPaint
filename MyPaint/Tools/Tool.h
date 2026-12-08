#pragma once

class CPaintDocument;
class CSelection;

enum class MouseButton
{
    Left,
    Right,
};

enum class ToolId
{
    Pencil,
    Brush,
    Eraser,
    Fill,
    Picker,
    Line,
    Rectangle,
    Ellipse,
    Select,
};
constexpr int kToolCount = 9;

// 도구 패널에서 고르는 값. 모든 도구가 공유한다.
struct ToolSettings
{
    COLORREF primaryColor = RGB(0, 0, 0);         // 왼쪽 버튼으로 그리는 색 (색 1)
    COLORREF secondaryColor = RGB(255, 255, 255); // 오른쪽 버튼으로 그리는 색 (색 2)
    int lineWidth = 1;

    int EraserSize() const { return (std::max)(4, lineWidth * 3); }
};

// 도구가 마우스 이벤트 하나를 처리하는 동안 쓰는 정보. 좌표는 모두 캔버스 좌표다.
struct ToolContext
{
    CPaintDocument& document;
    ToolSettings& settings;
    MouseButton button;
    bool shiftDown;

    // 캔버스를 바꾼 영역을 알린다. (화면 갱신 + 실행 취소 기록 대상)
    std::function<void(const CRect&)> canvasChanged;
    // 이번 획에서 바꾼 영역을 획 시작 전 상태로 되돌린다. (도형 미리보기)
    std::function<void(const CRect&)> restoreCanvas;
    // 스포이트가 색을 골랐을 때
    std::function<void()> colorPicked;

    // 선택 도구용: 선택 영역 상태, 선택 영역이 바뀌었을 때(화면 갱신), 선택 영역 작업으로 문서가 바뀌었을 때
    CSelection& selection;
    std::function<void()> selectionChanged;
    std::function<void()> documentChanged;

    COLORREF ActiveColor() const
    {
        return button == MouseButton::Left ? settings.primaryColor : settings.secondaryColor;
    }

    CDC* CanvasDC() const;
};

// 그리기 도구 (Strategy 패턴). 캔버스 창은 현재 도구가 무엇인지 모른 채 이벤트만 전달한다.
class ITool
{
public:
    virtual ~ITool() = default;

    virtual void OnBegin(ToolContext& ctx, CPoint pt) = 0;
    virtual void OnDrag(ToolContext& ctx, CPoint pt) = 0;
    virtual void OnEnd(ToolContext& ctx, CPoint pt) = 0;

    // 선택 영역을 다루는 도구인지 (커서 모양, 도구를 바꿀 때 선택 영역 내려놓기)
    virtual bool UsesSelection() const { return false; }
};

std::unique_ptr<ITool> CreateTool(ToolId id);
const wchar_t* ToolName(ToolId id);
