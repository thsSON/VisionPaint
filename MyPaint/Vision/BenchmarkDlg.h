#pragma once

#include "ImageProc/ImageView.h"

#include <vector>

// 단일/멀티 스레드 벤치마크. 지금 그림(선택 영역이 있으면 그 부분)의 사본으로 등록된 필터마다
// 1 스레드와 N 스레드 처리 시간을 재고, 두 결과가 픽셀 단위로 같은지 확인한다. 캔버스는 바꾸지 않는다.
class CBenchmarkDlg : public CDialog
{
public:
    CBenchmarkDlg(ImageProc::Image&& image, const CString& targetText, CWnd* parent);

protected:
    BOOL OnInitDialog() override;
    afx_msg LRESULT OnStartBenchmark(WPARAM, LPARAM);
    afx_msg void OnRun();
    afx_msg void OnCopy();
    DECLARE_MESSAGE_MAP()

private:
    struct Row
    {
        CString name;
        double singleMs = 0;
        double multiMs = 0;
        bool identical = true;
    };

    void Run();
    void AddRow(const Row& row);

    ImageProc::Image m_image;
    CString m_targetText;
    int m_threads = 1;
    std::vector<Row> m_rows;
};
