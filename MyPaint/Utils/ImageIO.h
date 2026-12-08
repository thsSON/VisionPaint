#pragma once

class CDib;

// GDI+로 이미지 파일을 읽고 쓴다. (Windows SDK에 포함, 외부 라이브러리 아님)
namespace ImageIO
{
    // 투명한 픽셀은 흰 배경 위에 합성해서 불러온다.
    bool Load(const CString& path, CDib& out, CString& error);

    // 확장자(.png/.jpg/.jpeg/.bmp/.gif/.tif/.tiff)로 형식을 정한다. 24bpp로 저장한다.
    bool Save(const CString& path, const CDib& image, CString& error);

    bool IsSupportedExtension(const CString& path);

    // CFileDialog용 필터 문자열
    const wchar_t* OpenFilter();
    const wchar_t* SaveFilter();

    // SaveFilter()의 필터 번호(1부터)에 해당하는 확장자. 예: 1 → L".png"
    CString SaveFilterExtension(int filterIndex);
}
