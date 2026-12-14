#include "UI/HarvestLootWidget.h"
#include "Prototyping.h"
#include "MyGameInstance.h"
#include "Audio/AudioManager.h"
#include "Components/ScrollBox.h"
#include "Components/WrapBox.h"
#include "Components/WrapBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "UI/HarvestLootItemWidget.h"
#include "UI/ItemTooltipWidget.h"
#include "Engine/Engine.h"
#include "Gameplay/Items/HarvestManager.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"

void UHarvestLootWidget::CreateLootItemWidgets()
{
	if (!WrapBox_LootItems || !LootItemWidgetClass)
	{
		UE_LOG(LogGameplay, Error, TEXT("HarvestLootWidget: Missing required components for creating loot widgets"));
		return;
	}

	// Clear existing widgets
	WrapBox_LootItems->ClearChildren();
	LootItemWidgets.Empty();

	// Grid of squares
	WrapBox_LootItems->SetInnerSlotPadding(FVector2D(SlotGap, SlotGap));

	// Create widgets for each loot item
	for (const FHarvestItemStruct& LootItem : CurrentLootItems)
	{
		UHarvestLootItemWidget* ItemWidget = CreateWidget<UHarvestLootItemWidget>(GetOwningPlayer(), LootItemWidgetClass);
		if (ItemWidget)
		{
			// Set item data
			ItemWidget->SetItemData(LootItem);
			
			// Bind pickup event
			ItemWidget->OnItemPickupRequested.AddDynamic(this, &UHarvestLootWidget::OnItemPickupRequested);
			
			// Bind hover events for tooltip
			ItemWidget->OnItemHovered.AddDynamic(this, &UHarvestLootWidget::OnItemHovered);
			
			// Grid of squares in WrapBox
			if (UWrapBoxSlot* WrapSlot = WrapBox_LootItems->AddChildToWrapBox(ItemWidget))
			{
				WrapSlot->SetPadding(FMargin(SlotGap));
				WrapSlot->SetHorizontalAlignment(HAlign_Left);
				WrapSlot->SetVerticalAlignment(VAlign_Top);
				WrapSlot->SetFillEmptySpace(false);
			}
			
			LootItemWidgets.Add(ItemWidget);
		}
	}

	UE_LOG(LogGameplay, Verbose, TEXT("HarvestLootWidget: Created %d loot item widgets using Grid layout"),
		LootItemWidgets.Num());

	// Global button sounds on freshly built rows (idempotent, null-safe).
	if (UMyGameInstance* AudioGI = Cast<UMyGameInstance>(GetGameInstance()))
	{
		if (AudioGI->AudioManager)
		{
			AudioGI->AudioManager->ApplyButtonSoundsToSubtree(WrapBox_LootItems);
		}
	}
}

void UHarvestLootWidget::UpdateItemCountDisplay()
{
	if (TextBlock_ItemCount)
	{
		FString CountText = FString::Printf(TEXT("Items: %d"), CurrentLootItems.Num());
		TextBlock_ItemCount->SetText(FText::FromString(CountText));
	}

	// Enable/disable pickup all button based on item count
	if (Button_PickupAll)
	{
		Button_PickupAll->SetIsEnabled(CurrentLootItems.Num() > 0);
	}
}

