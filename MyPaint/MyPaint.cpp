#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"
#include "Infra/CommandLineRunner.h"

#include <gdiplus.h>

#ifdef _DEBUG
#include "ImageProc/ImageProcSelfTest.h"
#endif
#pragma comment(lib, "gdiplus.lib")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CMyPaintApp, CWinApp)
END_MESSAGE_MAP()

CMyPaintApp theApp;

CMyPaintApp::CMyPaintApp()
{
}

BOOL CMyPaintApp::InitInstance()
{
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    CWinApp::InitInstance();

    // 이미지 파일 입출력(PNG/JPG 등)에 GDI+를 사용한다.
    Gdiplus::GdiplusStartupInput gdiplusInput;
    if (Gdiplus::GdiplusStartup(&m_gdiplusToken, &gdiplusInput, nullptr) != Gdiplus::Ok)
    {
        AfxMessageBox(L"GDI+를 초기화하지 못했습니다.", MB_ICONERROR);
        return FALSE;
    }

    // 명령줄 일괄 처리: 창을 띄우지 않고 레시피를 적용한 뒤 종료한다.
    if (CommandLineRunner::IsCommandLineMode(__argc, __wargv))
    {
        m_exitCode = CommandLineRunner::Run(__argc, __wargv);
        return FALSE; // ExitInstance의 반환값이 프로세스 종료 코드가 된다
    }

#ifdef _DEBUG
    // Debug 빌드: 이미지 처리 엔진 자체 검증. 실패하면 항목을 보여 준다.
    {
        const std::vector<std::string> failures = ImageProc::RunSelfTest();
        if (failures.empty())
        {
            TRACE(L"ImageProc self-test: all passed\n");
        }
        else
        {
            CString message = L"ImageProc 자체 검증 실패:\n";
            for (const std::string& f : failures)
                message += L"\n- " + CString(f.c_str());
            AfxMessageBox(message, MB_ICONWARNING);
        }
    }
#endif

    {
        CMyPaintDlg dlg;
        m_pMainWnd = &dlg;
        dlg.DoModal();
        m_pMainWnd = nullptr;
    }

    return FALSE;
}

int CMyPaintApp::ExitInstance()
{
    if (m_gdiplusToken != 0)
    {
        Gdiplus::GdiplusShutdown(m_gdiplusToken);
        m_gdiplusToken = 0;
    }
    const int code = CWinApp::ExitInstance();
    return m_exitCode != 0 ? m_exitCode : code;
}
