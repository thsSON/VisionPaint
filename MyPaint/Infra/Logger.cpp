#include "pch.h"
#include "Infra/Logger.h"

#include <mutex>
#include <shlobj.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    constexpr int kKeepDays = 30;

    std::mutex g_mutex;
    CString g_folder;

    CString ExeFolder()
    {
        wchar_t path[MAX_PATH] = {};
        const DWORD length = ::GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (length == 0 || length >= MAX_PATH)
            return CString();
        CString folder(path);
        const int slash = folder.ReverseFind(L'\\');
        return slash >= 0 ? folder.Left(slash) : CString();
    }

    CString LocalAppDataFolder()
    {
        PWSTR path = nullptr;
        CString folder;
        if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path)))
            folder = path;
        ::CoTaskMemFree(path);
        return folder;
    }

    // 폴더를 만들고 실제로 파일을 쓸 수 있는지 시험한다.
    bool PrepareFolder(const CString& folder)
    {
        if (folder.IsEmpty())
            return false;
        const int result = ::SHCreateDirectoryExW(nullptr, folder, nullptr);
        if (result != ERROR_SUCCESS && result != ERROR_ALREADY_EXISTS && result != ERROR_FILE_EXISTS)
            return false;
        const CString probe = folder + L"\\.write_test";
        const HANDLE file = ::CreateFileW(probe, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                          FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        ::CloseHandle(file);
        return true;
    }

    CString FileNameFor(const SYSTEMTIME& time)
    {
        CString name;
        name.Format(L"MyPaint_%04u%02u%02u.log", time.wYear, time.wMonth, time.wDay);
        return name;
    }

    // MyPaint_YYYYMMDD.log 중 kKeepDays보다 오래된 파일을 지운다.
    void DeleteOldFiles(const CString& folder)
    {
        SYSTEMTIME now;
        ::GetLocalTime(&now);
        FILETIME nowFile;
        ::SystemTimeToFileTime(&now, &nowFile);
        ULARGE_INTEGER limit;
        limit.LowPart = nowFile.dwLowDateTime;
        limit.HighPart = nowFile.dwHighDateTime;
        limit.QuadPart -= static_cast<ULONGLONG>(kKeepDays) * 24 * 60 * 60 * 10000000ULL;

        WIN32_FIND_DATAW data;
        const HANDLE find = ::FindFirstFileW(folder + L"\\MyPaint_????????.log", &data);
        if (find == INVALID_HANDLE_VALUE)
            return;
        do
        {
            SYSTEMTIME day = {};
            if (swscanf_s(data.cFileName, L"MyPaint_%4hu%2hu%2hu.log", &day.wYear, &day.wMonth, &day.wDay) != 3)
                continue;
            FILETIME dayFile;
            if (!::SystemTimeToFileTime(&day, &dayFile))
                continue;
            ULARGE_INTEGER value;
            value.LowPart = dayFile.dwLowDateTime;
            value.HighPart = dayFile.dwHighDateTime;
            if (value.QuadPart < limit.QuadPart)
                ::DeleteFileW(folder + L"\\" + data.cFileName);
        } while (::FindNextFileW(find, &data));
        ::FindClose(find);
    }

    const wchar_t* LevelText(Logger::Level level)
    {
        switch (level)
        {
        case Logger::Level::Warn: return L"WARN ";
        case Logger::Level::Error: return L"ERROR";
        default: return L"INFO ";
        }
    }
}

namespace Logger
{
    void Initialize()
    {
        try
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            const CString besideExe = ExeFolder() + L"\\logs";
            if (PrepareFolder(besideExe))
            {
                g_folder = besideExe;
            }
            else
            {
                const CString appData = LocalAppDataFolder();
                const CString fallback = appData.IsEmpty() ? CString() : appData + L"\\MyPaint\\logs";
                g_folder = PrepareFolder(fallback) ? fallback : CString();
            }
            if (!g_folder.IsEmpty())
                DeleteOldFiles(g_folder);
        }
        catch (...)
        {
            g_folder.Empty();
        }
    }

    CString Folder()
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        return g_folder;
    }

    void Write(Level level, const CString& operation, std::initializer_list<CString> fields)
    {
        try
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (g_folder.IsEmpty())
                return;

            SYSTEMTIME now;
            ::GetLocalTime(&now);
            CString line;
            line.Format(L"%04u-%02u-%02u %02u:%02u:%02u.%03u | %s | %-8s", now.wYear, now.wMonth, now.wDay, now.wHour,
                        now.wMinute, now.wSecond, now.wMilliseconds, LevelText(level), operation.GetString());
            for (const CString& field : fields)
            {
                CString clean = field;
                clean.Replace(L"\r", L" ");
                clean.Replace(L"\n", L" ");
                line += L" | " + clean;
            }
            line += L"\r\n";

            const HANDLE file = ::CreateFileW(g_folder + L"\\" + FileNameFor(now), FILE_APPEND_DATA,
                                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                                              FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                return;
            LARGE_INTEGER size = {};
            ::GetFileSizeEx(file, &size);
            DWORD written = 0;
            if (size.QuadPart == 0)
            {
                const BYTE bom[] = { 0xEF, 0xBB, 0xBF }; // 메모장 등에서 UTF-8로 열리도록
                ::WriteFile(file, bom, sizeof(bom), &written, nullptr);
            }
            const CStringA utf8(CW2A(line, CP_UTF8));
            ::WriteFile(file, utf8.GetString(), static_cast<DWORD>(utf8.GetLength()), &written, nullptr);
            ::CloseHandle(file);
        }
        catch (...)
        {
            // 로그 실패는 무시한다.
        }
    }
}
