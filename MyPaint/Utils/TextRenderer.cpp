#include "pch.h"
#include "Utils/TextRenderer.h"
#include "Core/Dib.h"

namespace
{
    constexpr UINT kFormat = DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX | DT_EXPANDTABS;

    // 회색조 안티앨리어싱 (ClearType은 색 번짐이 생겨 투명도로 쓸 수 없다)
    LOGFONT GrayscaleFont(const LOGFONT& font)
    {
        LOGFONT lf = font;
        lf.lfQuality = ANTIALIASED_QUALITY;
        return lf;
    }

    int MeasureWith(HDC dc, int width, const CString& text)
    {
        // 마지막 줄이 비어 있으면(줄 바꿈으로 끝나면) DT_CALCRECT가 세지 않으므로 공백을 붙여 잰다.
        CString measured = text;
        if (measured.IsEmpty() || measured.Right(1) == L"\n")
            measured += L" ";
        CRect rect(0, 0, (std::max)(1, width), 0);
        ::DrawTextW(dc, measured, measured.GetLength(), &rect, kFormat | DT_CALCRECT);
        return rect.Height();
    }
}

namespace TextRenderer
{
    int MeasureHeight(int width, const CString& text, const LOGFONT& font)
    {
        const LOGFONT lf = GrayscaleFont(font);
        CFont f;
        f.CreateFontIndirect(&lf);
        HDC dc = ::CreateCompatibleDC(nullptr);
        HGDIOBJ old = ::SelectObject(dc, f.GetSafeHandle());
        const int height = MeasureWith(dc, width, text);
        ::SelectObject(dc, old);
        ::DeleteDC(dc);
        return height;
    }

    CRect Render(CDib& canvas, const CRect& box, const CString& text, const LOGFONT& font, COLORREF color)
    {
        if (text.IsEmpty() || box.Width() <= 0)
            return CRect();

        const LOGFONT lf = GrayscaleFont(font);
        CFont f;
        f.CreateFontIndirect(&lf);

        // 1) 검은 판(0 = 불투명 검정)에 흰 글자를 그려 덮는 정도를 얻는다.
        const int height = (std::max)(box.Height(), MeasureHeight(box.Width(), text, font));
        CDib mask;
        if (!mask.Create(box.Width(), height, 0))
            return CRect();
        HDC dc = mask.GetDC();
        HGDIOBJ oldFont = ::SelectObject(dc, f.GetSafeHandle());
        ::SetTextColor(dc, RGB(255, 255, 255));
        ::SetBkMode(dc, TRANSPARENT);
        CRect local(0, 0, box.Width(), height);
        ::DrawTextW(dc, text, text.GetLength(), &local, kFormat);
        ::SelectObject(dc, oldFont);

        // 2) 덮는 정도를 투명도로 바꿔 글자 색을 캔버스에 합성한다.
        const uint32_t rgb = Pixel::FromColor(color);
        const auto* coverage = reinterpret_cast<const uint32_t*>(mask.Bits());
        auto* pixels = reinterpret_cast<uint32_t*>(canvas.Bits());
        CRect area(box.left, box.top, box.right, box.top + height);
        CRect clipped;
        if (!clipped.IntersectRect(&area, canvas.Bounds()))
            return CRect();

        CRect changed;
        for (int y = clipped.top; y < clipped.bottom; ++y)
        {
            const uint32_t* in = coverage + static_cast<size_t>(y - box.top) * box.Width();
            uint32_t* out = pixels + static_cast<size_t>(y) * canvas.Width();
            for (int x = clipped.left; x < clipped.right; ++x)
            {
                const uint32_t cover = (in[x - box.left] >> 8) & 0xFF; // 회색이므로 G 채널만 본다
                if (cover == 0)
                    continue;
                out[x] = Pixel::Composite(((255 - cover) << 24) | rgb, out[x]);
                changed.UnionRect(&changed, CRect(x, y, x + 1, y + 1));
            }
        }
        return changed;
    }
}
