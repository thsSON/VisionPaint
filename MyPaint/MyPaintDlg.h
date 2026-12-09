#pragma once

#include "Core/PaintDocument.h"
#include "Tools/Tool.h"
#include "UI/CanvasView.h"
#include "UI/ToolPanel.h"
#include "Vision/HistogramDlg.h"

#include <array>
#include <map>
#include <string>

class CMyPaintDlg : public CDialog
{
public:
    explicit CMyPaintDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_MYPAINT_DIALOG };
#endif

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* pMsg) override;

    // Enter/Esc로 창이 닫히지 않게 막는다. 닫기는 OnClose에서 처리한다.
    void OnOK() override {}
    void OnCancel() override {}

    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg void OnClose();
    afx_msg void OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu);

    afx_msg void OnFileNew();
    afx_msg void OnFileOpen();
    afx_msg void OnFileSave();
    afx_msg void OnFileSaveAs();
    afx_msg void OnAppExit();
    afx_msg void OnEditUndo();
    afx_msg void OnEditRedo();
    afx_msg void OnImageBackgroundColor();
    afx_msg void OnImageTransparentBackground();
    afx_msg void OnImageResize();
    afx_msg void OnImageCrop();
    afx_msg void OnViewZoomIn();
    afx_msg void OnViewZoomOut();
    afx_msg void OnViewZoom100();
    afx_msg void OnViewZoomFit();
    afx_msg void OnEditCut();
    afx_msg void OnEditCopy();
    afx_msg void OnEditPaste();
    afx_msg void OnEditClear();
    afx_msg void OnEditSelectAll();
    afx_msg void OnImageRotateRight();
    afx_msg void OnImageRotateLeft();
    afx_msg void OnImageRotate180();
    afx_msg void OnImageFlipHorizontal();
    afx_msg void OnImageFlipVertical();
    afx_msg void OnVisionFilter(UINT id);
    afx_msg void OnVisionPipeline();
    afx_msg void OnVisionHistogram();
    afx_msg void OnVisionOpenLogFolder();
    afx_msg void OnVisionMultithread();
    afx_msg void OnVisionBenchmark();

    DECLARE_MESSAGE_MAP()

private:
    void SetInitialWindowPlacement();
    void RecalcLayout();
    int Scale(int dip) const;

    void SelectTool(ToolId tool);
    void OnColorPicked();

    void OnDocumentReplaced();
    void OnCanvasEdited();
    void ApplyBackground(const CanvasBackground& background);
    // 캔버스 전체에 이미지 처리 엔진 연산을 적용한다. 실행 취소 기록, 처리 시간 표시까지 맡는다.
    void RunCanvasOperation(const wchar_t* name,
                            const std::function<ImageProc::Image(const ImageProc::ImageView&)>& operation);
    void ShowStatusMessage(const CString& text);
    // 선택 영역 내용을 클립보드에 복사한다.
    bool CopySelection();
    // 문서 내용이 바뀐 뒤(실행 취소, 열기 등) 화면 전체를 맞춘다.
    void RefreshDocumentView();
    void UpdateTitle();
    void UpdateCursorStatus(bool inside, CPoint canvasPt);
    void UpdateCanvasSizeStatus();
    void UpdateZoomStatus();
    void ResizeCanvasTo(CSize size);
    // [비전] 메뉴를 필터 등록부에서 만든다. (필터를 추가해도 이 코드는 바뀌지 않는다)
    void BuildVisionMenu();
    // 그림 파일을 열고 결과를 로그에 남긴다.
    bool OpenDocument(const CString& path);

    // 저장하지 않은 변경이 있으면 저장 여부를 묻는다. 계속 진행해도 되면 true.
    bool ConfirmDiscardChanges();
    bool SaveDocument(bool askPath);
    void ShowError(const CString& message);

    HICON m_hIcon = nullptr;      // 큰 아이콘 (LoadImage로 읽은 공유 리소스, 해제하지 않음)
    HICON m_hSmallIcon = nullptr;
    HACCEL m_hAccel = nullptr;

    CPaintDocument m_document;
    ToolSettings m_toolSettings;
    std::array<std::unique_ptr<ITool>, kToolCount> m_tools;
    ToolId m_currentTool = ToolId::Pencil;
    ToolId m_previousTool = ToolId::Pencil;

    CToolPanel m_toolPanel;
    CCanvasView m_canvas;
    CStatusBarCtrl m_statusBar;
    // 필터별 마지막 파라미터 (다음에 열 때 그대로)
    std::map<std::string, std::vector<int>> m_filterParams;
    CHistogramDlg m_histogramDlg; // 모덜리스, 처음 열 때 만든다
};
