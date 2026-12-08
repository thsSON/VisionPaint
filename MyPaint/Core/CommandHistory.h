#pragma once

#include <deque>

#include "Core/CanvasBackground.h"

class CDib;

// 명령이 바꿀 수 있는 문서 상태
struct EditTarget
{
    CDib& canvas;
    CanvasBackground& background;
};

// 되돌릴 수 있는 작업 하나 (Command 패턴).
class IEditCommand
{
public:
    virtual ~IEditCommand() = default;

    // 문서에 적용하고, 캔버스에서 다시 그려야 할 영역을 돌려준다.
    virtual CRect Undo(EditTarget& target) = 0;
    virtual CRect Redo(EditTarget& target) = 0;
    virtual size_t Bytes() const = 0;
};

// 사각 영역의 변경 전/후 픽셀만 저장한다. (캔버스 전체 스냅샷보다 메모리를 적게 쓴다)
class CRegionCommand : public IEditCommand
{
public:
    CRegionCommand(const CRect& rect, std::vector<uint32_t> before, std::vector<uint32_t> after);

    CRect Undo(EditTarget& target) override;
    CRect Redo(EditTarget& target) override;
    size_t Bytes() const override;

private:
    CRect m_rect;
    std::vector<uint32_t> m_before;
    std::vector<uint32_t> m_after;
};

// 캔버스 배경 변경
class CBackgroundCommand : public IEditCommand
{
public:
    CBackgroundCommand(const CanvasBackground& before, const CanvasBackground& after)
        : m_before(before), m_after(after) {}

    CRect Undo(EditTarget& target) override;
    CRect Redo(EditTarget& target) override;
    size_t Bytes() const override { return sizeof(*this); }

private:
    CanvasBackground m_before;
    CanvasBackground m_after;
};

// 캔버스 전체 교체 (회전, 크기 조정처럼 크기가 바뀔 수 있는 작업)
class CCanvasReplaceCommand : public IEditCommand
{
public:
    struct Snapshot
    {
        int width = 0;
        int height = 0;
        std::vector<uint32_t> pixels;
    };

    CCanvasReplaceCommand(Snapshot before, Snapshot after)
        : m_before(std::move(before)), m_after(std::move(after)) {}

    CRect Undo(EditTarget& target) override;
    CRect Redo(EditTarget& target) override;
    size_t Bytes() const override;

private:
    static CRect Apply(EditTarget& target, const Snapshot& snapshot);

    Snapshot m_before;
    Snapshot m_after;
};

// 실행 취소/다시 실행 스택. 단계 수와 메모리 총량이 상한을 넘으면 오래된 것부터 버린다.
class CCommandHistory
{
public:
    static constexpr size_t kDefaultMaxBytes = 256u * 1024 * 1024;
    static constexpr size_t kDefaultMaxSteps = 100;

    void Push(std::unique_ptr<IEditCommand> command);
    void Clear();

    bool CanUndo() const { return !m_undo.empty(); }
    bool CanRedo() const { return !m_redo.empty(); }
    bool Undo(EditTarget& target, CRect& changed);
    bool Redo(EditTarget& target, CRect& changed);

    // 현재 상태를 가리키는 번호. 저장 시점의 번호와 비교해 "변경됨"을 판단한다.
    uint64_t StateId() const;

private:
    struct Entry
    {
        uint64_t id;
        std::unique_ptr<IEditCommand> command;
    };

    void Trim();

    std::deque<Entry> m_undo; // back이 가장 최근 작업
    std::deque<Entry> m_redo; // back이 다음에 다시 실행할 작업
    size_t m_bytes = 0;
    uint64_t m_nextId = 1;
    uint64_t m_baseId = 0;    // 실행 취소 스택이 비었을 때의 상태 번호
    size_t m_maxBytes = kDefaultMaxBytes;
    size_t m_maxSteps = kDefaultMaxSteps;
};
