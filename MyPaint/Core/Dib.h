#pragma once

#include "ImageProc/ImageView.h"

// 픽셀 값(uint32_t, 메모리 순서 B, G, R, T).
// 맨 위 바이트 T는 알파가 아니라 "투명도"다: 0 = 불투명, 255 = 완전 투명.
// GDI는 32bpp DIB에 그릴 때 맨 위 바이트를 0으로 쓰므로, 연필·도형·글자처럼 GDI로 그린 픽셀은
// 따로 처리하지 않아도 불투명이 된다. (알파를 그대로 쓰면 GDI로 그린 픽셀이 모두 투명해진다.)
namespace Pixel
{
    // 완전히 투명한 픽셀은 RGB를 0으로 맞춘 이 값 하나로 쓴다. (채우기에서 같은 색으로 비교하기 위해)
    constexpr uint32_t kTransparent = 0xFF000000u;

    inline uint32_t FromColor(COLORREF c)
    {
        return (static_cast<uint32_t>(GetRValue(c)) << 16) | (static_cast<uint32_t>(GetGValue(c)) << 8)
            | static_cast<uint32_t>(GetBValue(c));
    }

    inline COLORREF ToColor(uint32_t p)
    {
        return RGB((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF);
    }

    inline uint8_t Transparency(uint32_t p) { return static_cast<uint8_t>(p >> 24); }

    // 픽셀을 불투명한 배경색(0x00RRGGBB) 위에 합성한 불투명 픽셀.
    inline uint32_t Over(uint32_t p, uint32_t background)
    {
        const uint32_t t = p >> 24;
        if (t == 0)
            return p;
        if (t == 255)
            return background & 0x00FFFFFFu;
        const uint32_t o = 255 - t;
        auto mix = [&](int shift) {
            return (((p >> shift) & 0xFF) * o + ((background >> shift) & 0xFF) * t + 127) / 255 << shift;
        };
        return mix(16) | mix(8) | mix(0);
    }

    // top을 bottom 위에 겹친 결과. 둘 다 투명도를 가질 수 있다. (선택 영역 내려놓기, 붙여넣기)
    inline uint32_t Composite(uint32_t top, uint32_t bottom)
    {
        const uint32_t ta = top >> 24;
        if (ta == 0)
            return top;
        if (ta == 255)
            return bottom;
        const uint32_t tb = bottom >> 24;
        if (tb == 0)
            return Over(top, bottom);

        // 불투명도 oa, ob로 계산: o = oa + ob × (1 - oa)
        const uint32_t oa = 255 - ta;
        const uint32_t obPart = ((255 - tb) * ta + 127) / 255; // ob × (1 - oa)
        const uint32_t o = oa + obPart;
        if (o == 0)
            return kTransparent;
        auto mix = [&](int shift) {
            return ((((top >> shift) & 0xFF) * oa + ((bottom >> shift) & 0xFF) * obPart + o / 2) / o) << shift;
        };
        return ((255 - o) << 24) | mix(16) | mix(8) | mix(0);
    }
}

// 32bpp top-down DIB Section 래퍼.
// - 픽셀 메모리에 직접 접근할 수 있고(Bits), 동시에 GDI로 그릴 수 있다(GetDC).
// - 픽셀 형식은 위 Pixel 설명을 따른다.
class CDib
{
public:
    // 한 장의 최대 픽셀 수 (256MB). 이보다 큰 이미지는 만들지 않는다.
    static constexpr long long kMaxPixels = 64LL * 1024 * 1024;

    CDib() = default;
    ~CDib();

    CDib(const CDib&) = delete;
    CDib& operator=(const CDib&) = delete;

    // fill: Pixel 형식의 값. 0(불투명 검정)이면 채우는 작업을 건너뛴다(DIB Section은 0으로 시작).
    bool Create(int width, int height, uint32_t fill);
    void Destroy();
    void Swap(CDib& other) noexcept;

    bool IsValid() const { return m_hBitmap != nullptr; }
    int Width() const { return m_width; }
    int Height() const { return m_height; }
    int Stride() const { return m_width * 4; }
    CSize Size() const { return CSize(m_width, m_height); }
    CRect Bounds() const { return CRect(0, 0, m_width, m_height); }

    // GDI 작업이 끝난 뒤 픽셀을 읽고 쓰도록 GdiFlush()를 호출한 다음 포인터를 돌려준다.
    uint8_t* Bits();
    const uint8_t* Bits() const;

    // 비트맵이 선택된 메모리 DC. 객체가 살아 있는 동안 유효하다.
    HDC GetDC() const { return m_hDC; }

    void Fill(uint32_t pixel);
    // rect를 이미지 안으로 잘라서 채운다.
    void FillRect(const CRect& rect, uint32_t pixel);
    // 범위 밖이면 Pixel::kTransparent
    uint32_t PixelAt(int x, int y) const;

    // 같은 크기의 사본을 만든다.
    bool CopyFrom(const CDib& source);
    // 크기를 바꾸고 pixels(width * height개, 행 사이 빈 공간 없음)로 채운다.
    bool Assign(int width, int height, const uint32_t* pixels);

    // 이미지 처리 엔진에 넘길 뷰. 같은 메모리를 가리키므로 복사가 없다.
    ImageProc::ImageView View() { return ImageProc::ImageView{ Bits(), m_width, m_height, Stride() }; }

    // 영역 픽셀 읽기/쓰기. rect는 이미지 안에 있어야 한다.
    std::vector<uint32_t> ReadRegion(const CRect& rect) const;
    void WriteRegion(const CRect& rect, const std::vector<uint32_t>& pixels);
    // 같은 크기의 다른 이미지에서 같은 위치의 영역을 복사한다.
    void CopyRegionFrom(const CDib& source, const CRect& rect);

private:
    HBITMAP m_hBitmap = nullptr;
    HDC m_hDC = nullptr;
    HGDIOBJ m_hOldBitmap = nullptr;
    uint8_t* m_bits = nullptr;
    int m_width = 0;
    int m_height = 0;
};
