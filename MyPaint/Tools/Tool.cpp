#include "pch.h"
#include "Tools/Tool.h"
#include "Core/PaintDocument.h"
#include "Tools/BrushTool.h"
#include "Tools/EraserTool.h"
#include "Tools/FillTool.h"
#include "Tools/PencilTool.h"
#include "Tools/PickerTool.h"
#include "Tools/SelectTool.h"
#include "Tools/TextTool.h"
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
    case ToolId::RoundRect: return std::make_unique<CShapeTool>(ShapeKind::RoundRect);
    case ToolId::Triangle:  return std::make_unique<CShapeTool>(ShapeKind::Triangle);
    case ToolId::RightTriangle: return std::make_unique<CShapeTool>(ShapeKind::RightTriangle);
    case ToolId::Diamond:   return std::make_unique<CShapeTool>(ShapeKind::Diamond);
    case ToolId::Arrow:     return std::make_unique<CShapeTool>(ShapeKind::Arrow);
    case ToolId::Text:      return std::make_unique<CTextTool>();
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
    case ToolId::RoundRect: return L"둥근 사각형";
    case ToolId::Triangle:  return L"삼각형";
    case ToolId::RightTriangle: return L"직각 삼각형";
    case ToolId::Diamond:   return L"마름모";
    case ToolId::Arrow:     return L"화살표";
    case ToolId::Text:      return L"텍스트";
    }
    return L"";
}
