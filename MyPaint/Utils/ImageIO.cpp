#include "pch.h"
#include "Utils/ImageIO.h"
#include "Core/Dib.h"

#include <gdiplus.h>

namespace
{
    // {1D5BE4B5-FA4A-452D-9CDD-5DB35105E7EB}
    const GUID kEncoderQuality = { 0x1d5be4b5, 0xfa4a, 0x452d, { 0x9c, 0xdd, 0x5d, 0xb3, 0x51, 0x05, 0xe7, 0xeb } };
    constexpr ULONG kJpegQuality = 95;

    CString LowerExtension(const CString& path)
    {
        const int dot = path.ReverseFind(L'.');
        const int slash = (std::max)(path.ReverseFind(L'\\'), path.ReverseFind(L'/'));
        if (dot < 0 || dot < slash)
            return CString();
        CString ext = path.Mid(dot);
        ext.MakeLower();
        return ext;
    }

    const wchar_t* MimeTypeForExtension(const CString& ext)
    {
        if (ext == L".png")                      return L"image/png";
        if (ext == L".jpg" || ext == L".jpeg")   return L"image/jpeg";
        if (ext == L".bmp")                      return L"image/bmp";
        if (ext == L".gif")                      return L"image/gif";
        if (ext == L".tif" || ext == L".tiff")   return L"image/tiff";
        return nullptr;
    }

    bool FindEncoder(const wchar_t* mimeType, CLSID& clsid)
    {
        UINT count = 0;
        UINT size = 0;
        if (Gdiplus::GetImageEncodersSize(&count, &size) != Gdiplus::Ok || size == 0)
            return false;

        std::vector<BYTE> buffer(size);
        auto* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buffer.data());
        if (Gdiplus::GetImageEncoders(count, size, codecs) != Gdiplus::Ok)
            return false;

        for (UINT i = 0; i < count; ++i)
        {
            if (wcscmp(codecs[i].MimeType, mimeType) == 0)
            {
                clsid = codecs[i].Clsid;
                return true;
            }
        }
        return false;
    }

    // 직선 알파(straight alpha) 픽셀을 흰 배경 위에 합성한다.
    inline uint8_t CompositeOverWhite(uint8_t c, uint8_t a)
    {
        return static_cast<uint8_t>((c * a + 255 * (255 - a) + 127) / 255);
    }
}

namespace ImageIO
{
    bool Load(const CString& path, CDib& out, CString& error)
    {
        Gdiplus::Bitmap bitmap(path.GetString(), FALSE);
        if (bitmap.GetLastStatus() != Gdiplus::Ok)
        {
            error.Format(L"이미지 파일을 열 수 없습니다.\n지원하지 않는 형식이거나 손상된 파일입니다.\n\n%s", path.GetString());
            return false;
        }

        const UINT width = bitmap.GetWidth();
        const UINT height = bitmap.GetHeight();
        if (width == 0 || height == 0 || static_cast<long long>(width) * height > CDib::kMaxPixels)
        {
            error.Format(L"이미지 크기(%u × %u)를 지원하지 않습니다.", width, height);
            return false;
        }

        CDib image;
        if (!image.Create(static_cast<int>(width), static_cast<int>(height), RGB(255, 255, 255)))
        {
            error = L"이미지를 담을 메모리를 확보하지 못했습니다.";
            return false;
        }

        Gdiplus::Rect rect(0, 0, static_cast<INT>(width), static_cast<INT>(height));
        Gdiplus::BitmapData data{};
        if (bitmap.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok)
        {
            error.Format(L"이미지 픽셀을 읽지 못했습니다.\n\n%s", path.GetString());
            return false;
        }

        uint8_t* dstBase = image.Bits();
        const auto* srcBase = static_cast<const uint8_t*>(data.Scan0);
        for (UINT y = 0; y < height; ++y)
        {
            const uint8_t* src = srcBase + static_cast<ptrdiff_t>(y) * data.Stride;
            uint8_t* dst = dstBase + static_cast<size_t>(y) * image.Stride();
            for (UINT x = 0; x < width; ++x, src += 4, dst += 4)
            {
                const uint8_t a = src[3];
                if (a == 255)
                {
                    dst[0] = src[0];
                    dst[1] = src[1];
                    dst[2] = src[2];
                }
                else
                {
                    dst[0] = CompositeOverWhite(src[0], a);
                    dst[1] = CompositeOverWhite(src[1], a);
                    dst[2] = CompositeOverWhite(src[2], a);
                }
                dst[3] = 255;
            }
        }
        bitmap.UnlockBits(&data);

        out.Swap(image);
        return true;
    }

    bool Save(const CString& path, const CDib& image, CString& error)
    {
        if (!image.IsValid())
        {
            error = L"저장할 이미지가 없습니다.";
            return false;
        }

        const CString ext = LowerExtension(path);
        const wchar_t* mimeType = MimeTypeForExtension(ext);
        if (mimeType == nullptr)
        {
            error.Format(L"지원하지 않는 파일 형식입니다: %s\nPNG, JPG, BMP, GIF, TIFF 중 하나로 저장해 주세요.",
                         ext.IsEmpty() ? L"(확장자 없음)" : ext.GetString());
            return false;
        }

        CLSID encoder{};
        if (!FindEncoder(mimeType, encoder))
        {
            error.Format(L"이 형식의 인코더를 찾지 못했습니다: %s", mimeType);
            return false;
        }

        // 캔버스 메모리를 그대로 감싼 뒤(알파 무시), 24bpp로 복제해서 저장한다.
        Gdiplus::Bitmap source(image.Width(), image.Height(), image.Stride(), PixelFormat32bppRGB,
                               const_cast<BYTE*>(image.Bits()));
        std::unique_ptr<Gdiplus::Bitmap> rgb24(
            source.Clone(0, 0, image.Width(), image.Height(), PixelFormat24bppRGB));
        if (!rgb24 || rgb24->GetLastStatus() != Gdiplus::Ok)
        {
            error = L"저장용 이미지를 만들지 못했습니다.";
            return false;
        }

        Gdiplus::EncoderParameters params{};
        ULONG quality = kJpegQuality;
        const bool isJpeg = wcscmp(mimeType, L"image/jpeg") == 0;
        if (isJpeg)
        {
            params.Count = 1;
            params.Parameter[0].Guid = kEncoderQuality;
            params.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
            params.Parameter[0].NumberOfValues = 1;
            params.Parameter[0].Value = &quality;
        }

        const Gdiplus::Status status = rgb24->Save(path.GetString(), &encoder, isJpeg ? &params : nullptr);
        if (status != Gdiplus::Ok)
        {
            error.Format(L"파일을 저장하지 못했습니다. (GDI+ 오류 %d)\n경로와 쓰기 권한을 확인해 주세요.\n\n%s",
                         static_cast<int>(status), path.GetString());
            return false;
        }
        return true;
    }

    bool IsSupportedExtension(const CString& path)
    {
        return MimeTypeForExtension(LowerExtension(path)) != nullptr;
    }

    const wchar_t* OpenFilter()
    {
        return L"모든 그림 파일|*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff|"
               L"PNG (*.png)|*.png|"
               L"JPEG (*.jpg;*.jpeg)|*.jpg;*.jpeg|"
               L"BMP (*.bmp)|*.bmp|"
               L"GIF (*.gif)|*.gif|"
               L"TIFF (*.tif;*.tiff)|*.tif;*.tiff|"
               L"모든 파일 (*.*)|*.*||";
    }

    const wchar_t* SaveFilter()
    {
        return L"PNG (*.png)|*.png|"
               L"JPEG (*.jpg)|*.jpg;*.jpeg|"
               L"BMP (*.bmp)|*.bmp|"
               L"GIF (*.gif)|*.gif|"
               L"TIFF (*.tif)|*.tif;*.tiff||";
    }

    CString SaveFilterExtension(int filterIndex)
    {
        switch (filterIndex)
        {
        case 2:  return L".jpg";
        case 3:  return L".bmp";
        case 4:  return L".gif";
        case 5:  return L".tif";
        default: return L".png";
        }
    }
}
