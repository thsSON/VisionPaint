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
    RoundRect,
    Triangle,
    RightTriangle,
    Diamond,
    Arrow,
    Text,
};
constexpr int kToolCount = 15;

// 도형을 어떻게 그릴지
enum class ShapeStyle
{
    Outline,     // 윤곽선만
    Fill,        // 채움만
    OutlineFill, // 윤곽선 + 채움
};

// 도구 패널에서 고르는 값. 모든 도구가 공유한다.
struct ToolSettings
{
    COLORREF primaryColor = RGB(0, 0, 0);         // 왼쪽 버튼으로 그리는 색 (색 1)
    COLORREF secondaryColor = RGB(255, 255, 255); // 오른쪽 버튼으로 그리는 색 (색 2)
    int lineWidth = 1;
    ShapeStyle shapeStyle = ShapeStyle::Outline;
    LOGFONT font = DefaultFont(); // 텍스트 도구. lfHeight는 캔버스 픽셀 기준 (음수 = 글자 높이)

    int EraserSize() const { return (std::max)(4, lineWidth * 3); }

    static LOGFONT DefaultFont()
    {
        LOGFONT lf{};
        lf.lfHeight = -24;
        lf.lfWeight = FW_NORMAL;
        lf.lfCharSet = DEFAULT_CHARSET;
        wcscpy_s(lf.lfFaceName, L"맑은 고딕");
        return lf;
    }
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

    // 텍스트 도구용: 편집 중인 글 상자가 있으면 확정하고 true, 캔버스의 rect 위치에 새 글 상자 열기
    std::function<bool()> finishText;
    std::function<void(const CRect&)> beginText;
    // 끄는 중인 사각형을 점선으로 미리 보여 준다. 빈 사각형이면 지운다. (획이 끝나거나 취소되면 자동으로 지워진다)
    std::function<void(const CRect&)> previewFrame;
    // 누른 뒤 시스템 드래그 거리(SM_CXDRAG, 화면 픽셀) 이상 움직였는지. 클릭과 드래그를 줌과 무관하게 구분한다.
    bool dragged = false;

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
