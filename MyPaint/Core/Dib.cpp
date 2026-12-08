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

COLORREF CDib::GetPixel(int x, int y) const
{
    if (!IsValid() || x < 0 || y < 0 || x >= m_width || y >= m_height)
        return CLR_INVALID;

    const uint8_t* p = Bits() + static_cast<size_t>(y) * Stride() + static_cast<size_t>(x) * 4;
    return RGB(p[2], p[1], p[0]);
}
