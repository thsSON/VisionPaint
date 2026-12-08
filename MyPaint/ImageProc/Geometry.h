#pragma once

#include "ImageProc/ImageView.h"

// 기하 변환: 반전, 회전, 자르기, 크기 조정.
// 크기가 바뀌는 연산은 새 Image를 돌려주고(메모리가 부족하면 std::bad_alloc), 크기가 같은 연산은 제자리에서 처리한다.
namespace ImageProc
{
    enum class Interpolation
    {
        Nearest,  // 가장 가까운 픽셀 (픽셀 아트, 경계 유지)
        Bilinear, // 주변 4픽셀 가중 평균 (부드러움)
    };

    void FlipHorizontal(const ImageView& image); // 좌우 대칭
    void FlipVertical(const ImageView& image);   // 상하 대칭
    void Rotate180(const ImageView& image);

    Image Rotate90(const ImageView& src, bool clockwise);

    // rect는 이미지 안에 있어야 한다. (벗어난 부분은 잘라낸다)
    Image Crop(const ImageView& src, const Rect& rect);

    // 캔버스 크기 바꾸기 (배율 없이): 왼쪽 위를 기준으로 잘라내거나, 늘어난 부분을 fill로 채운다.
    Image ResizeCanvas(const ImageView& src, int width, int height, uint32_t fill);

    // 역매핑: 결과 픽셀 중심이 가리키는 원본 좌표 src = (dst + 0.5) * scale - 0.5 를 구해 값을 정한다.
    // Bilinear는 투명도를 가중치로 써서, 투명한 이웃의 색이 섞여 가장자리가 어두워지지 않게 한다.
    Image Resize(const ImageView& src, int width, int height, Interpolation interpolation);
}
