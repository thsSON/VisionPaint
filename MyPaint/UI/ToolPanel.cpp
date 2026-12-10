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
    constexpr int kIconButtonWidth = 30;
    constexpr int kIconSize = 16;          // 아이콘 그림 크기 (16×16 격자로 설계)
    constexpr int kWidthButtonWidth = 64;
    constexpr int kColorSlotWidth = 44;
    constexpr int kPaletteCell = 22;
    constexpr int kEditColorWidth = 58;
    constexpr int kSlotBackground = 2;

    constexpr ToolId kDrawingTools[] = { ToolId::Pencil, ToolId::Brush, ToolId::Eraser, ToolId::Fill,
                                         ToolId::Picker, ToolId::Select, ToolId::Text };
    constexpr ToolId kShapeTools[] = { ToolId::Line, ToolId::Rectangle, ToolId::Ellipse, ToolId::RoundRect,
                                       ToolId::Triangle, ToolId::RightTriangle, ToolId::Diamond, ToolId::Arrow };
    constexpr int kShapeStyles[] = { static_cast<int>(ShapeStyle::Outline), static_cast<int>(ShapeStyle::Fill),
                                     static_cast<int>(ShapeStyle::OutlineFill) };
    // 두께 목록. 큰 이미지에서도 쓸 수 있게 32px까지. 지우개는 이 값의 3배(최소 4px)다.
    constexpr int kLineWidths[] = { 1, 2, 3, 5, 8, 12, 16, 24, 32 };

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
    ON_WM_CREATE()
    // 도구 id(1부터)가 idFrom으로 오므로 범위로 받는다. (ON_NOTIFY_EX는 id가 정확히 같을 때만 불린다)
    ON_NOTIFY_EX_RANGE(TTN_NEEDTEXTW, 0, 0xFFFF, &CToolPanel::OnToolTipText)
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

int CToolPanel::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CWnd::OnCreate(lpCreateStruct) == -1)
        return -1;
    if (m_toolTip.Create(this, TTS_ALWAYSTIP | TTS_NOPREFIX))
        m_toolTip.Activate(TRUE);
    return 0;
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
    const int toolsLeft = x;
    addGrid(ItemKind::Tool, drawing, _countof(drawing), 4, kIconButtonWidth, L"도구");
    {
        // 도구 격자의 마지막 칸: 글꼴 (텍스트 도구용)
        const int bw = Scale(kIconButtonWidth);
        const int left = toolsLeft + 3 * (bw + gap);
        m_items.push_back(Item{ ItemKind::Font, 0, CRect(left, top + row + gap, left + bw, top + row * 2 + gap) });
    }

    int shapes[_countof(kShapeTools)];
    for (int i = 0; i < _countof(kShapeTools); ++i)
        shapes[i] = static_cast<int>(kShapeTools[i]);
    addGrid(ItemKind::ShapeIcon, shapes, _countof(shapes), 4, kIconButtonWidth, L"도형");
    addGrid(ItemKind::Style, kShapeStyles, _countof(kShapeStyles), 2, kIconButtonWidth, L"스타일");

    {
        // 두께: 버튼 하나에 지금 두께를 보여 주고, 누르면 목록이 펼쳐진다.
        const int bw = Scale(kWidthButtonWidth);
        m_items.push_back(Item{ ItemKind::Width, 0, CRect(x, top, x + bw, top + contentHeight) });
        m_groups.push_back(Group{ CRect(x, top, x + bw, top + groupHeight), L"두께" });
        x += bw + Scale(kGroupGap);
    }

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

    UpdateToolTips();
}

void CToolPanel::UpdateToolTips()
{
    if (m_toolTip.GetSafeHwnd() == nullptr)
        return;

    // 배치가 바뀔 때마다(DPI 변경 포함) 버튼 영역을 다시 등록한다. 글자는 보여 줄 때 물어본다(TTN_NEEDTEXT).
    for (UINT_PTR id = 1; id <= m_toolTipCount; ++id)
        m_toolTip.DelTool(this, id);
    m_toolTipCount = m_items.size();
    for (size_t i = 0; i < m_items.size(); ++i)
    {
        const ItemKind kind = m_items[i].kind;
        if (kind != ItemKind::Tool && kind != ItemKind::ShapeIcon && kind != ItemKind::Style && kind != ItemKind::Font
            && kind != ItemKind::Width)
            continue;

        // CToolTipCtrl::AddTool(pWnd, text, rect, id)는 uFlags를 0으로 채워(FillInToolInfo) TTF_SUBCLASS가 빠진다.
        // 그러면 툴팁이 패널의 마우스 움직임을 받지 못해 뜨지 않으므로 TOOLINFO를 직접 채운다.
        TOOLINFO ti{};
        ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_SUBCLASS;
        ti.hwnd = m_hWnd;
        ti.uId = static_cast<UINT_PTR>(i + 1);
        ti.rect = m_items[i].rect;
        ti.lpszText = LPSTR_TEXTCALLBACK;
        m_toolTip.SendMessage(TTM_ADDTOOL, 0, reinterpret_cast<LPARAM>(&ti));
    }
}

BOOL CToolPanel::OnToolTipText(UINT /*id*/, NMHDR* pNMHDR, LRESULT* pResult)
{
    auto* info = reinterpret_cast<NMTTDISPINFOW*>(pNMHDR);
    const size_t index = static_cast<size_t>(pNMHDR->idFrom) - 1;
    if ((info->uFlags & TTF_IDISHWND) != 0 || index >= m_items.size())
        return FALSE;
    m_toolTipText = HoverText(m_items[index]);
    info->lpszText = const_cast<LPWSTR>(m_toolTipText.GetString());
    *pResult = 0;
    return TRUE;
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
    case ItemKind::ShapeIcon:
        if (onToolSelected)
            onToolSelected(static_cast<ToolId>(item.value));
        break;
    case ItemKind::Style:
        m_settings->shapeStyle = static_cast<ShapeStyle>(item.value);
        NotifySettingsChanged();
        break;
    case ItemKind::Font:
        EditFont();
        break;
    case ItemKind::Width:
        ChooseLineWidth(item);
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

void CToolPanel::ChooseLineWidth(const Item& item)
{
    CMenu menu;
    if (!menu.CreatePopupMenu())
        return;
    for (int i = 0; i < _countof(kLineWidths); ++i)
    {
        CString text;
        text.Format(L"%dpx", kLineWidths[i]);
        menu.AppendMenu(MF_STRING | (kLineWidths[i] == m_settings->lineWidth ? MF_CHECKED : 0), i + 1, text);
    }

    CPoint pt(item.rect.left, item.rect.bottom);
    ClientToScreen(&pt);
    const int chosen = static_cast<int>(menu.TrackPopupMenu(TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_NONOTIFY,
                                                            pt.x, pt.y, this));
    if (chosen == 0)
    {
        // 목록 바깥을 눌러 닫으면 그 클릭(WM_LBUTTONDOWN)은 큐에 남아 다음에 처리된다.
        // 그 클릭이 두께 버튼 위였다면 목록을 다시 여는 대신 "닫기"로 끝나도록 버린다.
        // 다른 곳을 누른 클릭은 그대로 두어 원래대로 동작하게 한다. (Esc로 닫으면 남는 클릭이 없다)
        MSG msg;
        if (::PeekMessage(&msg, m_hWnd, WM_LBUTTONDOWN, WM_LBUTTONDOWN, PM_NOREMOVE)
            && item.rect.PtInRect(CPoint(GET_X_LPARAM(msg.lParam), GET_Y_LPARAM(msg.lParam))))
            ::PeekMessage(&msg, m_hWnd, WM_LBUTTONDOWN, WM_LBUTTONDOWN, PM_REMOVE);
        return;
    }
    if (chosen <= _countof(kLineWidths))
    {
        m_settings->lineWidth = kLineWidths[chosen - 1];
        NotifySettingsChanged();
    }
}

void CToolPanel::EditFont()
{
    // 설정의 글꼴 높이는 캔버스 픽셀(96 DPI 기준)이고, 글꼴 대화 상자는 화면 DPI 기준이므로 바꿔서 넘긴다.
    HDC screen = ::GetDC(nullptr);
    const int dpi = ::GetDeviceCaps(screen, LOGPIXELSY);
    ::ReleaseDC(nullptr, screen);

    LOGFONT lf = m_settings->font;
    lf.lfHeight = ::MulDiv(lf.lfHeight, dpi, 96);
    CFontDialog dialog(&lf, CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT, nullptr, this);
    if (dialog.DoModal() != IDOK)
        return;

    LOGFONT chosen{};
    dialog.GetCurrentFont(&chosen);
    chosen.lfHeight = -::MulDiv(dialog.GetSize(), 96, 720); // GetSize: 1/10 포인트
    m_settings->font = chosen;
    NotifySettingsChanged();
}

CString CToolPanel::HoverText(const Item& item) const
{
    CString text;
    switch (item.kind)
    {
    case ItemKind::Tool:
    case ItemKind::ShapeIcon:
        text = ToolName(static_cast<ToolId>(item.value));
        break;
    case ItemKind::Width:
        if (m_settings != nullptr)
            text.Format(L"선 두께: %dpx (지우개 %dpx)", m_settings->lineWidth, m_settings->EraserSize());
        break;
    case ItemKind::Style:
    {
        static const wchar_t* const kNames[] = { L"윤곽선만 (색 1)", L"채움만 (색 2)", L"윤곽선 (색 1) + 채움 (색 2)" };
        text = kNames[item.value];
        break;
    }
    case ItemKind::Font:
        if (m_settings != nullptr)
            text.Format(L"글꼴: %s, %dpx", m_settings->font.lfFaceName, -m_settings->font.lfHeight);
        break;
    default:
        break;
    }
    return text;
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
        if (onHoverText)
            onHoverText(index >= 0 ? HoverText(m_items[static_cast<size_t>(index)]) : CString());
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
        DrawToolGlyph(dc, id, rect);
        break;
    }
    case ItemKind::ShapeIcon:
    {
        const ToolId id = static_cast<ToolId>(item.value);
        DrawButtonFrame(dc, rect, id == m_currentTool, hover);
        DrawShapeGlyph(dc, id, rect);
        break;
    }
    case ItemKind::Style:
    {
        const ShapeStyle style = static_cast<ShapeStyle>(item.value);
        DrawButtonFrame(dc, rect, style == m_settings->shapeStyle, hover);
        DrawStyleGlyph(dc, style, rect);
        break;
    }
    case ItemKind::Font:
        DrawButtonFrame(dc, rect, false, hover);
        dc.DrawText(L"가", rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE); // 글꼴 (툴팁에 글꼴 이름과 크기)
        break;
    case ItemKind::Width:
    {
        // 위: 지금 두께의 선 (칸 높이를 넘지 않게), 아래: "8px ▾"
        DrawButtonFrame(dc, rect, false, hover);
        const int pad = Scale(6);
        const int lineArea = rect.Height() / 2;
        const int thickness = (std::max)(1, (std::min)(Scale(m_settings->lineWidth), lineArea - Scale(4)));
        const int lineY = rect.top + pad / 2 + lineArea / 2 - thickness / 2;
        dc.FillSolidRect(rect.left + pad, lineY, rect.Width() - pad * 2, thickness, kText);

        CString text;
        text.Format(L"%dpx \x25BE", m_settings->lineWidth);
        CRect label(rect.left, rect.top + lineArea, rect.right, rect.bottom);
        dc.DrawText(text, label, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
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

void CToolPanel::DrawToolGlyph(CDC& dc, ToolId tool, const CRect& rect) const
{
    // 16×16 격자로 설계한 아이콘을 DPI 배율에 맞춰 버튼 가운데에 그린다.
    const int size = Scale(kIconSize);
    const int ox = rect.CenterPoint().x - size / 2;
    const int oy = rect.CenterPoint().y - size / 2;
    auto P = [&](int x, int y) { return CPoint(ox + ::MulDiv(x, size, 16), oy + ::MulDiv(y, size, 16)); };
    const int stroke = (std::max)(1, Scale(1));

    CPen outline(PS_SOLID, stroke, kText);
    CPen* oldPen = dc.SelectObject(&outline);
    CGdiObject* oldBrush = dc.SelectStockObject(NULL_BRUSH);
    auto polygon = [&](std::initializer_list<CPoint> points, COLORREF fill) {
        CBrush brush(fill);
        CBrush* previous = dc.SelectObject(&brush);
        std::vector<CPoint> pts(points);
        dc.Polygon(pts.data(), static_cast<int>(pts.size()));
        dc.SelectObject(previous);
    };
    auto line = [&](CPoint from, CPoint to, int width, COLORREF color) {
        LOGBRUSH lb{ BS_SOLID, color, 0 };
        CPen pen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND, width, &lb);
        CPen* previous = dc.SelectObject(&pen);
        dc.MoveTo(from);
        dc.LineTo(to);
        dc.SelectObject(previous);
    };

    switch (tool)
    {
    case ToolId::Pencil: // 비스듬한 연필: 지우개 머리, 노란 몸통, 깎은 끝
        polygon({ P(11, 2), P(12, 1), P(15, 4), P(14, 5) }, RGB(255, 174, 201));
        polygon({ P(4, 9), P(11, 2), P(14, 5), P(7, 12) }, RGB(255, 201, 14));
        polygon({ P(4, 9), P(7, 12), P(1, 15) }, RGB(239, 228, 176));
        break;
    case ToolId::Brush: // 붓: 나무 손잡이 + 부드러운 털 끝
        line(P(14, 2), P(8, 8), (std::max)(2, Scale(3)), RGB(185, 122, 87));
        polygon({ P(7, 7), P(9, 9), P(6, 13), P(2, 15), P(3, 11) }, RGB(63, 72, 204));
        break;
    case ToolId::Eraser: // 비스듬한 지우개: 분홍 부분 + 흰 부분, 바닥선
        polygon({ P(1, 10), P(8, 3), P(14, 9), P(7, 16) }, RGB(255, 255, 255));
        polygon({ P(1, 10), P(4, 7), P(10, 13), P(7, 16) }, RGB(255, 174, 201));
        break;
    case ToolId::Fill: // 기울어진 페인트 통 + 떨어지는 방울
        polygon({ P(2, 8), P(8, 2), P(14, 8), P(8, 14) }, RGB(255, 255, 255));
        polygon({ P(2, 8), P(14, 8), P(8, 14) }, RGB(0, 162, 232));
        polygon({ P(14, 10), P(16, 14), P(14, 16), P(12, 14) }, RGB(0, 162, 232));
        break;
    case ToolId::Picker: // 스포이트: 고무 머리 + 유리관 + 끝
        line(P(3, 13), P(10, 6), (std::max)(2, Scale(3)), kText);
        line(P(3, 13), P(10, 6), (std::max)(1, Scale(1)), RGB(153, 217, 234));
        polygon({ P(9, 4), P(12, 1), P(15, 4), P(12, 7) }, kText);
        line(P(1, 15), P(3, 13), stroke, kText);
        break;
    case ToolId::Select: // 점선 사각형
    {
        CPen dotted(PS_DOT, 1, kText);
        dc.SelectObject(&dotted);
        dc.SetBkMode(OPAQUE);
        dc.SetBkColor(RGB(255, 255, 255));
        dc.Rectangle(CRect(P(1, 3), P(16, 14)));
        dc.SetBkMode(TRANSPARENT);
        dc.SelectObject(&outline);
        break;
    }
    case ToolId::Text: // 글자 A
        line(P(3, 15), P(8, 1), (std::max)(2, Scale(2)), kText);
        line(P(8, 1), P(13, 15), (std::max)(2, Scale(2)), kText);
        line(P(5, 10), P(11, 10), (std::max)(2, Scale(2)), kText);
        break;
    default:
        break;
    }
    dc.SelectObject(oldBrush);
    dc.SelectObject(oldPen);
}

void CToolPanel::DrawShapeGlyph(CDC& dc, ToolId tool, const CRect& rect) const
{
    // 아이콘 크기의 도형을 1px 선으로 그린다.
    const int inset = Scale(7);
    CRect r(rect.left + inset, rect.top + Scale(6), rect.right - inset, rect.bottom - Scale(6));
    const int cx = r.CenterPoint().x;
    const int cy = r.CenterPoint().y;
    CPen pen(PS_SOLID, 1, kText);
    CPen* oldPen = dc.SelectObject(&pen);
    CGdiObject* oldBrush = dc.SelectStockObject(NULL_BRUSH);
    switch (tool)
    {
    case ToolId::Line:
        dc.MoveTo(r.left, r.bottom);
        dc.LineTo(r.right, r.top);
        break;
    case ToolId::Rectangle:
        dc.Rectangle(r);
        break;
    case ToolId::Ellipse:
        dc.Ellipse(r);
        break;
    case ToolId::RoundRect:
        dc.RoundRect(r, CPoint(Scale(6), Scale(6)));
        break;
    case ToolId::Triangle:
    {
        const POINT p[] = { { cx, r.top }, { r.right, r.bottom }, { r.left, r.bottom } };
        dc.Polygon(p, 3);
        break;
    }
    case ToolId::RightTriangle:
    {
        const POINT p[] = { { r.left, r.top }, { r.right, r.bottom }, { r.left, r.bottom } };
        dc.Polygon(p, 3);
        break;
    }
    case ToolId::Diamond:
    {
        const POINT p[] = { { cx, r.top }, { r.right, cy }, { cx, r.bottom }, { r.left, cy } };
        dc.Polygon(p, 4);
        break;
    }
    case ToolId::Arrow:
    {
        const int q = r.Height() / 4;
        const int neck = r.right - r.Height() / 2 - 1;
        const POINT p[] = { { r.left, r.top + q }, { neck, r.top + q }, { neck, r.top }, { r.right, cy },
                            { neck, r.bottom }, { neck, r.bottom - q }, { r.left, r.bottom - q } };
        dc.Polygon(p, 7);
        break;
    }
    default:
        break;
    }
    dc.SelectObject(oldBrush);
    dc.SelectObject(oldPen);
}

void CToolPanel::DrawStyleGlyph(CDC& dc, ShapeStyle style, const CRect& rect) const
{
    const int inset = Scale(7);
    const CRect r(rect.left + inset, rect.top + Scale(6), rect.right - inset, rect.bottom - Scale(6));
    if (style != ShapeStyle::Outline)
        dc.FillSolidRect(r, RGB(150, 190, 230)); // 채움
    if (style != ShapeStyle::Fill)
    {
        CBrush border(kText);
        dc.FrameRect(r, &border); // 윤곽선
    }
}
