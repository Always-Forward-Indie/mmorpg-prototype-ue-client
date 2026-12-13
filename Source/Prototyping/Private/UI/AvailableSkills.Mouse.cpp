#include "UI/AvailableSkillsWidget.h"
#include "UI/AvailableSkillsWidget.h"
#include "Prototyping.h"
#include "MyGameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "Gameplay/Skills/PlayerSkillManager.h"
#include "Components/ScrollBox.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"
#include "UI/SkillDragDropOperation.h"
#include "UI/SkillDragVisualWidget.h"
#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Input/Events.h"

FReply UAvailableSkillsWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    // Frame first: focus + header-drag capture. Handled = drag started.
    const FReply FrameReply = Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
    if (FrameReply.IsEventHandled())
    {
        return FrameReply;
    }
    if (bIsVisible && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        // Hide tooltip when clicking anywhere in the available skills window
        HideSkillTooltip();
    }

    // Hide tooltip on right mouse button click as well
    if (bIsVisible && InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
    {
        HideSkillTooltip();
    }

    return FReply::Unhandled();
}

FReply UAvailableSkillsWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const FReply FrameReply = Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
    if (FrameReply.IsEventHandled())
    {
        return FrameReply;
    }
    return FReply::Unhandled();
}

FReply UAvailableSkillsWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const FReply FrameReply = Super::NativeOnMouseMove(InGeometry, InMouseEvent);
    if (FrameReply.IsEventHandled())
    {
        return FrameReply;
    }
    return FReply::Unhandled();
}
