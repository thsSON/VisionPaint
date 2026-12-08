#pragma once

#include "Core/PaintDocument.h"
#include "Tools/Tool.h"
#include "UI/CanvasView.h"
#include "UI/ToolPanel.h"

#include <array>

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
    // 문서 내용이 바뀐 뒤(실행 취소, 열기 등) 화면 전체를 맞춘다.
    void RefreshDocumentView();
    void UpdateTitle();
    void UpdateCursorStatus(bool inside, CPoint canvasPt);
    void UpdateCanvasSizeStatus();

    // 저장하지 않은 변경이 있으면 저장 여부를 묻는다. 계속 진행해도 되면 true.
    bool ConfirmDiscardChanges();
    bool SaveDocument(bool askPath);
    void ShowError(const CString& message);

    HICON m_hIcon = nullptr;
    HACCEL m_hAccel = nullptr;

    CPaintDocument m_document;
    ToolSettings m_toolSettings;
    std::array<std::unique_ptr<ITool>, kToolCount> m_tools;
    ToolId m_currentTool = ToolId::Pencil;
    ToolId m_previousTool = ToolId::Pencil;

    CToolPanel m_toolPanel;
    CCanvasView m_canvas;
    CStatusBarCtrl m_statusBar;
};
