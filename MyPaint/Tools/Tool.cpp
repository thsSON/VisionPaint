#include "pch.h"
#include "Tools/Tool.h"
#include "Core/PaintDocument.h"
#include "Tools/BrushTool.h"
#include "Tools/EraserTool.h"
#include "Tools/FillTool.h"
#include "Tools/PencilTool.h"
#include "Tools/PickerTool.h"
#include "Tools/SelectTool.h"
#include "Tools/ShapeTool.h"

CDC* ToolContext::CanvasDC() const
{
    return CDC::FromHandle(document.Canvas().GetDC());
}

std::unique_ptr<ITool> CreateTool(ToolId id)
{
    switch (id)
    {
    case ToolId::Pencil:    return std::make_unique<CPencilTool>();
    case ToolId::Brush:     return std::make_unique<CBrushTool>();
    case ToolId::Eraser:    return std::make_unique<CEraserTool>();
    case ToolId::Fill:      return std::make_unique<CFillTool>();
    case ToolId::Picker:    return std::make_unique<CPickerTool>();
    case ToolId::Line:      return std::make_unique<CShapeTool>(ShapeKind::Line);
    case ToolId::Rectangle: return std::make_unique<CShapeTool>(ShapeKind::Rectangle);
    case ToolId::Ellipse:   return std::make_unique<CShapeTool>(ShapeKind::Ellipse);
    case ToolId::Select:    return std::make_unique<CSelectTool>();
    }
    ASSERT(FALSE);
    return nullptr;
}

const wchar_t* ToolName(ToolId id)
{
    switch (id)
    {
    case ToolId::Pencil:    return L"연필";
    case ToolId::Brush:     return L"브러시";
    case ToolId::Eraser:    return L"지우개";
    case ToolId::Fill:      return L"채우기";
    case ToolId::Picker:    return L"스포이트";
    case ToolId::Line:      return L"직선";
    case ToolId::Rectangle: return L"사각형";
    case ToolId::Ellipse:   return L"타원";
    case ToolId::Select:    return L"선택";
    }
    return L"";
}
