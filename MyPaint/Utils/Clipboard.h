#pragma once

#include "ImageProc/ImageView.h"

// 시스템 클립보드로 이미지를 주고받는다.
// 복사할 때는 두 형식을 함께 올린다:
//   - "PNG"   : 투명도 유지 (MyPaint, 브라우저, Office 등)
//   - CF_DIB  : 24bpp, 투명한 곳은 flattenColor와 합성 (투명도를 모르는 프로그램용, 예: 그림판)
// 붙여넣을 때는 PNG를 먼저 찾고, 없으면 CF_BITMAP(Windows가 DIB에서 자동 변환)을 읽는다.
namespace Clipboard
{
    bool CopyImage(HWND owner, const ImageProc::Image& image, uint32_t flattenColor);
    bool HasImage();
    bool PasteImage(HWND owner, ImageProc::Image& out);
}
