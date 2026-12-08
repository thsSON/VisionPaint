#include "pch.h"
#include "Utils/Clipboard.h"
#include "Core/Dib.h"
#include "Utils/ImageIO.h"

namespace
{
    UINT PngFormat()
    {
        static const UINT format = ::RegisterClipboardFormatW(L"PNG");
        return format;
    }

    // 24bpp bottom-up DIB(BITMAPINFOHEADER + 픽셀)를 만든다.
    HGLOBAL MakeDib(const ImageProc::Image& image, uint32_t flattenColor)
    {
        const int width = image.Width();
        const int height = image.Height();
        const size_t stride = (static_cast<size_t>(width) * 3 + 3) & ~static_cast<size_t>(3);
        const size_t size = sizeof(BITMAPINFOHEADER) + stride * height;

        HGLOBAL memory = ::GlobalAlloc(GMEM_MOVEABLE, size);
        if (memory == nullptr)
            return nullptr;
        auto* base = static_cast<uint8_t*>(::GlobalLock(memory));
        if (base == nullptr)
        {
            ::GlobalFree(memory);
            return nullptr;
        }

        auto* header = reinterpret_cast<BITMAPINFOHEADER*>(base);
        *header = BITMAPINFOHEADER{};
        header->biSize = sizeof(BITMAPINFOHEADER);
        header->biWidth = width;
        header->biHeight = height; // 양수: bottom-up (DIB 기본)
        header->biPlanes = 1;
        header->biBitCount = 24;
        header->biCompression = BI_RGB;
        header->biSizeImage = static_cast<DWORD>(stride * height);

        uint8_t* bits = base + sizeof(BITMAPINFOHEADER);
        for (int y = 0; y < height; ++y)
        {
            const uint32_t* src = image.Row(y);
            uint8_t* dst = bits + stride * static_cast<size_t>(height - 1 - y);
            for (int x = 0; x < width; ++x)
            {
                const uint32_t p = Pixel::Over(src[x], flattenColor);
                dst[x * 3 + 0] = static_cast<uint8_t>(p);
                dst[x * 3 + 1] = static_cast<uint8_t>(p >> 8);
                dst[x * 3 + 2] = static_cast<uint8_t>(p >> 16);
            }
            std::fill(dst + static_cast<size_t>(width) * 3, dst + stride, static_cast<uint8_t>(0));
        }
        ::GlobalUnlock(memory);
        return memory;
    }
}

namespace Clipboard
{
    bool CopyImage(HWND owner, const ImageProc::Image& image, uint32_t flattenColor)
    {
        if (!image.IsValid())
            return false;

        HGLOBAL png = ImageIO::EncodePng(image);
        HGLOBAL dib = MakeDib(image, flattenColor);
        if (png == nullptr && dib == nullptr)
            return false;

        if (!::OpenClipboard(owner))
        {
            if (png != nullptr) ::GlobalFree(png);
            if (dib != nullptr) ::GlobalFree(dib);
            return false;
        }
        ::EmptyClipboard();
        // SetClipboardData가 성공하면 메모리 소유권은 시스템으로 넘어간다.
        if (png != nullptr && ::SetClipboardData(PngFormat(), png) == nullptr)
            ::GlobalFree(png);
        if (dib != nullptr && ::SetClipboardData(CF_DIB, dib) == nullptr)
            ::GlobalFree(dib);
        ::CloseClipboard();
        return true;
    }

    bool HasImage()
    {
        return ::IsClipboardFormatAvailable(PngFormat()) || ::IsClipboardFormatAvailable(CF_BITMAP)
            || ::IsClipboardFormatAvailable(CF_DIB);
    }

    bool PasteImage(HWND owner, ImageProc::Image& out)
    {
        if (!::OpenClipboard(owner))
            return false;

        bool ok = false;
        if (HANDLE png = ::GetClipboardData(PngFormat()))
        {
            if (const void* data = ::GlobalLock(png))
            {
                ok = ImageIO::DecodeMemory(data, ::GlobalSize(png), out);
                ::GlobalUnlock(png);
            }
        }
        if (!ok)
        {
            if (HANDLE bitmap = ::GetClipboardData(CF_BITMAP))
                ok = ImageIO::DecodeHBitmap(static_cast<HBITMAP>(bitmap), out);
        }
        ::CloseClipboard();
        return ok;
    }
}
