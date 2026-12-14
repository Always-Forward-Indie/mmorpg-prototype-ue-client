#pragma once

#include "CoreMinimal.h"
#include "UI/Window/WindowFrameWidget.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/Button.h"
#include "Data/DataStructs.h"
#include "UI/VendorSlotWidget.h"
#include "UI/ItemTooltipWidget.h"
#include "Gameplay/Social/PlayerInspectManager.h"
#include "PlayerInspectWidget.generated.h"

/**
 * UPlayerInspectWidget
 *
 * Read-only snapshot window for unit-menu inspect: identity header
 * (name / level / class / race) + equipped gear as icon slots with
 * tooltips + attribute totals as text rows. Never sends packets; content
 * comes only from UPlayerInspectManager. Clicks on gear do nothing
 * (display only).
 *
 * Blueprint layout (optional): create a BP subclass, bind this name,
 * assign it to UIManager.PlayerInspectWidgetClass. Frame provides Title + Close:
 *   Inspect_Gear_Box    UScrollBox  gear slots + attribute rows go here
 * Gear rows are always built in code (uniform styling).
 * Gear slots reuse the vendor slot BP (InspectSlotClass, same asset as the
 * vendor shop uses); hover shows an item tooltip (InspectTooltipWidgetClass,
 * optional — without it the localized slot name still shows as text).
 * Placement: the window centers itself on show and tracks its position
 * after that (same contract as UTradeWidget); WindowSize/WindowPosition
 * apply to the code fallback only.
 * With no subclass assigned the whole layout is built in C++ (headless-safe).
 */
UCLASS(BlueprintType, Blueprintable)
class PROTOTYPING_API UPlayerInspectWidget : public UWindowFrameWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Inspect")
	void ShowInspect(const FPlayerInspectData& Data);

	UFUNCTION(BlueprintCallable, Category = "Inspect")
	void HideInspect();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Inspect")
	bool IsInspectOpen() const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspect")
	FVector2D WindowSize = FVector2D(340.f, 420.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspect")
	FVector2D WindowPosition = FVector2D(60.f, -40.f);

	// Blueprint content slot (BindWidgetOptional — see class doc).
	UPROPERTY(meta = (BindWidgetOptional)) UScrollBox* Inspect_Gear_Box = nullptr;

	/**
	 * Vendor slot BP reused for gear icons (same asset as the vendor shop).
	 * Unset = gear falls back to text rows ("slot: item").
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspect")
	TSubclassOf<UVendorSlotWidget> InspectSlotClass;

	/** Item tooltip BP for gear hover. Optional — names still show as text. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inspect")
	TSubclassOf<UItemTooltipWidget> InspectTooltipWidgetClass;

	UFUNCTION() void HandleGearSlotHovered(int32 SlotIndex, bool bIsHovered);

protected:

private:
	// Mirror of UTradeWidget: drag math runs on this tracked value, never on
	// live geometry (kept for positioning; the frame owns the drag itself).
	FVector2D CurrentViewportPosition = FVector2D::ZeroVector;
	bool bPositionInitialized = false;
	class UScrollBox* GearBox = nullptr;
	class UTextBlock* HeaderText = nullptr;
	class UVerticalBox* RootCol = nullptr;

	// Parallel array: tooltip previews per gear slot widget index.
	TArray<FInventoryItemStruct> GearPreviews;

	UPROPERTY() UItemTooltipWidget* InspectTooltip = nullptr;

	void BuildLayout();
	void ClearGear();
	void AddGearRow(const FString& SlotName, const FString& ItemName);
	void AddGearSlotRow(const FString& SlotName, const FInventoryItemStruct& PreviewItem);
	FString LocalizeItem(const FString& Slug) const;
	void EnsureTooltip();

	// Wiring happens once (NativeConstruct may re-run on re-add to viewport).
	bool bWired = false;
};
