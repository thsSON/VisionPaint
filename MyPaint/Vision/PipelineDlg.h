#pragma once

#include "ImageProc/Pipeline.h"

class CFilterSession;

// 파이프라인(레시피) 대화 상자.
//   - 레시피 문자열을 직접 고치거나, 목록에서 단계를 추가/삭제/순서 변경/파라미터 편집 (둘은 항상 같은 내용)
//   - 캔버스에서 전체 결과를 미리보기하고 단계별 처리 시간과 자동 값(Otsu T)을 보여 준다
//   - .recipe 파일(UTF-8 텍스트 한 줄)로 저장/불러오기
// 적용(확인) 뒤의 확정은 호출한 쪽이 세션과 Pipeline()으로 한다.
class CPipelineDlg : public CDialog
{
public:
    CPipelineDlg(CFilterSession& session, CWnd* parent);

    ImageProc::Pipeline& Pipeline() { return m_pipeline; }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;

    afx_msg void OnRecipeChanged();
    afx_msg void OnAdd();
    afx_msg void OnEdit();
    afx_msg void OnRemove();
    afx_msg void OnMoveUp();
    afx_msg void OnMoveDown();
    afx_msg void OnLoad();
    afx_msg void OnSave();
    afx_msg void OnPreviewToggled();
    afx_msg void OnStepsDoubleClick(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnStepsSelectionChanged(NMHDR* pNMHDR, LRESULT* pResult);
    DECLARE_MESSAGE_MAP()

private:
    CListCtrl& Steps();
    int SelectedStep();
    // 단계 목록이 바뀐 뒤: 레시피 문자열, 목록, 미리보기를 맞춘다.
    void OnStepsEdited(int selectStep);
    void SetRecipeText(const CString& text);
    void RefreshList(int selectStep);
    void UpdateButtons();
    void RunPreview();

    CFilterSession& m_session;
    ImageProc::Pipeline m_pipeline;
    std::vector<ImageProc::Pipeline::StepResult> m_results;
    bool m_recipeValid = true;
    bool m_updating = false;
};
