#include "pch.h"
#include "UI/ToolPanel.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    const COLORREF kBackground = RGB(245, 246, 247);
    const COLORREF kSeparator = RGB(218, 220, 224);
    const COLORREF kCaptionText = RGB(96, 96, 96);
    const COLORREF kText = RGB(32, 32, 32);
    const COLORREF kHoverFill = RGB(229, 241, 251);
    const COLORREF kSelectedFill = RGB(204, 228, 247);
    const COLORREF kSelectedBorder = RGB(0, 120, 215);
    const COLORREF kSwatchBorder = RGB(160, 160, 160);

    // 96 DPI 기준 크기
    constexpr int kPad = 6;
    constexpr int kGap = 3;
    constexpr int kGroupGap = 14;
    constexpr int kRowHeight = 26;
    constexpr int kCaptionHeight = 18;
    constexpr int kToolButtonWidth = 62;
    constexpr int kWidthButtonWidth = 56;
    constexpr int kColorSlotWidth = 44;
    constexpr int kPaletteCell = 22;
    constexpr int kEditColorWidth = 58;
    constexpr int kSlotBackground = 2;

    constexpr ToolId kDrawingTools[] = { ToolId::Pencil, ToolId::Brush, ToolId::Eraser,
                                         ToolId::Fill, ToolId::Picker, ToolId::Select };
    constexpr ToolId kShapeTools[] = { ToolId::Line, ToolId::Rectangle, ToolId::Ellipse };
    constexpr int kLineWidths[] = { 1, 3, 5, 8 };

    constexpr int kPaletteColumns = 14;
    const COLORREF kPalette[] = {
        RGB(0, 0, 0),       RGB(127, 127, 127), RGB(136, 0, 21),    RGB(237, 28, 36),   RGB(255, 127, 39),
        RGB(255, 242, 0),   RGB(34, 177, 76),   RGB(0, 162, 232),   RGB(63, 72, 204),   RGB(163, 73, 164),
        RGB(128, 64, 0),    RGB(0, 64, 64),     RGB(0, 0, 128),     RGB(255, 0, 255),
        RGB(255, 255, 255), RGB(195, 195, 195), RGB(185, 122, 87),  RGB(255, 174, 201), RGB(255, 201, 14),
        RGB(239, 228, 176), RGB(181, 230, 29),  RGB(153, 217, 234), RGB(112, 146, 190), RGB(200, 191, 231),
        RGB(255, 128, 64),  RGB(0, 128, 128),   RGB(128, 128, 255), RGB(64, 0, 64),
    };
    constexpr int kPaletteCount = static_cast<int>(sizeof(kPalette) / sizeof(kPalette[0]));

    COLORREF g_customColors[16] = {
        RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255),
        RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255),
        RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255),
        RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255), RGB(255, 255, 255),
    };
}

BEGIN_MESSAGE_MAP(CToolPanel, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_LBUTTONDOWN()
    ON_WM_RBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
END_MESSAGE_MAP()

BOOL CToolPanel::Create(CWnd* parent, UINT id)
{
    const CString className = AfxRegisterWndClass(0, ::LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr);
    return CWnd::CreateEx(0, className, nullptr, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                          CRect(0, 0, 0, 0), parent, id);
}

COLORREF* CToolPanel::CustomColors()
{
    return g_customColors;
}

void CToolPanel::SetBackgroundPreview(const CanvasBackground& background)
{
    m_background = background;
    if (GetSafeHwnd() != nullptr)
        Invalidate(FALSE);
}

void CToolPanel::SetCurrentTool(ToolId tool)
{
    m_currentTool = tool;
    if (GetSafeHwnd() != nullptr)
        Invalidate(FALSE);
}

int CToolPanel::Scale(int dip) const
{
    const UINT dpi = GetSafeHwnd() != nullptr ? ::GetDpiForWindow(m_hWnd) : 96;
    return ::MulDiv(dip, static_cast<int>(dpi), 96);
}

int CToolPanel::PreferredHeight() const
{
    return Scale(kPad + kRowHeight * 2 + kGap + kCaptionHeight + kPad);
}

void CToolPanel::UpdateFont()
{
    const UINT dpi = ::GetDpiForWindow(m_hWnd);
    if (dpi == m_fontDpi && m_font.GetSafeHandle() != nullptr)
        return;

    NONCLIENTMETRICS ncm{};
    ncm.cbSize = sizeof(ncm);
    ::SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, dpi);
    m_font.DeleteObject();
    m_font.CreateFontIndirect(&ncm.lfMessageFont);
    m_fontDpi = dpi;
}

void CToolPanel::Layout()
{
    UpdateFont();
    m_items.clear();
    m_groups.clear();

    const int top = Scale(kPad);
    const int row = Scale(kRowHeight);
    const int gap = Scale(kGap);
    const int contentHeight = row * 2 + gap;
    const int groupHeight = contentHeight + Scale(kCaptionHeight);
    int x = Scale(kPad);

    auto addGrid = [&](ItemKind kind, const int* values, int count, int columns, int buttonWidth, const wchar_t* caption) {
        const int bw = Scale(buttonWidth);
        for (int i = 0; i < count; ++i)
        {
            const int left = x + (i % columns) * (bw + gap);
            const int itemTop = top + (i / columns) * (row + gap);
            m_items.push_back(Item{ kind, values[i], CRect(left, itemTop, left + bw, itemTop + row) });
        }
        const int right = x + columns * bw + (columns - 1) * gap;
        m_groups.push_back(Group{ CRect(x, top, right, top + groupHeight), caption });
        x = right + Scale(kGroupGap);
    };

    int drawing[_countof(kDrawingTools)];
    for (int i = 0; i < _countof(kDrawingTools); ++i)
        drawing[i] = static_cast<int>(kDrawingTools[i]);
    addGrid(ItemKind::Tool, drawing, _countof(drawing), 3, kToolButtonWidth, L"도구");

    int shapes[_countof(kShapeTools)];
    for (int i = 0; i < _countof(kShapeTools); ++i)
        shapes[i] = static_cast<int>(kShapeTools[i]);
    addGrid(ItemKind::Tool, shapes, _countof(shapes), 2, kToolButtonWidth, L"도형");

    addGrid(ItemKind::Width, kLineWidths, _countof(kLineWidths), 2, kWidthButtonWidth, L"두께");

    // 색 그룹: 색 1, 색 2, 배경, 팔레트, 색 편집
    const int colorGroupLeft = x;
    const int slotWidth = Scale(kColorSlotWidth);
    for (int slot = 0; slot <= kSlotBackground; ++slot)
    {
        m_items.push_back(Item{ ItemKind::ColorSlot, slot, CRect(x, top, x + slotWidth, top + contentHeight) });
        x += slotWidth + gap;
    }
    x += gap;

    const int cell = Scale(kPaletteCell);
    for (int i = 0; i < kPaletteCount; ++i)
    {
        const int left = x + (i % kPaletteColumns) * (cell + gap);
        const int cellTop = top + (i / kPaletteColumns) * (row + gap) + (row - cell) / 2;
        m_items.push_back(Item{ ItemKind::Palette, i, CRect(left, cellTop, left + cell, cellTop + cell) });
    }
    x += kPaletteColumns * (cell + gap) + gap;

    const int editWidth = Scale(kEditColorWidth);
    m_items.push_back(Item{ ItemKind::EditColor, 0, CRect(x, top, x + editWidth, top + contentHeight) });
    x += editWidth;
    m_groups.push_back(Group{ CRect(colorGroupLeft, top, x, top + groupHeight), L"색" });
}

void CToolPanel::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    Layout();
    Invalidate(FALSE);
}

int CToolPanel::HitTest(CPoint pt) const
{
    for (size_t i = 0; i < m_items.size(); ++i)
    {
        if (m_items[i].rect.PtInRect(pt))
            return static_cast<int>(i);
    }
    return -1;
}

void CToolPanel::OnLButtonDown(UINT /*nFlags*/, CPoint point)
{
    const int index = HitTest(point);
    if (index >= 0)
        Activate(m_items[static_cast<size_t>(index)], MouseButton::Left);
}

void CToolPanel::OnRButtonDown(UINT /*nFlags*/, CPoint point)
{
    const int index = HitTest(point);
    if (index >= 0 && m_items[static_cast<size_t>(index)].kind == ItemKind::Palette)
        Activate(m_items[static_cast<size_t>(index)], MouseButton::Right);
}

void CToolPanel::Activate(const Item& item, MouseButton button)
{
    if (m_settings == nullptr)
        return;

    switch (item.kind)
    {
    case ItemKind::Tool:
        if (onToolSelected)
            onToolSelected(static_cast<ToolId>(item.value));
        break;
    case ItemKind::Width:
        m_settings->lineWidth = item.value;
        NotifySettingsChanged();
        break;
    case ItemKind::ColorSlot:
        if (item.value == kSlotBackground)
        {
            if (onEditBackground)
                onEditBackground();
        }
        else
        {
            EditColor(item.value);
        }
        break;
    case ItemKind::Palette:
        (button == MouseButton::Left ? m_settings->primaryColor : m_settings->secondaryColor) = kPalette[item.value];
        NotifySettingsChanged();
        break;
    case ItemKind::EditColor:
        EditColor(0);
        break;
    }
}

void CToolPanel::EditColor(int slot)
{
    COLORREF& color = slot == 0 ? m_settings->primaryColor : m_settings->secondaryColor;
    CColorDialog dialog(color, CC_FULLOPEN | CC_RGBINIT, this);
    dialog.m_cc.lpCustColors = g_customColors;
    if (dialog.DoModal() == IDOK)
    {
        color = dialog.GetColor();
        NotifySettingsChanged();
    }
}

void CToolPanel::NotifySettingsChanged()
{
    Invalidate(FALSE);
    if (onSettingsChanged)
        onSettingsChanged();
}

void CToolPanel::OnMouseMove(UINT /*nFlags*/, CPoint point)
{
    if (!m_trackingLeave)
    {
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, m_hWnd, 0 };
        m_trackingLeave = ::TrackMouseEvent(&tme) != FALSE;
    }

    const int index = HitTest(point);
    if (index != m_hoverIndex)
    {
        m_hoverIndex = index;
        Invalidate(FALSE);
    }
}

void CToolPanel::OnMouseLeave()
{
    m_trackingLeave = false;
    if (m_hoverIndex != -1)
    {
        m_hoverIndex = -1;
        Invalidate(FALSE);
    }
}

BOOL CToolPanel::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE;
}

void CToolPanel::OnPaint()
{
    CPaintDC paintDC(this);
    CRect client;
    GetClientRect(&client);
    if (client.IsRectEmpty())
        return;
    if (m_items.empty())
        Layout();

    CDC dc;
    dc.CreateCompatibleDC(&paintDC);
    CBitmap buffer;
    buffer.CreateCompatibleBitmap(&paintDC, client.Width(), client.Height());
    CBitmap* oldBitmap = dc.SelectObject(&buffer);
    CFont* oldFont = dc.SelectObject(&m_font);
    dc.SetBkMode(TRANSPARENT);

    dc.FillSolidRect(client, kBackground);
    dc.FillSolidRect(client.left, client.bottom - 1, client.Width(), 1, kSeparator);

    // 그룹 이름과 그룹 사이 구분선
    const int captionHeight = Scale(kCaptionHeight);
    dc.SetTextColor(kCaptionText);
    for (const Group& group : m_groups)
    {
        CRect caption(group.rect.left, group.rect.bottom - captionHeight, group.rect.right, group.rect.bottom);
        dc.DrawText(group.caption, caption, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        const int sepX = group.rect.right + Scale(kGroupGap) / 2;
        dc.FillSolidRect(sepX, group.rect.top, 1, group.rect.Height(), kSeparator);
    }

    if (m_settings != nullptr)
    {
        for (size_t i = 0; i < m_items.size(); ++i)
            DrawItem(dc, m_items[i], static_cast<int>(i) == m_hoverIndex);
    }

    paintDC.BitBlt(0, 0, client.Width(), client.Height(), &dc, 0, 0, SRCCOPY);
    dc.SelectObject(oldFont);
    dc.SelectObject(oldBitmap);
}

void CToolPanel::DrawButtonFrame(CDC& dc, const CRect& rect, bool selected, bool hover) const
{
    if (selected)
    {
        dc.FillSolidRect(rect, kSelectedFill);
        CBrush border(kSelectedBorder);
        dc.FrameRect(rect, &border);
    }
    else if (hover)
    {
        dc.FillSolidRect(rect, kHoverFill);
    }
}

void CToolPanel::DrawItem(CDC& dc, const Item& item, bool hover) const
{
    CRect rect = item.rect;
    dc.SetTextColor(kText);

    switch (item.kind)
    {
    case ItemKind::Tool:
    {
        const ToolId id = static_cast<ToolId>(item.value);
        DrawButtonFrame(dc, rect, id == m_currentTool, hover);
        dc.DrawText(ToolName(id), rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        break;
    }
    case ItemKind::Width:
    {
        DrawButtonFrame(dc, rect, item.value == m_settings->lineWidth, hover);
        CRect label = rect;
        label.right = label.left + rect.Width() / 2;
        CString text;
        text.Format(L"%dpx", item.value);
        dc.DrawText(text, label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        const int thickness = Scale(item.value);
        const int lineLeft = label.right;
        const int lineRight = rect.right - Scale(6);
        dc.FillSolidRect(lineLeft, rect.CenterPoint().y - thickness / 2, lineRight - lineLeft, (std::max)(1, thickness), kText);
        break;
    }
    case ItemKind::ColorSlot:
    {
        DrawButtonFrame(dc, rect, false, hover);
        const int swatch = Scale(26);
        CRect sw(rect.CenterPoint().x - swatch / 2, rect.top + Scale(4), 0, 0);
        sw.right = sw.left + swatch;
        sw.bottom = sw.top + swatch;
        if (item.value == kSlotBackground && m_background.transparent)
        {
            // 투명 배경은 캔버스와 같은 격자 무늬로 보여 준다.
            const int cell = swatch / 4;
            for (int cy = 0; cy < 4; ++cy)
                for (int cx = 0; cx < 4; ++cx)
                    dc.FillSolidRect(sw.left + cx * cell, sw.top + cy * cell,
                                     cx == 3 ? swatch - 3 * cell : cell, cy == 3 ? swatch - 3 * cell : cell,
                                     ((cx + cy) & 1) ? RGB(217, 217, 217) : RGB(255, 255, 255));
        }
        else
        {
            const COLORREF color = item.value == 0 ? m_settings->primaryColor
                                 : item.value == 1 ? m_settings->secondaryColor
                                 : m_background.color;
            dc.FillSolidRect(sw, color);
        }
        CBrush border(kSwatchBorder);
        dc.FrameRect(sw, &border);

        static const wchar_t* const kSlotNames[] = { L"색 1", L"색 2", L"배경" };
        CRect label(rect.left, sw.bottom, rect.right, rect.bottom);
        dc.DrawText(kSlotNames[item.value], label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        break;
    }
    case ItemKind::Palette:
    {
        dc.FillSolidRect(rect, kPalette[item.value]);
        CBrush border(hover ? kSelectedBorder : kSwatchBorder);
        dc.FrameRect(rect, &border);
        break;
    }
    case ItemKind::EditColor:
    {
        DrawButtonFrame(dc, rect, false, hover);
        // 색상환 대신 무지개 띠로 "색 편집"을 표시한다.
        static const COLORREF kRainbow[] = { RGB(237, 28, 36), RGB(255, 201, 14), RGB(34, 177, 76),
                                             RGB(0, 162, 232), RGB(63, 72, 204), RGB(163, 73, 164) };
        const int band = Scale(4);
        const int barWidth = Scale(30);
        const int left = rect.CenterPoint().x - barWidth / 2;
        for (int i = 0; i < 6; ++i)
            dc.FillSolidRect(left + i * barWidth / 6, rect.top + Scale(6), barWidth / 6 + 1, band * 4, kRainbow[i]);

        CRect label(rect.left, rect.top + Scale(6) + band * 4, rect.right, rect.bottom);
        dc.DrawText(L"색 편집", label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        break;
    }
    }
}
