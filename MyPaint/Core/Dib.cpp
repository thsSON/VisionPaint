#include "pch.h"
#include "Core/Dib.h"

CDib::~CDib()
{
    Destroy();
}

bool CDib::Create(int width, int height, uint32_t fill)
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

    if (fill != 0)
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

void CDib::Fill(uint32_t pixel)
{
    if (!IsValid())
        return;

    auto* p = reinterpret_cast<uint32_t*>(Bits());
    std::fill_n(p, static_cast<size_t>(m_width) * m_height, pixel);
}

void CDib::FillRect(const CRect& rect, uint32_t pixel)
{
    CRect r;
    if (!IsValid() || !r.IntersectRect(&rect, Bounds()))
        return;

    auto* base = reinterpret_cast<uint32_t*>(Bits());
    for (int y = r.top; y < r.bottom; ++y)
        std::fill_n(base + static_cast<size_t>(y) * m_width + r.left, r.Width(), pixel);
}

bool CDib::CopyFrom(const CDib& source)
{
    if (!source.IsValid())
    {
        Destroy();
        return true;
    }

    CDib copy;
    if (!copy.Create(source.Width(), source.Height(), 0))
        return false;
    memcpy(copy.Bits(), source.Bits(), static_cast<size_t>(source.Stride()) * source.Height());
    Swap(copy);
    return true;
}

bool CDib::Assign(int width, int height, const uint32_t* pixels)
{
    if (width != m_width || height != m_height || !IsValid())
    {
        CDib resized;
        if (!resized.Create(width, height, 0))
            return false;
        Swap(resized);
    }
    memcpy(Bits(), pixels, static_cast<size_t>(Stride()) * m_height);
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

uint32_t CDib::PixelAt(int x, int y) const
{
    if (!IsValid() || x < 0 || y < 0 || x >= m_width || y >= m_height)
        return Pixel::kTransparent;

    return reinterpret_cast<const uint32_t*>(Bits())[static_cast<size_t>(y) * m_width + x];
}
