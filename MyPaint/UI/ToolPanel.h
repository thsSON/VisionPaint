#pragma once

#include "Core/CanvasBackground.h"
#include "Tools/Tool.h"

// 창 위쪽의 도구 패널 (그림판 리본을 단순화). 버튼을 컨트롤로 만들지 않고 직접 그린다.
//  [도구 아이콘 + 글꼴] [도형 아이콘] [스타일] [두께 ▾] [색 1/색 2/배경 | 팔레트 28색 | 색 편집]
// 아이콘 버튼에는 툴팁으로 이름을 보여 준다.
class CToolPanel : public CWnd
{
public:
    BOOL Create(CWnd* parent, UINT id);

    void SetSettings(ToolSettings* settings) { m_settings = settings; }
    void SetCurrentTool(ToolId tool);
    int PreferredHeight() const;
    // "배경" 칸에 보여 줄 문서 배경
    void SetBackgroundPreview(const CanvasBackground& background);

    // 색 편집 대화 상자의 "사용자 지정 색" 16개 (프로그램이 켜져 있는 동안 유지)
    static COLORREF* CustomColors();

    std::function<void(ToolId)> onToolSelected;
    std::function<void()> onSettingsChanged;
    std::function<void()> onEditBackground; // "배경" 칸을 눌렀을 때
    std::function<void(const CString&)> onHoverText; // 아이콘 위에 커서가 오면 이름 (상태 표시줄용)

protected:
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg BOOL OnToolTipText(UINT id, NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnMouseLeave();

    DECLARE_MESSAGE_MAP()

private:
    enum class ItemKind
    {
        Tool,
        ShapeIcon, // 도형 (아이콘으로 표시하는 도구)
        Style,     // 도형 스타일
        Font,      // 텍스트 글꼴
        Width,     // 두께: 누르면 목록이 펼쳐진다
        ColorSlot,
        Palette,
        EditColor,
    };

    struct Item
    {
        ItemKind kind;
        int value; // Tool: ToolId, Width: px, ColorSlot: 0 색 1 / 1 색 2 / 2 배경, Palette: 색 번호
        CRect rect;
    };

    struct Group
    {
        CRect rect;
        const wchar_t* caption;
    };

    int Scale(int dip) const;
    void Layout();
    void UpdateFont();
    int HitTest(CPoint pt) const;
    void Activate(const Item& item, MouseButton button);
    void ChooseLineWidth(const Item& item);
    void UpdateToolTips();
    void EditColor(int slot);
    void EditFont();
    CString HoverText(const Item& item) const;
    void DrawToolGlyph(CDC& dc, ToolId tool, const CRect& rect) const;
    void DrawShapeGlyph(CDC& dc, ToolId tool, const CRect& rect) const;
    void DrawStyleGlyph(CDC& dc, ShapeStyle style, const CRect& rect) const;
    void NotifySettingsChanged();

    void DrawItem(CDC& dc, const Item& item, bool hover) const;
    void DrawButtonFrame(CDC& dc, const CRect& rect, bool selected, bool hover) const;

    ToolSettings* m_settings = nullptr;
    ToolId m_currentTool = ToolId::Pencil;
    CanvasBackground m_background;

    std::vector<Item> m_items;
    std::vector<Group> m_groups;
    int m_hoverIndex = -1;
    bool m_trackingLeave = false;

    CToolTipCtrl m_toolTip;
    CString m_toolTipText; // TTN_NEEDTEXT에 넘긴 문자열이 표시되는 동안 살아 있도록 보관
    size_t m_toolTipCount = 0; // 등록한 툴팁 id의 범위 (1 ~ count)
    CFont m_font;
    UINT m_fontDpi = 0;
};
