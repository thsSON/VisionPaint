#pragma once

#include "Tools/Tool.h"

// 창 위쪽의 도구 패널 (그림판 리본을 단순화). 버튼을 컨트롤로 만들지 않고 직접 그린다.
//  [도구] [도형] [두께] [색 1/색 2 | 팔레트 28색 | 색 편집]
class CToolPanel : public CWnd
{
public:
    BOOL Create(CWnd* parent, UINT id);

    void SetSettings(ToolSettings* settings) { m_settings = settings; }
    void SetCurrentTool(ToolId tool);
    int PreferredHeight() const;

    std::function<void(ToolId)> onToolSelected;
    std::function<void()> onSettingsChanged;

protected:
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
        Width,
        ColorSlot,
        Palette,
        EditColor,
    };

    struct Item
    {
        ItemKind kind;
        int value; // Tool: ToolId, Width: px, ColorSlot: 0/1, Palette: 색 번호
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
    void EditColor(int slot);
    void NotifySettingsChanged();

    void DrawItem(CDC& dc, const Item& item, bool hover) const;
    void DrawButtonFrame(CDC& dc, const CRect& rect, bool selected, bool hover) const;

    ToolSettings* m_settings = nullptr;
    ToolId m_currentTool = ToolId::Pencil;

    std::vector<Item> m_items;
    std::vector<Group> m_groups;
    int m_hoverIndex = -1;
    bool m_trackingLeave = false;

    CFont m_font;
    UINT m_fontDpi = 0;
};
