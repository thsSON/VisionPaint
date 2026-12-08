#pragma once

#include "ImageProc/ImageView.h"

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

    // 메모리에 있는 그림 파일(PNG 등)을 캔버스 형식으로 읽는다. (클립보드의 "PNG" 형식)
    bool DecodeMemory(const void* data, size_t size, ImageProc::Image& out);
    // GDI 비트맵을 읽는다. (클립보드의 CF_BITMAP, 불투명)
    bool DecodeHBitmap(HBITMAP bitmap, ImageProc::Image& out);
    // 투명도를 담은 PNG로 인코딩한 GlobalAlloc 메모리. 실패하면 nullptr. (클립보드에 넘기면 소유권도 넘어간다)
    HGLOBAL EncodePng(const ImageProc::Image& image);

    bool IsSupportedExtension(const CString& path);

    // CFileDialog용 필터 문자열
    const wchar_t* OpenFilter();
    const wchar_t* SaveFilter();

    // SaveFilter()의 필터 번호(1부터)에 해당하는 확장자. 예: 1 → L".png"
    CString SaveFilterExtension(int filterIndex);
}
