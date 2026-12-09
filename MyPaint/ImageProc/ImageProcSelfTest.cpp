#include "ImageProc/ImageProcSelfTest.h"
#include "ImageProc/Convolution.h"
#include "ImageProc/FilterRegistry.h"
#include "ImageProc/Geometry.h"
#include "ImageProc/Histogram.h"
#include "ImageProc/Parallel.h"
#include "ImageProc/Pipeline.h"

#include <mutex>
#include <stdexcept>

#include <cmath>
#include "ImageProc/PointFilters.h"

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
        // 필터를 src 복사본에 적용한 결과 (dst는 src로 시작하므로 roi 밖은 원본 그대로)
        Image Filtered(FilterBase& filter, Image& src, const Rect& roi)
        {
            Image dst = src;
            ApplyFilter(filter, src.View(), dst.View(), roi);
            return dst;
        }

        Image Filtered(FilterBase& filter, Image& src)
        {
            return Filtered(filter, src, Rect{ 0, 0, src.Width(), src.Height() });
        }

        uint32_t Gray(uint32_t v)
        {
            return (v << 16) | (v << 8) | v;
        }

        void TestPointFilters(Checker& check)
        {
            // Grayscale: 고정소수점 식의 알려진 값
            {
                Image image(5, 1);
                const uint32_t colors[] = { 0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0x00FFFFFFu, 0x00000000u };
                for (int x = 0; x < 5; ++x)
                    image.View().Row(0)[x] = colors[x];
                GrayscaleFilter gray;
                Image out = Filtered(gray, image);
                check.Expect(At(out, 0, 0) == Gray(77) && At(out, 1, 0) == Gray(149) && At(out, 2, 0) == Gray(29)
                                 && At(out, 3, 0) == Gray(255) && At(out, 4, 0) == Gray(0),
                             "Grayscale known values (R 77, G 149, B 29, white 255, black 0)");
            }

            // 투명도는 유지, 완전히 투명한 픽셀은 그대로
            {
                Image image(2, 1);
                image.View().Row(0)[0] = 0x80FF0000u; // 반투명 빨강
                image.View().Row(0)[1] = kTransparentPixel;
                GrayscaleFilter gray;
                Image out = Filtered(gray, image);
                check.Expect(At(out, 0, 0) == (0x80000000u | Gray(77)) && At(out, 1, 0) == kTransparentPixel,
                             "Point filter keeps transparency");
            }

            // 밝기/대비: 기본값(α=1, β=0)은 원본과 같고, 큰 β에도 0~255 안
            {
                Image pattern = MakePattern(7, 5);
                BrightnessContrastFilter bc;
                check.Expect(Filtered(bc, pattern) == pattern, "Brightness/contrast identity");

                Image image(3, 1);
                image.View().Row(0)[0] = 0x00000000u;
                image.View().Row(0)[1] = 0x00808080u;
                image.View().Row(0)[2] = 0x00FFFFFFu;
                bc.SetValue(0, 255);
                Image bright = Filtered(bc, image);
                check.Expect(At(bright, 0, 0) == 0x00FFFFFFu && At(bright, 2, 0) == 0x00FFFFFFu, "Brightness clamps at 255");
                bc.SetValue(0, -255);
                Image dark = Filtered(bc, image);
                check.Expect(At(dark, 0, 0) == 0 && At(dark, 2, 0) == 0, "Brightness clamps at 0");
                bc.SetValue(0, 0);
                bc.SetValue(1, 200); // α = 2: 128 ± d → 128 ± 2d
                Image contrast = Filtered(bc, image);
                check.Expect(At(contrast, 0, 0) == 0 && At(contrast, 1, 0) == 0x00808080u && At(contrast, 2, 0) == 0x00FFFFFFu,
                             "Contrast keeps 128 and stretches");
            }

            // 이진화: Y > T 이면 흰색. T와 T±1 경계
            {
                Image image(3, 1);
                image.View().Row(0)[0] = Gray(99);
                image.View().Row(0)[1] = Gray(100);
                image.View().Row(0)[2] = Gray(101);
                ThresholdFilter threshold;
                threshold.SetValue(ThresholdFilter::kThreshold, 100);
                Image out = Filtered(threshold, image);
                check.Expect(At(out, 0, 0) == 0 && At(out, 1, 0) == 0 && At(out, 2, 0) == Gray(255),
                             "Threshold boundary (T-1, T -> 0, T+1 -> 255)");
                threshold.SetValue(ThresholdFilter::kInvert, 1);
                Image inverted = Filtered(threshold, image);
                check.Expect(At(inverted, 0, 0) == Gray(255) && At(inverted, 2, 0) == 0, "Threshold invert");
            }

            // Otsu: 두 봉우리(50, 200) 사이의 임계값, 결과가 두 무리로 갈린다
            {
                Image image(10, 10, Gray(50));
                for (int y = 0; y < 10; ++y)
                    for (int x = 6; x < 10; ++x)
                        image.View().Row(y)[x] = Gray(200);
                ThresholdFilter threshold;
                threshold.SetValue(ThresholdFilter::kOtsu, 1);
                Image out = Filtered(threshold, image);
                const int t = threshold.UsedThreshold();
                check.Expect(t >= 50 && t < 200, "Otsu threshold between peaks (T=" + std::to_string(t) + ")");
                check.Expect(At(out, 0, 0) == 0 && At(out, 9, 9) == Gray(255), "Otsu separates peaks");
                check.Expect(threshold.EffectiveValue(ThresholdFilter::kThreshold) == t, "Otsu effective value");

                Bins single{};
                single[77] = 10;
                check.Expect(OtsuThreshold(single) == 77, "Otsu single value");
                Bins empty{};
                check.Expect(OtsuThreshold(empty) == 128, "Otsu empty");
            }
        }

        void TestConvolution(Checker& check)
        {
            const int sizes[][2] = { { 1, 1 }, { 1, 4 }, { 5, 1 }, { 6, 5 } };
            for (const auto& s : sizes)
            {
                const std::string size = SizeName(s[0], s[1]);
                Image pattern = MakePattern(s[0], s[1]);
                Convolution3x3Filter identity("identity", L"identity", Kernels::kIdentity);
                check.Expect(Filtered(identity, pattern) == pattern, "Convolution identity kernel " + size);

                // 단색은 경계를 포함해 단색 유지 (복제 경계)
                Image solid(s[0], s[1], 0x00336699u);
                Convolution3x3Filter box("blur", L"blur", Kernels::kBoxBlur);
                Convolution3x3Filter gauss("gaussian", L"gaussian", Kernels::kGaussian);
                Convolution3x3Filter sharpen("sharpen", L"sharpen", Kernels::kSharpen);
                check.Expect(Filtered(box, solid) == solid, "Box blur keeps solid color " + size);
                check.Expect(Filtered(gauss, solid) == solid, "Gaussian keeps solid color " + size);
                check.Expect(Filtered(sharpen, solid) == solid, "Sharpen keeps solid color " + size);
            }

            // 알려진 값: 가운데만 밝은 점 → Gaussian 가운데 = 4/16, 위 = 2/16
            {
                Image dot(3, 3, 0);
                dot.View().Row(1)[1] = Gray(160);
                Convolution3x3Filter gauss("gaussian", L"gaussian", Kernels::kGaussian);
                Image out = Filtered(gauss, dot);
                check.Expect(At(out, 1, 1) == Gray(40) && At(out, 1, 0) == Gray(20) && At(out, 0, 0) == Gray(10),
                             "Gaussian known values");
                // Sharpen: 음수 결과는 0으로 clamp, 큰 값은 255로 clamp
                Convolution3x3Filter sharpen("sharpen", L"sharpen", Kernels::kSharpen);
                Image sharp = Filtered(sharpen, dot);
                check.Expect(At(sharp, 1, 1) == Gray(255) && At(sharp, 1, 0) == 0, "Sharpen clamps");
            }

            // 투명한 이웃: 흐리게 해도 색은 그대로(검게 번지지 않음), 투명도만 섞인다
            {
                Image image(4, 1, kTransparentPixel);
                image.View().Row(0)[0] = kRed;
                image.View().Row(0)[1] = kRed;
                Convolution3x3Filter box("blur", L"blur", Kernels::kBoxBlur);
                Image out = Filtered(box, image);
                bool ok = true;
                for (int x = 0; x < 4; ++x)
                {
                    const uint32_t p = At(out, x, 0);
                    ok = ok && ((p >> 24) == 255 ? p == kTransparentPixel : (p & 0x00FFFFFFu) == kRed);
                }
                check.Expect(ok, "Blur keeps color next to transparent pixels");
                check.Expect((At(out, 2, 0) >> 24) > 0 && (At(out, 2, 0) >> 24) < 255, "Blur spreads transparency");
                check.Expect(At(out, 3, 0) == kTransparentPixel, "Blur leaves far transparent pixels");
            }
        }

        void TestRoiAndHistogram(Checker& check)
        {
            // ROI 바깥 픽셀은 바뀌지 않는다 (ROI 경계의 이웃은 읽기만 한다)
            {
                Image pattern = MakePattern(8, 6);
                const Rect roi{ 2, 1, 4, 3 };
                Convolution3x3Filter gauss("gaussian", L"gaussian", Kernels::kGaussian);
                Image out = Filtered(gauss, pattern, roi);
                Image whole = Filtered(gauss, pattern);
                bool outsideSame = true;
                bool insideMatches = true;
                for (int y = 0; y < 6; ++y)
                    for (int x = 0; x < 8; ++x)
                    {
                        const bool inside = x >= roi.x && x < roi.x + roi.width && y >= roi.y && y < roi.y + roi.height;
                        if (inside)
                            insideMatches = insideMatches && At(out, x, y) == At(whole, x, y);
                        else
                            outsideSame = outsideSame && At(out, x, y) == At(pattern, x, y);
                    }
                check.Expect(outsideSame, "ROI: outside pixels unchanged");
                check.Expect(insideMatches, "ROI: inside equals whole-image result");

                GrayscaleFilter gray;
                Image grayRoi = Filtered(gray, pattern, roi);
                check.Expect(At(grayRoi, 0, 0) == At(pattern, 0, 0) && At(grayRoi, 7, 5) == At(pattern, 7, 5),
                             "ROI: point filter outside unchanged");
                Image clipped = Filtered(gray, pattern, Rect{ 6, 4, 10, 10 });
                check.Expect(At(clipped, 7, 5) == Gray(Luma(At(pattern, 7, 5))), "ROI clipped to image");
            }

            // 히스토그램: bin 합계 = 픽셀 수 (ROI면 ROI 픽셀 수, 투명 픽셀 제외)
            {
                Image pattern = MakePattern(9, 7);
                pattern.View().Row(0)[0] = kTransparentPixel;
                const Histogram all = ComputeHistogram(pattern.View(), Rect{ 0, 0, 9, 7 });
                uint64_t sum = 0;
                for (uint64_t v : all.gray)
                    sum += v;
                check.Expect(all.count == 62 && sum == 62, "Histogram sum = pixel count (excluding transparent)");
                const Histogram roi = ComputeHistogram(pattern.View(), Rect{ 2, 2, 3, 4 });
                uint64_t roiSum = 0;
                for (uint64_t v : roi.red)
                    roiSum += v;
                check.Expect(roi.count == 12 && roiSum == 12, "Histogram ROI sum");
            }
        }

        void TestEdgesAndCustom(Checker& check)
        {
            // 단색이면 에지가 없다 (경계 포함)
            Image solid(5, 4, 0x00808080u);
            EdgeFilter sobel(EdgeFilter::Kind::Sobel);
            EdgeFilter laplacian(EdgeFilter::Kind::Laplacian);
            check.Expect(Filtered(sobel, solid) == Image(5, 4, 0), "Sobel solid = 0");
            check.Expect(Filtered(laplacian, solid) == Image(5, 4, 0), "Laplacian solid = 0");

            // 세로 경계(왼쪽 0, 오른쪽 100): Sobel Gx = 4·100 → 400 → 255, 경계에서 먼 곳은 0
            Image step(6, 3, 0);
            for (int y = 0; y < 3; ++y)
                for (int x = 3; x < 6; ++x)
                    step.View().Row(y)[x] = Gray(100);
            Image edges = Filtered(sobel, step);
            check.Expect(At(edges, 2, 1) == Gray(255) && At(edges, 3, 1) == Gray(255) && At(edges, 0, 1) == 0
                             && At(edges, 5, 1) == 0,
                         "Sobel vertical edge");
            Image lap = Filtered(laplacian, step);
            check.Expect(At(lap, 2, 1) == Gray(100) && At(lap, 3, 1) == Gray(100) && At(lap, 0, 1) == 0,
                         "Laplacian vertical edge");

            // 사용자 정의 커널: 기본값은 항등, 가우시안 계수를 넣으면 가우시안과 같다 (나눗수 자동 = 16)
            Image pattern = MakePattern(7, 5);
            CustomKernelFilter custom;
            check.Expect(Filtered(custom, pattern) == pattern, "Custom kernel default = identity");
            std::string error;
            check.Expect(custom.SetParams({ "1", "2", "1", "2", "4", "2", "1", "2", "1" }, error), "Custom kernel params");
            Convolution3x3Filter gauss("gaussian", L"gaussian", Kernels::kGaussian);
            check.Expect(Filtered(custom, pattern) == Filtered(gauss, pattern), "Custom kernel = Gaussian");
            check.Expect(custom.AutoInfo() == "div=16", "Custom kernel auto divisor");
        }

        void TestPipeline(Checker& check)
        {
            std::string error;
            Pipeline pipeline;
            check.Expect(pipeline.Parse(" Grayscale , GAUSSIAN,threshold : otsu ", error) && pipeline.Steps().size() == 3,
                         "Recipe parse (spaces, case)");
            check.Expect(pipeline.ToRecipe() == "grayscale, gaussian, threshold:otsu", "Recipe to string");

            // 파이프라인 결과 = 하나씩 순서대로 적용한 결과 (ROI 포함)
            Image pattern = MakePattern(9, 7);
            const Rect roi{ 1, 2, 6, 4 };
            Pipeline three;
            check.Expect(three.Parse("sharpen, gaussian:, brightness:b=10:c=150", error) == false,
                         "Recipe rejects empty param");
            check.Expect(three.Parse("sharpen, gaussian, brightness:b=10:c=150, blur", error), "Recipe parse 4 steps");
            Image piped = pattern;
            three.Run(pattern.View(), piped.View(), roi);

            Image manual = pattern;
            for (const char* name : { "sharpen", "gaussian", "brightness", "blur" })
            {
                std::unique_ptr<FilterBase> f = FilterRegistry::Instance().Create(name);
                if (std::string(name) == "brightness")
                    f->SetParams({ "b=10", "c=150" }, error);
                Image next = manual;
                ApplyFilter(*f, manual.View(), next.View(), roi);
                manual = next;
            }
            check.Expect(piped == manual, "Pipeline = sequential application (ROI)");

            const std::vector<Pipeline::StepResult> results = pipeline.Run(pattern.View(), piped.View(), roi);
            check.Expect(results.size() == 3 && !results[2].autoInfo.empty(), "Pipeline step results");

            // 오류: 어느 단계가 왜 틀렸는지, 실패하면 기존 단계 유지
            Pipeline keep;
            keep.Parse("grayscale", error);
            check.Expect(!keep.Parse("grayscale, blurr", error) && error.find("2") != std::string::npos
                             && error.find("blurr") != std::string::npos && keep.Steps().size() == 1,
                         "Recipe unknown filter error keeps steps");
            check.Expect(!keep.Parse("threshold:300", error), "Recipe bad param");
            check.Expect(!keep.Parse("grayscale,,blur", error), "Recipe empty step");
            check.Expect(keep.Parse("", error) && keep.Empty(), "Recipe empty = no steps");
            Image copy = pattern;
            keep.Run(pattern.View(), copy.View(), roi);
            check.Expect(copy == pattern, "Empty pipeline copies");
        }

        void TestStats(Checker& check)
        {
            Bins bins{};
            bins[10] = 1;
            bins[20] = 2;
            bins[30] = 1;
            const HistogramStats s = ComputeStats(bins);
            check.Expect(s.count == 4 && s.min == 10 && s.max == 30 && s.median == 20 && std::abs(s.mean - 20) < 1e-9
                             && std::abs(s.stddev - std::sqrt(50.0)) < 1e-9,
                         "Histogram stats");
            check.Expect(ComputeStats(Bins{}).count == 0, "Histogram stats empty");
        }

        bool SameHistogram(const Histogram& a, const Histogram& b)
        {
            return a.count == b.count && a.gray == b.gray && a.red == b.red && a.green == b.green && a.blue == b.blue;
        }

        void TestParallel(Checker& check)
        {
            // 행 분할: 모든 행을 정확히 한 번, 묶음 번호는 0..묶음 수-1 (스레드 > 행 수 포함)
            for (int threads : { 1, 2, 3, 8, 64 })
            {
                for (int rows : { 1, 5, 7, 100 })
                {
                    std::vector<int> visits(static_cast<size_t>(rows), 0);
                    std::vector<int> bands(static_cast<size_t>(rows), -1);
                    std::mutex mutex;
                    ParallelRows(10, 10 + rows, threads, [&](int band, int b, int e) {
                        std::lock_guard<std::mutex> lock(mutex);
                        for (int y = b; y < e; ++y)
                        {
                            ++visits[static_cast<size_t>(y - 10)];
                            bands[static_cast<size_t>(y - 10)] = band;
                        }
                    });
                    bool ok = true;
                    for (size_t i = 0; i < visits.size(); ++i)
                        ok = ok && visits[i] == 1 && bands[i] >= 0 && bands[i] < (std::min)(threads, rows)
                             && (i == 0 || bands[i] >= bands[i - 1]);
                    check.Expect(ok, "ParallelRows covers rows once (threads " + std::to_string(threads) + ", rows "
                                         + std::to_string(rows) + ")");
                }
            }
            bool threw = false;
            try
            {
                ParallelRows(0, 100, 4, [](int band, int, int) {
                    if (band == 2)
                        throw std::runtime_error("x");
                });
            }
            catch (const std::runtime_error&)
            {
                threw = true;
            }
            check.Expect(threw, "ParallelRows rethrows worker exception");
            check.Expect(EffectiveThreadCount(8, 100, 10) == 1 && EffectiveThreadCount(8, 1000000, 3) == 3
                             && EffectiveThreadCount(8, 1000000, 1000) == 8,
                         "EffectiveThreadCount");

            // 모든 등록 필터: 스레드 수와 관계없이 단일 스레드와 픽셀 단위로 같다 (홀수 높이, ROI, 투명 포함)
            Image opaque = MakePattern(301, 257);
            Image mixed = opaque;
            for (int y = 0; y < mixed.Height(); y += 3)
                for (int x = y % 5; x < mixed.Width(); x += 5)
                    mixed.View().Row(y)[x] = (x + y) % 2 == 0 ? kTransparentPixel : (0x80000000u | (mixed.Row(y)[x] & 0xFFFFFF));
            const Rect rois[] = { Rect{ 0, 0, 301, 257 }, Rect{ 7, 13, 280, 233 } };
            for (const FilterInfo& info : FilterRegistry::Instance().Filters())
            {
                std::unique_ptr<FilterBase> filter = info.create();
                std::string error;
                if (info.name == "threshold")
                    filter->SetParams({ "otsu" }, error);
                else if (info.name == "brightness")
                    filter->SetParams({ "b=30", "c=150" }, error);
                else if (info.name == "custom")
                    filter->SetParams({ "-1", "-1", "-1", "-1", "9", "-1", "-1", "-1", "-1" }, error);
                for (Image* image : { &opaque, &mixed })
                {
                    for (const Rect& roi : rois)
                    {
                        Image single = *image;
                        ApplyFilter(*filter, image->View(), single.View(), roi, 1);
                        bool same = true;
                        for (int threads : { 2, 3, 8, 1000 })
                        {
                            Image multi = *image;
                            ApplyFilter(*filter, image->View(), multi.View(), roi, threads);
                            same = same && multi == single;
                        }
                        check.Expect(same, "Multithread = single: " + info.name + (image == &mixed ? " (transparent)" : "")
                                               + (roi.x > 0 ? " ROI" : ""));
                    }
                }
            }

            // 히스토그램, 파이프라인
            for (int threads : { 2, 3, 8 })
            {
                check.Expect(SameHistogram(ComputeHistogram(mixed.View(), Rect{ 5, 3, 290, 250 }, 1),
                                           ComputeHistogram(mixed.View(), Rect{ 5, 3, 290, 250 }, threads)),
                             "Multithread histogram = single (" + std::to_string(threads) + ")");
            }
            Pipeline pipeline;
            std::string error;
            pipeline.Parse("gaussian, sharpen, grayscale, threshold:otsu", error);
            Image single = opaque;
            pipeline.Run(opaque.View(), single.View(), rois[1], 1);
            Image multi = opaque;
            pipeline.Run(opaque.View(), multi.View(), rois[1], 8);
            check.Expect(single == multi, "Multithread pipeline = single");
        }

        // 정의대로 단순하게 계산한 3×3 (불투명 이미지용 기준값). 최적화한 경로와 비교한다.
        Image ReferenceConvolution(Image& src, const Kernel3x3& kernel, const Rect& roi)
        {
            Image out = src;
            const int w = src.Width();
            const int h = src.Height();
            for (int y = roi.y; y < roi.y + roi.height; ++y)
                for (int x = roi.x; x < roi.x + roi.width; ++x)
                {
                    uint32_t result = 0;
                    for (int shift = 0; shift <= 16; shift += 8)
                    {
                        long long sum = 0;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx)
                            {
                                const int sx = (std::max)(0, (std::min)(w - 1, x + dx));
                                const int sy = (std::max)(0, (std::min)(h - 1, y + dy));
                                sum += static_cast<long long>(kernel.k[(dy + 1) * 3 + dx + 1])
                                    * ((src.Row(sy)[sx] >> shift) & 0xFF);
                            }
                        const long long d = kernel.divisor;
                        long long v = sum >= 0 ? (sum + d / 2) / d : -((-sum + d / 2) / d);
                        v += kernel.offset;
                        result |= static_cast<uint32_t>(v < 0 ? 0 : (v > 255 ? 255 : v)) << shift;
                    }
                    out.View().Row(y)[x] = result;
                }
            return out;
        }

        void TestConvolutionReference(Checker& check)
        {
            const Kernel3x3 kernels[] = {
                Kernels::kIdentity, Kernels::kBoxBlur, Kernels::kGaussian, Kernels::kSharpen,
                Kernel3x3{ { -1, -2, -1, 0, 0, 0, 1, 2, 1 }, 1, 128 },     // 음수 + 오프셋
                Kernel3x3{ { 32, -32, 7, 0, 32, -5, 1, 1, 32 }, 7, -20 },  // 큰 계수, 합 ≠ 나눗수
                Kernel3x3{ { 3, 3, 3, 3, 3, 3, 3, 3, 3 }, 1024, 0 },       // 큰 나눗수
            };
            const int sizes[][2] = { { 1, 1 }, { 2, 3 }, { 17, 9 }, { 64, 33 } };
            int index = 0;
            for (const Kernel3x3& kernel : kernels)
            {
                for (const auto& s : sizes)
                {
                    Image pattern = MakePattern(s[0], s[1]);
                    for (const Rect& roi : { Rect{ 0, 0, s[0], s[1] }, Rect{ s[0] / 3, s[1] / 3, (s[0] + 1) / 2, (s[1] + 1) / 2 } })
                    {
                        Convolution3x3Filter filter("k", L"k", kernel);
                        check.Expect(Filtered(filter, pattern, roi) == ReferenceConvolution(pattern, kernel, roi),
                                     "Convolution = reference (kernel " + std::to_string(index) + ", " + SizeName(s[0], s[1])
                                         + (roi.x > 0 ? " ROI)" : ")"));
                    }
                }
                ++index;
            }
        }

        void TestRegistryAndParams(Checker& check)
        {
            const FilterRegistry& registry = FilterRegistry::Instance();
            const char* expected[] = { "grayscale", "brightness", "threshold", "blur", "gaussian", "sharpen" };
            for (const char* name : expected)
            {
                std::unique_ptr<FilterBase> filter = registry.Create(name);
                check.Expect(filter != nullptr && std::string(filter->Name()) == name,
                             std::string("Registry creates ") + name);
            }
            check.Expect(registry.Create("nope") == nullptr, "Registry unknown name");
            int lastOrder = -1;
            bool ordered = true;
            for (const FilterInfo& info : registry.Filters())
            {
                ordered = ordered && info.order >= lastOrder;
                lastOrder = info.order;
            }
            check.Expect(ordered, "Registry sorted by order");

            ThresholdFilter threshold;
            std::string error;
            check.Expect(threshold.SetParams({ "otsu", "invert" }, error) && threshold.Value(ThresholdFilter::kOtsu) == 1
                             && threshold.Value(ThresholdFilter::kInvert) == 1,
                         "Params: flags by name");
            check.Expect(threshold.ParamsToString() == "otsu:invert", "Params: to string with flags");
            ThresholdFilter manual;
            check.Expect(manual.SetParams({ "100" }, error) && manual.Value(ThresholdFilter::kThreshold) == 100,
                         "Params: positional value");
            check.Expect(manual.ParamsToString() == "t=100", "Params: to string with value");
            check.Expect(!manual.SetParams({ "t=300" }, error), "Params: out of range rejected");
            check.Expect(!manual.SetParams({ "x=1" }, error), "Params: unknown key rejected");
            check.Expect(!manual.SetParams({ "1", "2" }, error), "Params: too many values rejected");
            BrightnessContrastFilter bc;
            check.Expect(bc.SetParams({ "c=150", "b=-20" }, error) && bc.ParamsToString() == "b=-20:c=150",
                         "Params: key=value order independent");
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

        TestPointFilters(check);
        TestConvolution(check);
        TestRoiAndHistogram(check);
        TestRegistryAndParams(check);
        TestEdgesAndCustom(check);
        TestPipeline(check);
        TestStats(check);
        TestParallel(check);
        TestConvolutionReference(check);

        return check.Failures();
    }
}
