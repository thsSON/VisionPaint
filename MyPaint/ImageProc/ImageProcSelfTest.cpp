#include "ImageProc/ImageProcSelfTest.h"
#include "ImageProc/Geometry.h"

namespace ImageProc
{
    namespace
    {
        constexpr uint32_t kRed = 0x00FF0000u;

        // 픽셀마다 다른 값(위치를 담은 값)을 가진 테스트 이미지
        Image MakePattern(int width, int height)
        {
            Image image(width, height);
            const ImageView view = image.View();
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                    view.Row(y)[x] = static_cast<uint32_t>((y * 1000 + x) & 0x00FFFFFF);
            return image;
        }

        uint32_t At(Image& image, int x, int y)
        {
            return image.View().Row(y)[x];
        }

        class Checker
        {
        public:
            void Expect(bool condition, const std::string& what)
            {
                if (!condition)
                    m_failures.push_back(what);
            }
            std::vector<std::string> Failures() { return m_failures; }

        private:
            std::vector<std::string> m_failures;
        };

        std::string SizeName(int w, int h)
        {
            return std::to_string(w) + "x" + std::to_string(h);
        }

        void TestFlipAndRotate(Checker& check, int w, int h)
        {
            const std::string size = SizeName(w, h);
            const Image original = MakePattern(w, h);

            Image image = original;
            FlipHorizontal(image.View());
            check.Expect(w == 1 || image != original, "FlipHorizontal changes image " + size);
            FlipHorizontal(image.View());
            check.Expect(image == original, "FlipHorizontal twice = original " + size);

            FlipVertical(image.View());
            FlipVertical(image.View());
            check.Expect(image == original, "FlipVertical twice = original " + size);

            Image rotated = original;
            for (int i = 0; i < 4; ++i)
                rotated = Rotate90(rotated.View(), true);
            check.Expect(rotated == original, "Rotate90 CW x4 = original " + size);

            Image cw = Rotate90(Image(original).View(), true);
            check.Expect(cw.Width() == h && cw.Height() == w, "Rotate90 swaps size " + size);
            Image back = Rotate90(cw.View(), false);
            check.Expect(back == original, "Rotate90 CW then CCW = original " + size);

            Image half = original;
            Rotate180(half.View());
            Image twice = Rotate90(Rotate90(Image(original).View(), true).View(), true);
            check.Expect(half == twice, "Rotate180 = Rotate90 CW x2 " + size);

            for (const Interpolation mode : { Interpolation::Nearest, Interpolation::Bilinear })
            {
                Image same = Resize(Image(original).View(), w, h, mode);
                check.Expect(same == original, "Resize scale 1.0 = original " + size);
            }
        }
    }

    std::vector<std::string> RunSelfTest()
    {
        Checker check;

        // 홀수, 1픽셀 폭/높이 포함
        const int sizes[][2] = { { 1, 1 }, { 1, 5 }, { 7, 1 }, { 5, 3 }, { 4, 6 } };
        for (const auto& s : sizes)
            TestFlipAndRotate(check, s[0], s[1]);

        // 시계 방향 90°: 가로 한 줄 [a b] → 세로 한 줄 [a; b]
        {
            Image row(2, 1);
            row.View().Row(0)[0] = 1;
            row.View().Row(0)[1] = 2;
            Image col = Rotate90(row.View(), true);
            check.Expect(col.Width() == 1 && col.Height() == 2 && At(col, 0, 0) == 1 && At(col, 0, 1) == 2,
                         "Rotate90 CW known values");
        }

        // 자르기: 크기와 내용
        {
            Image pattern = MakePattern(6, 5);
            Image crop = Crop(pattern.View(), Rect{ 2, 1, 3, 2 });
            check.Expect(crop.Width() == 3 && crop.Height() == 2, "Crop size");
            check.Expect(At(crop, 0, 0) == At(pattern, 2, 1) && At(crop, 2, 1) == At(pattern, 4, 2), "Crop content");
            Image clipped = Crop(pattern.View(), Rect{ 4, 3, 10, 10 });
            check.Expect(clipped.Width() == 2 && clipped.Height() == 2, "Crop clips to image");
        }

        // 캔버스 크기 바꾸기: 늘리면 원본 유지 + 나머지는 채움, 줄이면 왼쪽 위만 남음
        {
            Image pattern = MakePattern(3, 2);
            Image grown = ResizeCanvas(pattern.View(), 5, 4, kTransparentPixel);
            check.Expect(grown.Width() == 5 && grown.Height() == 4 && At(grown, 2, 1) == At(pattern, 2, 1)
                             && At(grown, 3, 0) == kTransparentPixel && At(grown, 0, 2) == kTransparentPixel,
                         "ResizeCanvas grow");
            Image shrunk = ResizeCanvas(pattern.View(), 2, 1, 0);
            check.Expect(shrunk == Crop(pattern.View(), Rect{ 0, 0, 2, 1 }), "ResizeCanvas shrink = crop");
        }

        // Nearest 2배 확대: 각 픽셀이 2x2로 복제된다
        {
            Image pattern = MakePattern(3, 2);
            Image big = Resize(pattern.View(), 6, 4, Interpolation::Nearest);
            bool ok = true;
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 6; ++x)
                    ok = ok && At(big, x, y) == At(pattern, x / 2, y / 2);
            check.Expect(ok, "Resize Nearest 2x duplicates pixels");
        }

        // Bilinear: 단색은 가장자리까지 단색 유지, 크기 1에서 키워도 비정상 종료 없음
        {
            Image solid(5, 3, 0x00336699u);
            Image big = Resize(solid.View(), 13, 8, Interpolation::Bilinear);
            check.Expect(big == Image(13, 8, 0x00336699u), "Resize Bilinear keeps solid color");
            Image tiny(1, 1, kRed);
            Image grown = Resize(tiny.View(), 3, 5, Interpolation::Bilinear);
            check.Expect(grown == Image(3, 5, kRed), "Resize Bilinear from 1x1");
        }

        // Bilinear: 투명한 이웃과 섞여도 색이 어두워지지 않고 투명도만 섞인다
        {
            Image half(4, 1, kTransparentPixel);
            half.View().Row(0)[0] = kRed;
            half.View().Row(0)[1] = kRed;
            Image big = Resize(half.View(), 16, 1, Interpolation::Bilinear);
            bool ok = true;
            bool sawPartial = false;
            for (int x = 0; x < 16; ++x)
            {
                const uint32_t p = At(big, x, 0);
                const uint32_t t = p >> 24;
                if (t == 255)
                    ok = ok && p == kTransparentPixel;
                else
                    ok = ok && (p & 0x00FFFFFFu) == kRed;
                sawPartial = sawPartial || (t > 0 && t < 255);
            }
            check.Expect(ok, "Resize Bilinear keeps color next to transparent pixels");
            check.Expect(sawPartial, "Resize Bilinear blends transparency at edge");
        }

        return check.Failures();
    }
}
