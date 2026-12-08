#include "pch.h"
#include "Utils/ImageIO.h"
#include "Core/CanvasBackground.h"
#include "Core/Dib.h"

#include <gdiplus.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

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

    // GDI+ 비트맵을 캔버스 형식(투명도 = 255 - 알파)으로 읽는다. dst는 width * height개.
    bool ReadPixels(Gdiplus::Bitmap& bitmap, uint32_t* dst, bool& hasTransparency)
    {
        const UINT width = bitmap.GetWidth();
        const UINT height = bitmap.GetHeight();
        Gdiplus::Rect rect(0, 0, static_cast<INT>(width), static_cast<INT>(height));
        Gdiplus::BitmapData data{};
        if (bitmap.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok)
            return false;

        hasTransparency = false;
        const auto* srcBase = static_cast<const uint8_t*>(data.Scan0);
        for (UINT y = 0; y < height; ++y)
        {
            const auto* src = reinterpret_cast<const uint32_t*>(srcBase + static_cast<ptrdiff_t>(y) * data.Stride);
            uint32_t* row = dst + static_cast<size_t>(y) * width;
            for (UINT x = 0; x < width; ++x)
            {
                const uint32_t argb = src[x];
                const uint32_t alpha = argb >> 24;
                row[x] = alpha == 0 ? Pixel::kTransparent : (((255 - alpha) << 24) | (argb & 0x00FFFFFFu));
                if (alpha != 255)
                    hasTransparency = true;
            }
        }
        bitmap.UnlockBits(&data);
        return true;
    }

    bool IsSupportedSize(UINT width, UINT height)
    {
        return width > 0 && height > 0 && static_cast<long long>(width) * height <= CDib::kMaxPixels;
    }

    bool DecodeBitmap(Gdiplus::Bitmap& bitmap, ImageProc::Image& out)
    {
        if (bitmap.GetLastStatus() != Gdiplus::Ok || !IsSupportedSize(bitmap.GetWidth(), bitmap.GetHeight()))
            return false;
        try
        {
            ImageProc::Image image(static_cast<int>(bitmap.GetWidth()), static_cast<int>(bitmap.GetHeight()));
            bool hasTransparency = false;
            if (!ReadPixels(bitmap, image.Row(0), hasTransparency))
                return false;
            out = std::move(image);
            return true;
        }
        catch (const std::bad_alloc&)
        {
            return false;
        }
    }

    // 투명도를 파일에 담을 수 있는 형식
    bool SupportsAlpha(const wchar_t* mimeType)
    {
        return wcscmp(mimeType, L"image/png") == 0 || wcscmp(mimeType, L"image/tiff") == 0;
    }
}

namespace ImageIO
{
    bool Load(const CString& path, CDib& out, bool& hasTransparency, CString& error)
    {
        Gdiplus::Bitmap bitmap(path.GetString(), FALSE);
        if (bitmap.GetLastStatus() != Gdiplus::Ok)
        {
            error.Format(L"이미지 파일을 열 수 없습니다.\n지원하지 않는 형식이거나 손상된 파일입니다.\n\n%s", path.GetString());
            return false;
        }

        const UINT width = bitmap.GetWidth();
        const UINT height = bitmap.GetHeight();
        if (!IsSupportedSize(width, height))
        {
            error.Format(L"이미지 크기(%u × %u)를 지원하지 않습니다.", width, height);
            return false;
        }

        CDib image;
        if (!image.Create(static_cast<int>(width), static_cast<int>(height), 0))
        {
            error = L"이미지를 담을 메모리를 확보하지 못했습니다.";
            return false;
        }

        if (!ReadPixels(bitmap, reinterpret_cast<uint32_t*>(image.Bits()), hasTransparency))
        {
            error.Format(L"이미지 픽셀을 읽지 못했습니다.\n\n%s", path.GetString());
            return false;
        }

        out.Swap(image);
        return true;
    }

    bool Save(const CString& path, const CDib& image, const CanvasBackground& background, CString& error)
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

        // 투명 배경 + 투명도를 담을 수 있는 형식이면 32bpp ARGB로, 아니면 배경과 합성해 24bpp로 저장한다.
        const bool keepAlpha = background.transparent && SupportsAlpha(mimeType);
        const uint32_t flatten = background.FlattenColor();
        const size_t count = static_cast<size_t>(image.Width()) * image.Height();
        std::vector<uint32_t> pixels;
        try
        {
            pixels.resize(count);
        }
        catch (const std::bad_alloc&)
        {
            error = L"저장용 이미지를 담을 메모리를 확보하지 못했습니다.";
            return false;
        }

        const auto* src = reinterpret_cast<const uint32_t*>(image.Bits());
        for (size_t i = 0; i < count; ++i)
        {
            const uint32_t p = src[i];
            pixels[i] = keepAlpha ? (((255 - (p >> 24)) << 24) | (p & 0x00FFFFFFu)) : Pixel::Over(p, flatten);
        }

        Gdiplus::Bitmap source(image.Width(), image.Height(), image.Stride(),
                               keepAlpha ? PixelFormat32bppARGB : PixelFormat32bppRGB,
                               reinterpret_cast<BYTE*>(pixels.data()));
        std::unique_ptr<Gdiplus::Bitmap> converted;
        if (!keepAlpha)
        {
            converted.reset(source.Clone(0, 0, image.Width(), image.Height(), PixelFormat24bppRGB));
            if (!converted || converted->GetLastStatus() != Gdiplus::Ok)
            {
                error = L"저장용 이미지를 만들지 못했습니다.";
                return false;
            }
        }
        Gdiplus::Bitmap& output = keepAlpha ? source : *converted;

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

        const Gdiplus::Status status = output.Save(path.GetString(), &encoder, isJpeg ? &params : nullptr);
        if (status != Gdiplus::Ok)
        {
            error.Format(L"파일을 저장하지 못했습니다. (GDI+ 오류 %d)\n경로와 쓰기 권한을 확인해 주세요.\n\n%s",
                         static_cast<int>(status), path.GetString());
            return false;
        }
        return true;
    }

    bool DecodeMemory(const void* data, size_t size, ImageProc::Image& out)
    {
        if (data == nullptr || size == 0 || size > UINT_MAX)
            return false;
        IStream* stream = ::SHCreateMemStream(static_cast<const BYTE*>(data), static_cast<UINT>(size));
        if (stream == nullptr)
            return false;
        bool ok = false;
        {
            Gdiplus::Bitmap bitmap(stream, FALSE);
            ok = DecodeBitmap(bitmap, out);
        }
        stream->Release();
        return ok;
    }

    bool DecodeHBitmap(HBITMAP bitmapHandle, ImageProc::Image& out)
    {
        Gdiplus::Bitmap bitmap(bitmapHandle, nullptr);
        return DecodeBitmap(bitmap, out);
    }

    HGLOBAL EncodePng(const ImageProc::Image& image)
    {
        CLSID encoder{};
        if (!image.IsValid() || !FindEncoder(L"image/png", encoder))
            return nullptr;

        // 캔버스 형식 → GDI+ ARGB(직선 알파)
        std::vector<uint32_t> argb(image.Pixels().size());
        for (size_t i = 0; i < argb.size(); ++i)
        {
            const uint32_t p = image.Pixels()[i];
            argb[i] = ((255 - (p >> 24)) << 24) | (p & 0x00FFFFFFu);
        }
        Gdiplus::Bitmap bitmap(image.Width(), image.Height(), image.Width() * 4, PixelFormat32bppARGB,
                               reinterpret_cast<BYTE*>(argb.data()));

        IStream* stream = nullptr;
        if (FAILED(::CreateStreamOnHGlobal(nullptr, FALSE, &stream)))
            return nullptr;
        // fDeleteOnRelease = FALSE: 스트림을 해제해도 메모리는 남는다. 실패하면 직접 해제한다.
        const bool saved = bitmap.Save(stream, &encoder, nullptr) == Gdiplus::Ok;
        HGLOBAL memory = nullptr;
        ::GetHGlobalFromStream(stream, &memory);
        stream->Release();
        if (!saved && memory != nullptr)
        {
            ::GlobalFree(memory);
            memory = nullptr;
        }
        return memory;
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
