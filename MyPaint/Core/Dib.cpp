#include "pch.h"
#include "Core/Dib.h"

CDib::~CDib()
{
    Destroy();
}

bool CDib::Create(int width, int height, COLORREF fill)
{
    if (width <= 0 || height <= 0 || static_cast<long long>(width) * height > kMaxPixels)
        return false;

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = width;
    bi.bmiHeader.biHeight = -height; // 음수: top-down (첫 행이 맨 위)
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP hBitmap = ::CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (hBitmap == nullptr)
        return false;

    HDC hDC = ::CreateCompatibleDC(nullptr);
    if (hDC == nullptr)
    {
        ::DeleteObject(hBitmap);
        return false;
    }

    Destroy();
    m_hBitmap = hBitmap;
    m_hDC = hDC;
    m_hOldBitmap = ::SelectObject(m_hDC, m_hBitmap);
    m_bits = static_cast<uint8_t*>(bits);
    m_width = width;
    m_height = height;

    Fill(fill);
    return true;
}

void CDib::Destroy()
{
    if (m_hDC != nullptr)
    {
        ::SelectObject(m_hDC, m_hOldBitmap);
        ::DeleteDC(m_hDC);
    }
    if (m_hBitmap != nullptr)
        ::DeleteObject(m_hBitmap);

    m_hBitmap = nullptr;
    m_hDC = nullptr;
    m_hOldBitmap = nullptr;
    m_bits = nullptr;
    m_width = 0;
    m_height = 0;
}

void CDib::Swap(CDib& other) noexcept
{
    std::swap(m_hBitmap, other.m_hBitmap);
    std::swap(m_hDC, other.m_hDC);
    std::swap(m_hOldBitmap, other.m_hOldBitmap);
    std::swap(m_bits, other.m_bits);
    std::swap(m_width, other.m_width);
    std::swap(m_height, other.m_height);
}

uint8_t* CDib::Bits()
{
    ::GdiFlush();
    return m_bits;
}

const uint8_t* CDib::Bits() const
{
    ::GdiFlush();
    return m_bits;
}

void CDib::Fill(COLORREF color)
{
    if (!IsValid())
        return;

    const uint32_t pixel = 0xFF000000u
        | (static_cast<uint32_t>(GetRValue(color)) << 16)
        | (static_cast<uint32_t>(GetGValue(color)) << 8)
        | static_cast<uint32_t>(GetBValue(color));

    auto* p = reinterpret_cast<uint32_t*>(Bits());
    std::fill_n(p, static_cast<size_t>(m_width) * m_height, pixel);
}

bool CDib::CopyFrom(const CDib& source)
{
    if (!source.IsValid())
    {
        Destroy();
        return true;
    }

    CDib copy;
    if (!copy.Create(source.Width(), source.Height(), RGB(0, 0, 0)))
        return false;
    memcpy(copy.Bits(), source.Bits(), static_cast<size_t>(source.Stride()) * source.Height());
    Swap(copy);
    return true;
}

std::vector<uint32_t> CDib::ReadRegion(const CRect& rect) const
{
    ASSERT(Bounds() == (Bounds() | rect));
    std::vector<uint32_t> pixels(static_cast<size_t>(rect.Width()) * rect.Height());

    const uint8_t* base = Bits();
    for (int y = 0; y < rect.Height(); ++y)
    {
        const uint8_t* src = base + static_cast<size_t>(rect.top + y) * Stride() + static_cast<size_t>(rect.left) * 4;
        memcpy(&pixels[static_cast<size_t>(y) * rect.Width()], src, static_cast<size_t>(rect.Width()) * 4);
    }
    return pixels;
}

void CDib::WriteRegion(const CRect& rect, const std::vector<uint32_t>& pixels)
{
    ASSERT(Bounds() == (Bounds() | rect));
    ASSERT(pixels.size() == static_cast<size_t>(rect.Width()) * rect.Height());

    uint8_t* base = Bits();
    for (int y = 0; y < rect.Height(); ++y)
    {
        uint8_t* dst = base + static_cast<size_t>(rect.top + y) * Stride() + static_cast<size_t>(rect.left) * 4;
        memcpy(dst, &pixels[static_cast<size_t>(y) * rect.Width()], static_cast<size_t>(rect.Width()) * 4);
    }
}

void CDib::CopyRegionFrom(const CDib& source, const CRect& rect)
{
    ASSERT(source.Size() == Size());
    ASSERT(Bounds() == (Bounds() | rect));

    const uint8_t* srcBase = source.Bits();
    uint8_t* dstBase = Bits();
    const size_t offset = static_cast<size_t>(rect.left) * 4;
    for (int y = rect.top; y < rect.bottom; ++y)
    {
        memcpy(dstBase + static_cast<size_t>(y) * Stride() + offset,
               srcBase + static_cast<size_t>(y) * Stride() + offset,
               static_cast<size_t>(rect.Width()) * 4);
    }
}

COLORREF CDib::GetPixel(int x, int y) const
{
    if (!IsValid() || x < 0 || y < 0 || x >= m_width || y >= m_height)
        return CLR_INVALID;

    const uint8_t* p = Bits() + static_cast<size_t>(y) * Stride() + static_cast<size_t>(x) * 4;
    return RGB(p[2], p[1], p[0]);
}
