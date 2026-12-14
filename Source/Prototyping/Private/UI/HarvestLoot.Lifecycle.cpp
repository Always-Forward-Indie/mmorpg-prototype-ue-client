#include "UI/HarvestLootWidget.h"
#include "UI/Window/WindowManager.h"
#include "MyGameInstance.h"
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

void UHarvestLootWidget::NativeConstruct()
{
	WindowId = TEXT("HarvestLoot");
	WindowKind = EWindowKind::Modal;
	WindowTitle = NSLOCTEXT("HarvestLoot", "Title", "Harvest Loot");
	Super::NativeConstruct();

	bIsVisible = false;
	CurrentLootItems.Empty();
	LootItemWidgets.Empty();
	HarvestManager = nullptr;
	HoveredItemId = -1;

	// Set up for dragging
	SetAnchorsInViewport(FAnchors(0.f, 0.f, 0.f, 0.f));
	SetAlignmentInViewport(FVector2D(0.f, 0.f));

	// Set initial position (center of screen)
	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		int32 W = 0, H = 0;
		PC->GetViewportSize(W, H);
		const float InitScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
		const FVector2D VPSizeInit = FVector2D(W, H) / InitScale;
		ForceLayoutPrepass();
		const FVector2D Size = GetDesiredSize();
		
		// Center the widget, clamp to viewport so it never opens off-screen
		const FVector2D Centered(
			FMath::Max(0.f, (VPSizeInit.X - Size.X) * 0.5f),
			FMath::Max(0.f, (VPSizeInit.Y - Size.Y) * 0.5f));
		SetPositionInViewport(Centered, false);
	}

	// Initialize widget but don't bind to HarvestManager yet
	InitializeWidget();

	if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
	{
		if (UWindowManager* WM = GI->GetWindowManager())
		{
			WM->RegisterWindow(this);
		}
	}

	// Bind button events (frame CloseButton hides via OnCloseClicked)
	if (Button_PickupAll)
	{
		Button_PickupAll->OnClicked.AddDynamic(this, &UHarvestLootWidget::OnPickupAllClicked);
	}

	if (CloseButton)
	{
		CloseButton->OnClicked.RemoveDynamic(this, &UHarvestLootWidget::OnCloseClicked);
		CloseButton->OnClicked.AddDynamic(this, &UHarvestLootWidget::OnCloseClicked);
	}

	// Create tooltip widget if class is set
	if (ItemTooltipWidgetClass)
	{
		ItemTooltipWidget = CreateWidget<UItemTooltipWidget>(this, ItemTooltipWidgetClass);
		if (ItemTooltipWidget)
		{
			ItemTooltipWidget->AddToViewport(1000); // High Z-order for tooltip
			ItemTooltipWidget->SetVisibility(ESlateVisibility::Hidden);
		}
	}
}

void UHarvestLootWidget::NativeDestruct()
{
	if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
	{
		if (UWindowManager* WM = GI->GetWindowManager())
		{
			WM->UnregisterWindow(this);
		}
	}
	// Clean up tooltip
	if (ItemTooltipWidget)
	{
		ItemTooltipWidget->RemoveFromParent();
		ItemTooltipWidget = nullptr;
	}

	UnbindFromHarvestManager();
	Super::NativeDestruct();
}

void UHarvestLootWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Update tooltip position if visible
	if (bIsVisible && ItemTooltipWidget && ItemTooltipWidget->GetVisibility() == ESlateVisibility::HitTestInvisible)
	{
		if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			FVector2D Mouse;
			if (PC->GetMousePosition(Mouse.X, Mouse.Y))
			{
				ItemTooltipWidget->ForceLayoutPrepass();
				ItemTooltipWidget->UpdateTooltipPosition(Mouse);
			}
		}
	}
}

FReply UHarvestLootWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Frame first: focus + header-drag capture. Handled = drag started.
	const FReply FrameReply = Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	if (FrameReply.IsEventHandled())
	{
		return FrameReply;
	}
	if (bIsVisible && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		// Hide tooltip when clicking anywhere in the harvest loot window
		HideTooltip();
	}

	// Hide tooltip on right mouse button click as well
	if (bIsVisible && InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		HideTooltip();
	}

	return FReply::Unhandled();
}

FReply UHarvestLootWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FReply FrameReply = Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	if (FrameReply.IsEventHandled())
	{
		return FrameReply;
	}
	return FReply::Unhandled();
}

FReply UHarvestLootWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FReply FrameReply = Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	if (FrameReply.IsEventHandled())
	{
		return FrameReply;
	}
	return FReply::Unhandled();
}

