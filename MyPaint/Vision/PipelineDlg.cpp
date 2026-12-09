#include "pch.h"
#include "Vision/PipelineDlg.h"
#include "ImageProc/FilterRegistry.h"
#include "Vision/FilterDlg.h"
#include "Vision/FilterSession.h"
#include "Vision/VisionSettings.h"
#include "Resource.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    // 다음에 열 때 마지막 레시피와 미리보기 설정을 유지한다.
    CString g_lastRecipe = L"grayscale, gaussian, threshold:otsu";
    bool g_previewEnabled = true;

    enum Column
    {
        kColumnIndex,
        kColumnFilter,
        kColumnParams,
        kColumnTime,
    };

    CString FromUtf8(const std::string& text)
    {
        return CString(CA2W(text.c_str(), CP_UTF8));
    }

    std::string ToUtf8(const CString& text)
    {
        return std::string(CW2A(text, CP_UTF8));
    }

    const wchar_t* kFileFilter = L"레시피 파일 (*.recipe)|*.recipe|텍스트 파일 (*.txt)|*.txt|모든 파일 (*.*)|*.*||";
}

BEGIN_MESSAGE_MAP(CPipelineDlg, CDialog)
    ON_EN_CHANGE(IDC_PIPE_RECIPE, &CPipelineDlg::OnRecipeChanged)
    ON_BN_CLICKED(IDC_PIPE_ADD, &CPipelineDlg::OnAdd)
    ON_BN_CLICKED(IDC_PIPE_EDIT, &CPipelineDlg::OnEdit)
    ON_BN_CLICKED(IDC_PIPE_REMOVE, &CPipelineDlg::OnRemove)
    ON_BN_CLICKED(IDC_PIPE_UP, &CPipelineDlg::OnMoveUp)
    ON_BN_CLICKED(IDC_PIPE_DOWN, &CPipelineDlg::OnMoveDown)
    ON_BN_CLICKED(IDC_PIPE_LOAD, &CPipelineDlg::OnLoad)
    ON_BN_CLICKED(IDC_PIPE_SAVE, &CPipelineDlg::OnSave)
    ON_BN_CLICKED(IDC_PIPE_PREVIEW, &CPipelineDlg::OnPreviewToggled)
    ON_NOTIFY(NM_DBLCLK, IDC_PIPE_STEPS, &CPipelineDlg::OnStepsDoubleClick)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_PIPE_STEPS, &CPipelineDlg::OnStepsSelectionChanged)
END_MESSAGE_MAP()

CPipelineDlg::CPipelineDlg(CFilterSession& session, CWnd* parent)
    : CDialog(IDD_PIPELINE, parent), m_session(session)
{
}

CListCtrl& CPipelineDlg::Steps()
{
    return *static_cast<CListCtrl*>(GetDlgItem(IDC_PIPE_STEPS));
}

BOOL CPipelineDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    // 단계 목록 열 (폭은 목록 너비에 맞춰 나눈다)
    CListCtrl& list = Steps();
    list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    CRect rect;
    list.GetClientRect(&rect);
    const int w = rect.Width() - ::GetSystemMetrics(SM_CXVSCROLL);
    list.InsertColumn(kColumnIndex, L"#", LVCFMT_RIGHT, w * 8 / 100);
    list.InsertColumn(kColumnFilter, L"필터", LVCFMT_LEFT, w * 36 / 100);
    list.InsertColumn(kColumnParams, L"파라미터", LVCFMT_LEFT, w * 30 / 100);
    list.InsertColumn(kColumnTime, L"처리 시간", LVCFMT_RIGHT, w - w * 74 / 100);

    // 추가할 필터 목록 (등록부 순서)
    auto* combo = static_cast<CComboBox*>(GetDlgItem(IDC_PIPE_FILTER));
    for (const ImageProc::FilterInfo& info : ImageProc::FilterRegistry::Instance().Filters())
        combo->AddString(info.displayName.c_str());
    combo->SetCurSel(0);

    CheckDlgButton(IDC_PIPE_PREVIEW, g_previewEnabled ? BST_CHECKED : BST_UNCHECKED);
    CString info;
    info.Format(L"대상: %s", m_session.TargetText().GetString());
    SetDlgItemText(IDC_PIPE_INFO, info);

    // 마지막 레시피로 시작 (EN_CHANGE → 해석 → 목록, 미리보기)
    SetDlgItemText(IDC_PIPE_RECIPE, g_lastRecipe);
    OnRecipeChanged();

    auto* edit = static_cast<CEdit*>(GetDlgItem(IDC_PIPE_RECIPE));
    edit->SetFocus();
    edit->SetSel(0, -1);
    return FALSE;
}

void CPipelineDlg::OnRecipeChanged()
{
    if (m_updating)
        return;
    CString text;
    GetDlgItemText(IDC_PIPE_RECIPE, text);

    ImageProc::Pipeline parsed;
    std::string error;
    m_recipeValid = parsed.Parse(ToUtf8(text), error);
    if (!m_recipeValid)
    {
        // 고치는 중에는 마지막으로 올바르던 단계와 미리보기를 그대로 둔다.
        SetDlgItemText(IDC_PIPE_ERROR, L"⚠ " + FromUtf8(error));
        return;
    }
    SetDlgItemText(IDC_PIPE_ERROR, L"");
    m_pipeline.Steps() = std::move(parsed.Steps());
    RefreshList(SelectedStep());
    RunPreview();
}

void CPipelineDlg::SetRecipeText(const CString& text)
{
    m_updating = true;
    SetDlgItemText(IDC_PIPE_RECIPE, text);
    m_updating = false;
    m_recipeValid = true;
    SetDlgItemText(IDC_PIPE_ERROR, L"");
}

void CPipelineDlg::OnStepsEdited(int selectStep)
{
    SetRecipeText(FromUtf8(m_pipeline.ToRecipe()));
    RefreshList(selectStep);
    RunPreview();
}

int CPipelineDlg::SelectedStep()
{
    if (GetSafeHwnd() == nullptr)
        return -1;
    return Steps().GetNextItem(-1, LVNI_SELECTED);
}

void CPipelineDlg::RefreshList(int selectStep)
{
    CListCtrl& list = Steps();
    list.SetRedraw(FALSE);
    list.DeleteAllItems();
    const auto& steps = m_pipeline.Steps();
    for (size_t i = 0; i < steps.size(); ++i)
    {
        CString index;
        index.Format(L"%zu", i + 1);
        const int item = list.InsertItem(static_cast<int>(i), index);
        list.SetItemText(item, kColumnFilter, steps[i]->DisplayName().c_str());
        const std::string params = steps[i]->ParamsToString();
        list.SetItemText(item, kColumnParams, params.empty() ? CString(L"(기본값)") : FromUtf8(params));
    }
    if (!steps.empty())
    {
        const int select = (std::max)(0, (std::min)(selectStep, static_cast<int>(steps.size()) - 1));
        list.SetItemState(select, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        list.EnsureVisible(select, FALSE);
    }
    list.SetRedraw(TRUE);
    list.Invalidate();
    UpdateButtons();
}

void CPipelineDlg::UpdateButtons()
{
    const int selected = SelectedStep();
    const int count = static_cast<int>(m_pipeline.Steps().size());
    const bool valid = selected >= 0 && selected < count; // 목록을 다시 만드는 중에는 잠시 어긋날 수 있다
    GetDlgItem(IDC_PIPE_EDIT)->EnableWindow(valid && !m_pipeline.Steps()[static_cast<size_t>(selected)]->Params().empty());
    GetDlgItem(IDC_PIPE_REMOVE)->EnableWindow(selected >= 0);
    GetDlgItem(IDC_PIPE_UP)->EnableWindow(selected > 0);
    GetDlgItem(IDC_PIPE_DOWN)->EnableWindow(selected >= 0 && selected + 1 < count);
}

void CPipelineDlg::RunPreview()
{
    CListCtrl& list = Steps();
    for (int i = 0; i < list.GetItemCount(); ++i)
        list.SetItemText(i, kColumnTime, L"");

    CString info;
    if (IsDlgButtonChecked(IDC_PIPE_PREVIEW) != BST_CHECKED)
    {
        m_session.Restore();
        info.Format(L"대상: %s · 미리보기 꺼짐 (적용을 누르면 처리)", m_session.TargetText().GetString());
        SetDlgItemText(IDC_PIPE_INFO, info);
        return;
    }

    CWaitCursor wait;
    double total = 0;
    try
    {
        const int threads = VisionSettings::Threads();
        total = m_session.Apply([this, threads](const ImageProc::ImageView& src, const ImageProc::ImageView& dst,
                                                const ImageProc::Rect& roi) {
            m_results = m_pipeline.Run(src, dst, roi, threads);
        });
    }
    catch (const std::bad_alloc&)
    {
        m_session.Restore();
        SetDlgItemText(IDC_PIPE_INFO, L"메모리가 부족해 미리보기를 만들지 못했습니다.");
        return;
    }

    for (size_t i = 0; i < m_results.size() && static_cast<int>(i) < list.GetItemCount(); ++i)
    {
        CString time;
        time.Format(L"%.1f ms", m_results[i].ms);
        if (!m_results[i].autoInfo.empty())
            time = FromUtf8(m_results[i].autoInfo) + L"  " + time;
        list.SetItemText(static_cast<int>(i), kColumnTime, time);
    }
    if (m_pipeline.Empty())
        info.Format(L"대상: %s · 단계가 없습니다", m_session.TargetText().GetString());
    else
        info.Format(L"대상: %s · 전체 %.1f ms (단계 %zu개)", m_session.TargetText().GetString(), total,
                    m_pipeline.Steps().size());
    SetDlgItemText(IDC_PIPE_INFO, info);
}

void CPipelineDlg::OnAdd()
{
    const int index = static_cast<CComboBox*>(GetDlgItem(IDC_PIPE_FILTER))->GetCurSel();
    const auto& filters = ImageProc::FilterRegistry::Instance().Filters();
    if (index < 0 || index >= static_cast<int>(filters.size()))
        return;
    // 선택한 단계 바로 뒤에 넣는다 (선택이 없으면 끝)
    auto& steps = m_pipeline.Steps();
    const int selected = SelectedStep();
    const int position = selected >= 0 ? selected + 1 : static_cast<int>(steps.size());
    steps.insert(steps.begin() + position, filters[static_cast<size_t>(index)].create());
    OnStepsEdited(position);
}

void CPipelineDlg::OnEdit()
{
    const int selected = SelectedStep();
    if (selected < 0)
        return;
    ImageProc::FilterBase& step = *m_pipeline.Steps()[static_cast<size_t>(selected)];
    if (step.Params().empty())
        return;
    CString title;
    title.Format(L"파이프라인 %d번째 단계 (미리보기는 파이프라인 창에서)", selected + 1);
    CFilterDlg dialog(step, nullptr, title, this);
    if (dialog.DoModal() == IDOK)
        OnStepsEdited(selected);
}

void CPipelineDlg::OnRemove()
{
    const int selected = SelectedStep();
    if (selected < 0)
        return;
    auto& steps = m_pipeline.Steps();
    steps.erase(steps.begin() + selected);
    OnStepsEdited(selected);
}

void CPipelineDlg::OnMoveUp()
{
    const int selected = SelectedStep();
    if (selected <= 0)
        return;
    auto& steps = m_pipeline.Steps();
    std::swap(steps[static_cast<size_t>(selected)], steps[static_cast<size_t>(selected - 1)]);
    OnStepsEdited(selected - 1);
}

void CPipelineDlg::OnMoveDown()
{
    const int selected = SelectedStep();
    auto& steps = m_pipeline.Steps();
    if (selected < 0 || selected + 1 >= static_cast<int>(steps.size()))
        return;
    std::swap(steps[static_cast<size_t>(selected)], steps[static_cast<size_t>(selected + 1)]);
    OnStepsEdited(selected + 1);
}

void CPipelineDlg::OnLoad()
{
    CFileDialog dialog(TRUE, L"recipe", nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY, kFileFilter, this);
    if (dialog.DoModal() != IDOK)
        return;

    CStringA bytes;
    try
    {
        CFile file(dialog.GetPathName(), CFile::modeRead | CFile::shareDenyWrite);
        const ULONGLONG length = file.GetLength();
        if (length > 64 * 1024)
        {
            AfxMessageBox(L"레시피 파일이 너무 큽니다 (64KB 초과).", MB_ICONWARNING);
            return;
        }
        const UINT size = static_cast<UINT>(length);
        file.Read(bytes.GetBuffer(static_cast<int>(size)), size);
        bytes.ReleaseBuffer(static_cast<int>(size));
    }
    catch (CFileException* e)
    {
        e->Delete();
        AfxMessageBox(L"레시피 파일을 읽지 못했습니다.", MB_ICONERROR);
        return;
    }

    // UTF-8 (BOM 허용). 빈 줄과 #으로 시작하는 줄(주석)은 건너뛰고, 여러 줄이면 쉼표로 잇는다.
    std::string text(bytes.GetString(), static_cast<size_t>(bytes.GetLength()));
    if (text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0)
        text.erase(0, 3);
    CString recipe;
    int start = 0;
    const CString all = FromUtf8(text);
    while (start <= all.GetLength())
    {
        int end = all.Find(L'\n', start);
        if (end < 0)
            end = all.GetLength();
        CString line = all.Mid(start, end - start);
        line.Trim();
        if (!line.IsEmpty() && line[0] != L'#')
            recipe += (recipe.IsEmpty() ? L"" : L", ") + line;
        start = end + 1;
    }
    SetDlgItemText(IDC_PIPE_RECIPE, recipe); // EN_CHANGE로 해석, 오류면 표시
}

void CPipelineDlg::OnSave()
{
    if (!m_recipeValid)
    {
        AfxMessageBox(L"레시피에 오류가 있어 저장할 수 없습니다.", MB_ICONWARNING);
        return;
    }
    CFileDialog dialog(FALSE, L"recipe", L"inspection.recipe", OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST, kFileFilter, this);
    if (dialog.DoModal() != IDOK)
        return;
    const std::string line = m_pipeline.ToRecipe() + "\r\n";
    try
    {
        CFile file(dialog.GetPathName(), CFile::modeCreate | CFile::modeWrite | CFile::shareDenyWrite);
        file.Write(line.data(), static_cast<UINT>(line.size()));
    }
    catch (CFileException* e)
    {
        e->Delete();
        AfxMessageBox(L"레시피 파일을 저장하지 못했습니다.", MB_ICONERROR);
    }
}

void CPipelineDlg::OnPreviewToggled()
{
    g_previewEnabled = IsDlgButtonChecked(IDC_PIPE_PREVIEW) == BST_CHECKED;
    RunPreview();
}

void CPipelineDlg::OnStepsDoubleClick(NMHDR* /*pNMHDR*/, LRESULT* pResult)
{
    OnEdit();
    *pResult = 0;
}

void CPipelineDlg::OnStepsSelectionChanged(NMHDR* /*pNMHDR*/, LRESULT* pResult)
{
    UpdateButtons();
    *pResult = 0;
}

void CPipelineDlg::OnOK()
{
    if (!m_recipeValid)
    {
        CString error;
        GetDlgItemText(IDC_PIPE_ERROR, error);
        AfxMessageBox(L"레시피를 고친 뒤 적용하세요.\n\n" + error, MB_ICONWARNING);
        GetDlgItem(IDC_PIPE_RECIPE)->SetFocus();
        return;
    }
    GetDlgItemText(IDC_PIPE_RECIPE, g_lastRecipe);
    CDialog::OnOK();
}
