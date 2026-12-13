#include "UI/InventoryWidget.h"
#include "Prototyping.h"
#include "UI/InventorySlotWidget.h"
#include "UI/InventoryCategoryWidget.h"
#include "UI/ItemTooltipWidget.h"
#include "UI/ItemActionMenuWidget.h"
#include "UI/DropQuantityPopupWidget.h"
#include "Gameplay/Items/InventoryManager.h"
#include "Gameplay/Equipment/EquipmentManager.h"
#include "MyGameInstance.h"
#include "Gameplay/Player/PlayerStatsManager.h"
#include "Components/GridPanel.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/WrapBoxSlot.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"

FReply UInventoryWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bIsInventoryVisible)
	{
		return FReply::Unhandled();
	}

	// Frame first: focus broadcast + header-drag capture. Handled = drag started.
	const FReply FrameReply = Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	if (FrameReply.IsEventHandled())
	{
		return FrameReply;
	}

	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		// Close context menu when clicking outside its action rows
		CloseContextMenu();

		// Hide tooltip when clicking anywhere in the inventory window
		HideTooltip();

		// Category popup: outside click closes it, but clicks on the popup
		// itself never reach this widget (separate viewport tree) and clicks
		// on the toggle button are handled by ToggleCategoryFilter.
		if (CategoryFilterWidget && CategoryFilterWidget->IsFilterOpen())
		{
			bool bInsidePopup = false;
			bool bInsideButton = false;
			const FVector2D Screen = InMouseEvent.GetScreenSpacePosition();
			const FGeometry PopupG = CategoryFilterWidget->GetCachedGeometry();
			const FVector2D LocalPopup = PopupG.AbsoluteToLocal(Screen);
			const FVector2D PopupSize = PopupG.GetLocalSize();
			bInsidePopup = (LocalPopup.X >= 0 && LocalPopup.Y >= 0 &&
				LocalPopup.X <= PopupSize.X && LocalPopup.Y <= PopupSize.Y);
			if (CategoryButton)
			{
				const FGeometry ButtonG = CategoryButton->GetCachedGeometry();
				const FVector2D LocalButton = ButtonG.AbsoluteToLocal(Screen);
				const FVector2D ButtonSize = ButtonG.GetLocalSize();
				bInsideButton = (LocalButton.X >= 0 && LocalButton.Y >= 0 &&
					LocalButton.X <= ButtonSize.X && LocalButton.Y <= ButtonSize.Y);
			}
			if (!bInsidePopup && !bInsideButton)
			{
				UE_LOG(LogGameplay, Verbose, TEXT("InventoryWidget: Outside click - closing category filter"));
				CategoryFilterWidget->HideFilter();
			}
		}
	}

	// Hide tooltip on right mouse button click as well
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		HideTooltip();
	}

	return FReply::Unhandled();
}

FReply UInventoryWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Base releases its drag/resize capture. Inventory holds no drag state.
	const FReply FrameReply = Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	if (FrameReply.IsEventHandled())
	{
		return FrameReply;
	}
	return FReply::Unhandled();
}

FReply UInventoryWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Base moves/resizes the frame while captured.
	const FReply FrameReply = Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	if (FrameReply.IsEventHandled())
	{
		if (CategoryFilterWidget && CategoryFilterWidget->IsFilterOpen())
		{
			CloseCategoryFilter();
		}
		return FrameReply;
	}
	return FReply::Unhandled();
}
