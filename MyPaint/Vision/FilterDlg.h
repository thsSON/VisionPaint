#pragma once

#include "ImageProc/Filter.h"

#include <memory>
#include <vector>

class CFilterSession;

// 필터 파라미터 대화 상자. 필터의 ParamSpec 목록으로 컨트롤을 만든다.
//   값 파라미터 → 이름 + 슬라이더 + 숫자 입력, 플래그 → 체크 상자
// 그래서 필터를 새로 추가해도 이 대화 상자는 고치지 않는다.
//
// 값을 바꿀 때마다 캔버스에 바로 미리보기하고 처리 시간과 자동으로 정해진 값(Otsu T 등)을 보여 준다.
// 확인/취소 뒤의 확정과 되돌리기는 호출한 쪽이 세션으로 한다.
class CFilterDlg : public CDialog
{
public:
    CFilterDlg(ImageProc::FilterBase& filter, CFilterSession& session, const CString& targetText, CWnd* parent);

protected:
    BOOL OnInitDialog() override;
    BOOL OnCommand(WPARAM wParam, LPARAM lParam) override;

    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnPreviewToggled();

    DECLARE_MESSAGE_MAP()

private:
    struct Row
    {
        size_t param;
        std::unique_ptr<CStatic> label;
        std::unique_ptr<CSliderCtrl> slider;
        std::unique_ptr<CEdit> edit;
        std::unique_ptr<CButton> check; // 플래그
    };

    void CreateRows();
    // 컨트롤 값 → 필터. 바뀌었으면 미리보기.
    void OnValueChanged(size_t rowIndex, int value);
    // 필터 값 → 컨트롤 (자동 값 표시, 사용 가능 여부 포함)
    void SyncControls();
    void RunPreview();
    bool PreviewEnabled() const;

    ImageProc::FilterBase& m_filter;
    CFilterSession& m_session;
    CString m_targetText;
    std::vector<Row> m_rows;
    bool m_updating = false;
};
