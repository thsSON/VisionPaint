#include "pch.h"
#include "Core/CommandHistory.h"
#include "Core/Dib.h"

CRegionCommand::CRegionCommand(const CRect& rect, std::vector<uint32_t> before, std::vector<uint32_t> after)
    : m_rect(rect), m_before(std::move(before)), m_after(std::move(after))
{
}

CRect CRegionCommand::Undo(EditTarget& target)
{
    target.canvas.WriteRegion(m_rect, m_before);
    return m_rect;
}

CRect CRegionCommand::Redo(EditTarget& target)
{
    target.canvas.WriteRegion(m_rect, m_after);
    return m_rect;
}

size_t CRegionCommand::Bytes() const
{
    return (m_before.size() + m_after.size()) * sizeof(uint32_t);
}

CRect CBackgroundCommand::Undo(EditTarget& target)
{
    target.background = m_before;
    return target.canvas.Bounds();
}

CRect CBackgroundCommand::Redo(EditTarget& target)
{
    target.background = m_after;
    return target.canvas.Bounds();
}

CRect CCanvasReplaceCommand::Apply(EditTarget& target, const Snapshot& snapshot)
{
    // 다시 할당하지 못하면 캔버스를 그대로 둔다. (기록과 캔버스가 어긋나지만 프로그램은 계속 동작)
    VERIFY(target.canvas.Assign(snapshot.width, snapshot.height, snapshot.pixels.data()));
    return target.canvas.Bounds();
}

CRect CCanvasReplaceCommand::Undo(EditTarget& target)
{
    return Apply(target, m_before);
}

CRect CCanvasReplaceCommand::Redo(EditTarget& target)
{
    return Apply(target, m_after);
}

size_t CCanvasReplaceCommand::Bytes() const
{
    return (m_before.pixels.size() + m_after.pixels.size()) * sizeof(uint32_t);
}

void CCommandHistory::Push(std::unique_ptr<IEditCommand> command)
{
    for (const Entry& e : m_redo)
        m_bytes -= e.command->Bytes();
    m_redo.clear();

    m_bytes += command->Bytes();
    m_undo.push_back(Entry{ m_nextId++, std::move(command) });
    Trim();
}

void CCommandHistory::Clear()
{
    m_undo.clear();
    m_redo.clear();
    m_bytes = 0;
    m_baseId = m_nextId++; // 이전 문서의 상태 번호와 겹치지 않게 새 번호를 쓴다
}

bool CCommandHistory::Undo(EditTarget& target, CRect& changed)
{
    if (m_undo.empty())
        return false;

    Entry entry = std::move(m_undo.back());
    m_undo.pop_back();
    changed = entry.command->Undo(target);
    m_redo.push_back(std::move(entry));
    return true;
}

bool CCommandHistory::Redo(EditTarget& target, CRect& changed)
{
    if (m_redo.empty())
        return false;

    Entry entry = std::move(m_redo.back());
    m_redo.pop_back();
    changed = entry.command->Redo(target);
    m_undo.push_back(std::move(entry));
    return true;
}

uint64_t CCommandHistory::StateId() const
{
    return m_undo.empty() ? m_baseId : m_undo.back().id;
}

void CCommandHistory::Trim()
{
    // 가장 최근 작업 하나는 크기와 관계없이 남긴다.
    while (m_undo.size() > 1 && (m_undo.size() > m_maxSteps || m_bytes > m_maxBytes))
    {
        m_bytes -= m_undo.front().command->Bytes();
        m_baseId = m_undo.front().id;
        m_undo.pop_front();
    }
}
