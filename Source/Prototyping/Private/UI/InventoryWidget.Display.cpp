#include "UI/InventoryWidget.h"
#include "Prototyping.h"
#include "Audio/AudioManager.h"
#include "UI/InventorySlotWidget.h"
#include "Services/LocalizationSubsystem.h"
#include "UI/ItemTooltipWidget.h"
#include "UI/ItemActionMenuWidget.h"
#include "UI/DropQuantityPopupWidget.h"
#include "Gameplay/Items/InventoryManager.h"
#include "Gameplay/Equipment/EquipmentManager.h"
#include "Utils/NetCore/InventoryQuery.h"
#include "Utils/NetCore/InventoryGridRule.h"
#include "Utils/NetCore/InventorySelectionRule.h"
#include "Utils/NetCore/InventoryCategoryRule.h"
#include "MyGameInstance.h"
#include "Gameplay/Player/PlayerStatsManager.h"
#include "Components/GridPanel.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/WrapBoxSlot.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"

void UInventoryWidget::UpdateInventoryDisplay(const FCharacterInventoryStruct& Inventory)
{	// Preserve an open tooltip across the rebuild: rows may reorder between
	// snapshots, so re-resolve the shown item by instance id in the new
	// array; hide it when the row is gone. Without this the tooltip keeps
	// showing the pre-refresh item while the grid underneath has moved on.
	int32 OpenTooltipInstanceId = 0;
	if (ItemTooltipWidget && ItemTooltipWidget->IsVisible())
	{
		OpenTooltipInstanceId = ItemTooltipWidget->GetCurrentItem().id;
	}

	CurrentInventory = Inventory;

	// Server cap drives how many empty cells exist (0 = keep local size).
	SyncGridToCapacity();

	// Clear all slots first so dropped items don't leave stale visuals
	for (int32 i = 0; i < InventorySlots.Num(); i++)
	{
		ClearSlot(i);
	}

	// Fill slots from the view list (search filter + sort applied);
	// items with itemId == 0 are placeholders - skip them
	const TArray<FInventoryItemStruct> DisplayItems = BuildDisplayList();
	for (int32 i = 0; i < DisplayItems.Num() && i < InventorySlots.Num(); i++)
	{
		if (DisplayItems[i].itemId > 0)
		{
			UpdateSlot(i, DisplayItems[i]);
		}
		// else: slot already cleared above
	}

	// "New loot" diff over ALL rows (not the filtered view: typing in
	// search must not re-badge everything on clear). Gone rows are
	// forgotten; re-looted rows mint fresh instance ids, so they badge
	// again — exactly once per genuine arrival.
	TSet<int32> PresentIds;
	PresentIds.Reserve(CurrentInventory.items.Num());
	for (const FInventoryItemStruct& Item : CurrentInventory.items)
	{
		if (Item.id > 0) PresentIds.Add(Item.id);
	}
	if (!bNewTrackingSeeded)
	{
		bNewTrackingSeeded = true;
	}
	else
	{
		for (int32 Id : PresentIds)
		{
			if (!KnownInstanceIds.Contains(Id)) NewInstanceIds.Add(Id);
		}
		for (int32 Known : KnownInstanceIds)
		{
			if (!PresentIds.Contains(Known)) NewInstanceIds.Remove(Known);
		}
	}
	KnownInstanceIds = MoveTemp(PresentIds);

	for (int32 i = 0; i < InventorySlots.Num(); i++)
	{
		UInventorySlotWidget* SlotWidget = GetSlotWidget(i);
		if (SlotWidget && SlotWidget->HasItem())
		{
			SlotWidget->SetNewBadge(NewInstanceIds.Contains(SlotWidget->GetItemData().id));
		}
	}

	// Re-resolve LMB selection by instance id (rows may reorder/resize
	// between snapshots; a gone row clears the highlight instead of lying).
	if (SelectedInstanceId > 0)
	{
		int32 FoundIndex = INDEX_NONE;
		for (int32 i = 0; i < InventorySlots.Num(); ++i)
		{
			UInventorySlotWidget* SlotWidget = InventorySlots[i];
			if (SlotWidget && SlotWidget->HasItem() && SlotWidget->GetItemData().id == SelectedInstanceId)
			{
				FoundIndex = i;
				break;
			}
		}
		SelectedSlotIndex = FoundIndex;
		if (FoundIndex == INDEX_NONE)
		{
			SelectedInstanceId = 0;
		}
		else
		{
			for (int32 i = 0; i < InventorySlots.Num(); ++i)
			{
				if (UInventorySlotWidget* SlotWidget = InventorySlots[i])
				{
					SlotWidget->SetSlotSelected(i == FoundIndex);
				}
			}
		}
	}
	else
	{
		SelectedSlotIndex = INDEX_NONE;
	}

	// Update inventory statistics
	UpdateInventoryStats();

	if (OpenTooltipInstanceId > 0)
	{
		bool bFound = false;
		for (int32 i = 0; i < InventorySlots.Num(); ++i)
		{
			UInventorySlotWidget* SlotWidget = GetSlotWidget(i);
			if (SlotWidget && SlotWidget->HasItem() && SlotWidget->GetItemData().id == OpenTooltipInstanceId)
			{
				FVector2D MousePosition = FVector2D::ZeroVector;
				if (GetWorld() && GetWorld()->GetFirstPlayerController())
				{
					GetWorld()->GetFirstPlayerController()->GetMousePosition(MousePosition.X, MousePosition.Y);
				}
				HoveredSlotIndex = i;
				ShowTooltip(SlotWidget->GetItemData(), MousePosition);
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			HoveredSlotIndex = -1;
			HideTooltip();
		}
	}

	UE_LOG(LogGameplay, Verbose, TEXT("InventoryWidget: Updated display with %d items"), Inventory.items.Num());
}

void UInventoryWidget::SetInventorySize(int32 Rows, int32 Columns)
{
	InventoryRows = FMath::Max(1, Rows);
	InventoryColumns = FMath::Max(1, Columns);

	// Explicit resize drops view-local selection (widgets are rebuilt).
	SelectedSlotIndex = INDEX_NONE;
	SelectedInstanceId = 0;

	// Recreate grid with new size
	CreateInventoryGrid();

	UE_LOG(LogGameplay, Log, TEXT("InventoryWidget: Set inventory size to %dx%d"), InventoryRows, InventoryColumns);
}

void UInventoryWidget::SyncGridToCapacity()
{
	const int32 Columns = FMath::Max(1, InventoryColumns);
	InventoryColumns = Columns;

	const int32 FallbackTotal = FMath::Max(1, InventoryRows * Columns);
	const int32 Desired = FInventoryGridRule::DesiredTotal(CurrentInventory.maxSlots, FallbackTotal);
	const int32 DesiredRows = FInventoryGridRule::RowsForTotal(Desired, Columns);

	// Converged when rows match and widgets already exist (total may exceed
	// Desired by a partial row — those are plain empty cells, not a resize).
	if (InventoryRows == DesiredRows && InventorySlots.Num() == InventoryRows * Columns)
	{
		return;
	}

	InventoryRows = DesiredRows;
	CreateInventoryGrid();

	UE_LOG(LogGameplay, Log, TEXT("InventoryWidget: Synced grid to capacity maxSlots=%d -> %dx%d (%d cells)"),
		CurrentInventory.maxSlots, InventoryRows, InventoryColumns, InventorySlots.Num());
}

void UInventoryWidget::SetInventoryVisible(bool bVisible)
{
	bIsInventoryVisible = bVisible;
	SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Hidden);

	if (bVisible)
	{
		Raise();
	}

	if (!bVisible)
	{
		HideTooltip();
		CloseContextMenu();
		CloseCategoryFilter();
	}

	// �� ��������� �������� ����� - ��� ������ UIManager
	// ���������� UIManager �� ��������� ���������
	OnInventoryVisibilityChanged.Broadcast(bVisible);

	// Hide tooltip when inventory is hidden
	if (!bVisible)
	{
		HideTooltip();
	}

	UE_LOG(LogGameplay, Verbose, TEXT("InventoryWidget: Set visibility to %s"), bVisible ? TEXT("Visible") : TEXT("Hidden"));
}

void UInventoryWidget::ToggleInventory()
{
	SetInventoryVisible(!bIsInventoryVisible);
}

bool UInventoryWidget::IsInventoryVisible() const
{
	return bIsInventoryVisible;
}

void UInventoryWidget::CreateInventoryGrid()
{
	if (!InventoryWrap || !InventorySlotWidgetClass)
	{
		UE_LOG(LogGameplay, Error, TEXT("InventoryWidget: Cannot create wrap - missing components"));
		return;
	}

	ClearInventoryGrid();

	// ��������� WrapBox
	InventoryWrap->SetExplicitWrapSize(false); // = Use Allotted Width
	InventoryWrap->SetInnerSlotPadding(FVector2D(SlotGap, SlotGap)); // ������� ����� ��������

	const int32 TotalSlots = GetTotalSlots();
	InventorySlots.Reserve(TotalSlots);

	for (int32 Index = 0; Index < TotalSlots; ++Index)
	{
		UInventorySlotWidget* SlotWidget = CreateWidget<UInventorySlotWidget>(this, InventorySlotWidgetClass);
		if (!SlotWidget) continue;

		SlotWidget->InitializeSlot(Index);

		SlotWidget->OnSlotClicked.AddDynamic(this, &UInventoryWidget::OnSlotClicked);
		SlotWidget->OnSlotRightClicked.AddDynamic(this, &UInventoryWidget::OnSlotRightClicked);
		SlotWidget->OnSlotHovered.AddDynamic(this, &UInventoryWidget::OnSlotHovered);

		if (UWrapBoxSlot* W = InventoryWrap->AddChildToWrapBox(SlotWidget))
		{
			W->SetPadding(FMargin(SlotGap));
			W->SetHorizontalAlignment(HAlign_Left);
			W->SetVerticalAlignment(VAlign_Top);
			W->SetFillEmptySpace(false); // ����-��������� �����, �� �����������
		}

		InventorySlots.Add(SlotWidget);
	}

	UE_LOG(LogGameplay, Verbose, TEXT("InventoryWidget: Created %d inventory slots (WrapBox)"), InventorySlots.Num());

	// Global button sounds on freshly built slots (idempotent, null-safe).
	if (UMyGameInstance* AudioGI = Cast<UMyGameInstance>(GetGameInstance()))
	{
		if (AudioGI->AudioManager && InventoryWrap)
		{
			AudioGI->AudioManager->ApplyButtonSoundsToSubtree(InventoryWrap);
		}
	}

	// Update stats after creating grid
	UpdateInventoryStats();
}

void UInventoryWidget::ClearInventoryGrid()
{
	if (InventoryWrap) InventoryWrap->ClearChildren();
	InventorySlots.Empty();
}

UInventorySlotWidget* UInventoryWidget::GetSlotWidget(int32 SlotIndex) const
{
	if (SlotIndex >= 0 && SlotIndex < InventorySlots.Num())
	{
		return InventorySlots[SlotIndex];
	}
	return nullptr;
}

void UInventoryWidget::UpdateSlot(int32 SlotIndex, const FInventoryItemStruct& Item)
{
	UInventorySlotWidget* SlotWidget = GetSlotWidget(SlotIndex);
	if (SlotWidget)
	{
		SlotWidget->SetItemData(Item);
		const FString Slug = !Item.itemSlug.IsEmpty() ? Item.itemSlug : Item.slug;
		SlotWidget->SetJunked(InventoryManager && !Slug.IsEmpty() && InventoryManager->IsJunkSlug(Slug));
	}
}

void UInventoryWidget::ClearSlot(int32 SlotIndex)
{
	UInventorySlotWidget* SlotWidget = GetSlotWidget(SlotIndex);
	if (SlotWidget)
	{
		SlotWidget->ClearSlot();
	}
}

void UInventoryWidget::CycleSortMode()
{
	SortMode = static_cast<EInventorySortMode>((static_cast<uint8>(SortMode) + 1) % 4);
	UpdateSortLabel();
	UpdateInventoryDisplay(CurrentInventory);
}

void UInventoryWidget::SetSearchFilter(const FString& Filter)
{
	SearchFilter = Filter;
	UpdateInventoryDisplay(CurrentInventory);
}

TArray<FInventoryItemStruct> UInventoryWidget::BuildDisplayList() const
{
	TArray<FInventoryItemStruct> Out;
	Out.Reserve(CurrentInventory.items.Num());

	const FString Needle = SearchFilter.TrimStartAndEnd().ToLower();
	// Localized names live in the subsystem (the tooltip shows them, so the
	// eye and the filter must agree). Resolved once per refresh, only when
	// there is text to match — no filter, no lookup cost.
	ULocalizationSubsystem* LocSys = nullptr;
	if (!Needle.IsEmpty())
	{
		if (UGameInstance* GI = GetGameInstance())
			LocSys = GI->GetSubsystem<ULocalizationSubsystem>();
	}
	for (const FInventoryItemStruct& Item : CurrentInventory.items)
	{
		if (Item.itemId <= 0) continue;
		// Wallet (110): currency is the gold number, never a grid slot.
		if (FInventoryQuery::IsCurrencyItem(Item)) continue;
		// Category buckets (OR over the checked boxes, AND with the text filter).
		if (!FInventoryCategoryRule::PassesFilter(Item, bCatEquipment, bCatUsable, bCatQuest, bCatOther)) continue;
		if (!Needle.IsEmpty())
		{
			FString Haystack = Item.name + TEXT(" ") + Item.slug + TEXT(" ") + Item.itemTypeSlug;
			if (LocSys && !LocSys->HasItemLocaleTable())
			{
				// Loud once: without the table there is no RU source at all
				// (tooltips fall back to the slug too) — this is a DATA gap
				// (DT_ItemLocale via DA_Localization), not a search bug.
				static bool bWarnedMissingItemLocale = false;
				if (!bWarnedMissingItemLocale)
				{
					bWarnedMissingItemLocale = true;
					UE_LOG(LogGameplay, Warning, TEXT("InventoryWidget: ItemLocale table missing — localized search/tooltips fall back to slug. Create DT_ItemLocale and assign it in DA_Localization."));
				}
				LocSys = nullptr;
			}
			if (LocSys)
			{
				const FString Key = !Item.itemSlug.IsEmpty() ? Item.itemSlug : Item.slug;
				const FString LocName = LocSys->GetItemDisplayName(Key).ToString();
				if (!LocName.IsEmpty() && !Item.name.Equals(LocName, ESearchCase::IgnoreCase))
					Haystack += TEXT(" ") + LocName;
			}
			if (!Haystack.ToLower().Contains(Needle)) continue;
		}
		Out.Add(Item);
	}

	switch (SortMode)
	{
	case EInventorySortMode::ByName:
		Out.Sort([](const FInventoryItemStruct& A, const FInventoryItemStruct& B) {
			const FString NA = !A.name.IsEmpty() ? A.name : A.slug;
			const FString NB = !B.name.IsEmpty() ? B.name : B.slug;
			return NA < NB;
		});
		break;
	case EInventorySortMode::ByRarity:
		Out.Sort([](const FInventoryItemStruct& A, const FInventoryItemStruct& B) {
			if (A.rarityId != B.rarityId) return A.rarityId > B.rarityId;
			const FString NA = !A.name.IsEmpty() ? A.name : A.slug;
			const FString NB = !B.name.IsEmpty() ? B.name : B.slug;
			return NA < NB;
		});
		break;
	case EInventorySortMode::ByType:
		Out.Sort([](const FInventoryItemStruct& A, const FInventoryItemStruct& B) {
			if (A.itemTypeSlug != B.itemTypeSlug) return A.itemTypeSlug < B.itemTypeSlug;
			return A.itemId < B.itemId;
		});
		break;
	case EInventorySortMode::Off:
	default:
		break;
	}
	return Out;
}

void UInventoryWidget::UpdateSortLabel()
{
	FString ModeName;
	switch (SortMode)
	{
	case EInventorySortMode::ByName:   ModeName = TEXT("Name"); break;
	case EInventorySortMode::ByRarity: ModeName = TEXT("Rarity"); break;
	case EInventorySortMode::ByType:   ModeName = TEXT("Type"); break;
	case EInventorySortMode::Off:
	default:                          ModeName = TEXT("Off"); break;
	}
	// Visible label, no hover popover: the active mode is state, not a hint.
	if (SortLabel)
	{
		SortLabel->SetText(FText::FromString(ModeName));
	}
}

