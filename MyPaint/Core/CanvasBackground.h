#pragma once

#include "Core/Dib.h"

// 캔버스 배경. 투명한 픽셀(지우개로 지운 곳, 새 캔버스의 빈 곳) 뒤에 보이는 색이다.
// 배경을 바꾸면 그린 내용은 그대로 두고 비어 있는 곳 전체가 바뀐다.
struct CanvasBackground
{
    bool transparent = false;            // true면 격자 무늬로 표시하고, PNG/TIFF에 투명도를 저장한다
    COLORREF color = RGB(255, 255, 255);

    bool operator==(const CanvasBackground& other) const
    {
        return transparent == other.transparent && (transparent || color == other.color);
    }
    bool operator!=(const CanvasBackground& other) const { return !(*this == other); }

    // 투명 배경을 불투명하게 합쳐야 할 때(JPG 저장, 스포이트)는 흰색으로 본다.
    uint32_t FlattenColor() const { return Pixel::FromColor(transparent ? RGB(255, 255, 255) : color); }
};
