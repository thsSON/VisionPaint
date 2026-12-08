#pragma once

// 이미지 처리 엔진(ImageProc)의 기본 타입.
// 이 폴더의 코드는 MFC/GDI/파일에 의존하지 않는다. (표준 C++만 사용)
//
// 픽셀 형식: 32비트, 메모리 순서 B, G, R, T.
//   T는 투명도다 (0 = 불투명, 255 = 완전 투명). 캔버스(CDib)와 같은 형식이라 복사 없이 처리할 수 있다.
//   완전히 투명한 픽셀은 kTransparentPixel 하나로 쓴다.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace ImageProc
{
    constexpr uint32_t kTransparentPixel = 0xFF000000u;

    struct Rect
    {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };

    // 다른 곳이 소유한 픽셀 메모리를 가리킨다. (소유하지 않음)
    struct ImageView
    {
        uint8_t* data = nullptr;
        int width = 0;
        int height = 0;
        int stride = 0; // 한 행의 바이트 수

        bool IsValid() const { return data != nullptr && width > 0 && height > 0; }
        uint32_t* Row(int y) const { return reinterpret_cast<uint32_t*>(data + static_cast<ptrdiff_t>(y) * stride); }
    };

    // 픽셀 메모리를 직접 소유하는 이미지. 행 사이 빈 공간이 없다(stride = width * 4).
    // 메모리가 부족하면 std::bad_alloc을 던진다.
    class Image
    {
    public:
        Image() = default;
        Image(int width, int height, uint32_t fill = 0)
            : m_pixels(static_cast<size_t>(width) * height, fill), m_width(width), m_height(height)
        {
        }

        static Image CopyOf(const ImageView& view)
        {
            Image image(view.width, view.height);
            for (int y = 0; y < view.height; ++y)
            {
                const uint32_t* src = view.Row(y);
                std::copy(src, src + view.width, image.m_pixels.begin() + static_cast<ptrdiff_t>(y) * view.width);
            }
            return image;
        }

        int Width() const { return m_width; }
        int Height() const { return m_height; }
        bool IsValid() const { return m_width > 0 && m_height > 0; }

        ImageView View()
        {
            return ImageView{ reinterpret_cast<uint8_t*>(m_pixels.data()), m_width, m_height, m_width * 4 };
        }

        const uint32_t* Row(int y) const { return m_pixels.data() + static_cast<size_t>(y) * m_width; }
        uint32_t* Row(int y) { return m_pixels.data() + static_cast<size_t>(y) * m_width; }

        const std::vector<uint32_t>& Pixels() const { return m_pixels; }
        // 픽셀 벡터를 넘겨주고 빈 이미지가 된다. (복사 없이 실행 취소 기록 등으로 옮길 때)
        std::vector<uint32_t> ReleasePixels()
        {
            m_width = 0;
            m_height = 0;
            return std::move(m_pixels);
        }

        bool operator==(const Image& other) const
        {
            return m_width == other.m_width && m_height == other.m_height && m_pixels == other.m_pixels;
        }
        bool operator!=(const Image& other) const { return !(*this == other); }

    private:
        std::vector<uint32_t> m_pixels;
        int m_width = 0;
        int m_height = 0;
    };
}
