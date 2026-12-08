#pragma once

// 32bpp top-down DIB Section 래퍼.
// - 픽셀 메모리에 직접 접근할 수 있고(Bits), 동시에 GDI로 그릴 수 있다(GetDC).
// - 픽셀 형식은 BGRA(메모리 순서 B, G, R, A)이며, 알파 바이트는 사용하지 않는다.
//   (GDI 그리기는 알파를 0으로 만들 수 있으므로 화면 표시와 저장 모두 알파를 무시한다.)
class CDib
{
public:
    // 한 장의 최대 픽셀 수 (256MB). 이보다 큰 이미지는 만들지 않는다.
    static constexpr long long kMaxPixels = 64LL * 1024 * 1024;

    CDib() = default;
    ~CDib();

    CDib(const CDib&) = delete;
    CDib& operator=(const CDib&) = delete;

    bool Create(int width, int height, COLORREF fill);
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

    void Fill(COLORREF color);
    COLORREF GetPixel(int x, int y) const;

    // 같은 크기의 사본을 만든다.
    bool CopyFrom(const CDib& source);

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
