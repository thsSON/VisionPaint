#pragma once

class CDib;
struct CanvasBackground;

// GDI+로 이미지 파일을 읽고 쓴다. (Windows SDK에 포함, 외부 라이브러리 아님)
namespace ImageIO
{
    // 알파를 캔버스의 투명도로 바꿔서 불러온다. 불투명하지 않은 픽셀이 있으면 hasTransparency = true.
    bool Load(const CString& path, CDib& out, bool& hasTransparency, CString& error);

    // 확장자(.png/.jpg/.jpeg/.bmp/.gif/.tif/.tiff)로 형식을 정한다.
    // 배경이 투명이고 PNG/TIFF면 투명도를 담아 32bpp로, 그 밖에는 배경과 합성해 24bpp로 저장한다.
    bool Save(const CString& path, const CDib& image, const CanvasBackground& background, CString& error);

    bool IsSupportedExtension(const CString& path);

    // CFileDialog용 필터 문자열
    const wchar_t* OpenFilter();
    const wchar_t* SaveFilter();

    // SaveFilter()의 필터 번호(1부터)에 해당하는 확장자. 예: 1 → L".png"
    CString SaveFilterExtension(int filterIndex);
}
