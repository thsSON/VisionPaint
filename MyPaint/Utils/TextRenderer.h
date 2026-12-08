#pragma once

class CDib;

// 텍스트 도구의 글자를 캔버스에 그린다.
//
// GDI로 캔버스에 직접 쓰면, 안티앨리어싱 가장자리가 "그 아래 픽셀"과 섞이는데 투명한 픽셀(RGB 0)과 섞이면
// 가장자리가 검게 번진다. 그래서 검은 판에 흰 글자로 그려 픽셀마다 글자가 덮는 정도(0~255)를 얻고,
// 그 값을 투명도로 삼아 글자 색을 합성한다. 투명/불투명 캔버스 모두 가장자리가 깨끗하다.
namespace TextRenderer
{
    // box 안에 줄을 바꿔 가며 그린다. (편집 상자와 같은 규칙: DT_WORDBREAK | DT_EDITCONTROL)
    // 바뀐 캔버스 영역을 돌려준다.
    CRect Render(CDib& canvas, const CRect& box, const CString& text, const LOGFONT& font, COLORREF color);

    // box 너비에서 text가 차지하는 높이 (최소 한 줄)
    int MeasureHeight(int width, const CString& text, const LOGFONT& font);
}
