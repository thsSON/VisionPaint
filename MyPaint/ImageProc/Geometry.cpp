#include "ImageProc/Geometry.h"

#include <algorithm>
#include <cmath>

namespace ImageProc
{
    namespace
    {
        // 한 축의 역매핑 결과: 결과 좌표 하나가 읽을 원본 두 칸과, 두 번째 칸의 가중치(0~255, 8비트 고정소수점)
        struct Tap
        {
            int i0;
            int i1;
            int w1;
        };

        double SourceCoord(int dst, double scale, int srcLength)
        {
            const double s = (dst + 0.5) * scale - 0.5; // 픽셀 중심 정렬
            return (std::min)((std::max)(s, 0.0), static_cast<double>(srcLength - 1));
        }

        std::vector<Tap> MakeBilinearTaps(int srcLength, int dstLength)
        {
            std::vector<Tap> taps(static_cast<size_t>(dstLength));
            const double scale = static_cast<double>(srcLength) / dstLength;
            for (int d = 0; d < dstLength; ++d)
            {
                const double s = SourceCoord(d, scale, srcLength);
                int i0 = static_cast<int>(s);
                int w1 = static_cast<int>(std::lround((s - i0) * 256.0));
                if (w1 >= 256) // 반올림으로 다음 칸에 도달한 경우
                {
                    ++i0;
                    w1 = 0;
                }
                const int i1 = (std::min)(i0 + 1, srcLength - 1);
                taps[static_cast<size_t>(d)] = Tap{ i0, i1, w1 };
            }
            return taps;
        }

        std::vector<int> MakeNearestTaps(int srcLength, int dstLength)
        {
            std::vector<int> taps(static_cast<size_t>(dstLength));
            const double scale = static_cast<double>(srcLength) / dstLength;
            for (int d = 0; d < dstLength; ++d)
                taps[static_cast<size_t>(d)] = (std::min)(static_cast<int>((d + 0.5) * scale), srcLength - 1);
            return taps;
        }

        // 네 픽셀을 투명도 가중 평균한다. weights의 합은 65536.
        uint32_t BlendFour(const uint32_t (&p)[4], const uint32_t (&weights)[4])
        {
            if (p[0] == p[1] && p[0] == p[2] && p[0] == p[3])
                return p[0]; // 단색 영역: 계산 없이 그대로 (정확성과 속도)

            uint64_t opacitySum = 0;
            uint64_t b = 0, g = 0, r = 0;
            for (int i = 0; i < 4; ++i)
            {
                const uint64_t wo = static_cast<uint64_t>(weights[i]) * (255 - (p[i] >> 24));
                opacitySum += wo;
                b += wo * (p[i] & 0xFF);
                g += wo * ((p[i] >> 8) & 0xFF);
                r += wo * ((p[i] >> 16) & 0xFF);
            }

            const uint32_t opacity = static_cast<uint32_t>((opacitySum + 32768) >> 16);
            if (opacity == 0)
                return kTransparentPixel;

            const uint64_t half = opacitySum / 2;
            return ((255 - opacity) << 24)
                | (static_cast<uint32_t>((r + half) / opacitySum) << 16)
                | (static_cast<uint32_t>((g + half) / opacitySum) << 8)
                | static_cast<uint32_t>((b + half) / opacitySum);
        }
    }

    void FlipHorizontal(const ImageView& image)
    {
        for (int y = 0; y < image.height; ++y)
        {
            uint32_t* row = image.Row(y);
            std::reverse(row, row + image.width);
        }
    }

    void FlipVertical(const ImageView& image)
    {
        // 위아래 행을 통째로 바꾼다. (행 단위라 캐시 효율이 좋다)
        for (int top = 0, bottom = image.height - 1; top < bottom; ++top, --bottom)
            std::swap_ranges(image.Row(top), image.Row(top) + image.width, image.Row(bottom));
    }

    void Rotate180(const ImageView& image)
    {
        FlipVertical(image);
        FlipHorizontal(image);
    }

    Image Rotate90(const ImageView& src, bool clockwise)
    {
        Image result(src.height, src.width);
        const ImageView dst = result.View();
        for (int y = 0; y < src.height; ++y)
        {
            const uint32_t* in = src.Row(y);
            for (int x = 0; x < src.width; ++x)
            {
                // 시계 방향: (x, y) → (H-1-y, x), 반시계 방향: (x, y) → (y, W-1-x)
                if (clockwise)
                    dst.Row(x)[src.height - 1 - y] = in[x];
                else
                    dst.Row(src.width - 1 - x)[y] = in[x];
            }
        }
        return result;
    }

    Image Crop(const ImageView& src, const Rect& rect)
    {
        const int left = (std::max)(rect.x, 0);
        const int top = (std::max)(rect.y, 0);
        const int right = (std::min)(rect.x + rect.width, src.width);
        const int bottom = (std::min)(rect.y + rect.height, src.height);
        if (right <= left || bottom <= top)
            return Image();

        Image result(right - left, bottom - top);
        const ImageView dst = result.View();
        for (int y = top; y < bottom; ++y)
        {
            const uint32_t* in = src.Row(y) + left;
            std::copy(in, in + dst.width, dst.Row(y - top));
        }
        return result;
    }

    Image ResizeCanvas(const ImageView& src, int width, int height, uint32_t fill)
    {
        if (width <= 0 || height <= 0)
            return Image();

        Image result(width, height, fill);
        const int copyWidth = (std::min)(width, src.width);
        const int copyHeight = (std::min)(height, src.height);
        for (int y = 0; y < copyHeight; ++y)
        {
            const uint32_t* in = src.Row(y);
            std::copy(in, in + copyWidth, result.Row(y));
        }
        return result;
    }

    Image Resize(const ImageView& src, int width, int height, Interpolation interpolation)
    {
        if (!src.IsValid() || width <= 0 || height <= 0)
            return Image();

        Image result(width, height);
        const ImageView dst = result.View();

        if (interpolation == Interpolation::Nearest)
        {
            const std::vector<int> xs = MakeNearestTaps(src.width, width);
            const std::vector<int> ys = MakeNearestTaps(src.height, height);
            for (int y = 0; y < height; ++y)
            {
                const uint32_t* in = src.Row(ys[static_cast<size_t>(y)]);
                uint32_t* out = dst.Row(y);
                for (int x = 0; x < width; ++x)
                    out[x] = in[xs[static_cast<size_t>(x)]];
            }
            return result;
        }

        const std::vector<Tap> xs = MakeBilinearTaps(src.width, width);
        const std::vector<Tap> ys = MakeBilinearTaps(src.height, height);
        for (int y = 0; y < height; ++y)
        {
            const Tap& ty = ys[static_cast<size_t>(y)];
            const uint32_t* row0 = src.Row(ty.i0);
            const uint32_t* row1 = src.Row(ty.i1);
            const uint32_t wy1 = static_cast<uint32_t>(ty.w1);
            const uint32_t wy0 = 256 - wy1;
            uint32_t* out = dst.Row(y);
            for (int x = 0; x < width; ++x)
            {
                const Tap& tx = xs[static_cast<size_t>(x)];
                const uint32_t wx1 = static_cast<uint32_t>(tx.w1);
                const uint32_t wx0 = 256 - wx1;
                const uint32_t p[4] = { row0[tx.i0], row0[tx.i1], row1[tx.i0], row1[tx.i1] };
                const uint32_t w[4] = { wx0 * wy0, wx1 * wy0, wx0 * wy1, wx1 * wy1 };
                out[x] = BlendFour(p, w);
            }
        }
        return result;
    }
}
