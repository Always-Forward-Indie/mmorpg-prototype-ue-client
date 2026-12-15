#include "UI/Window/WindowManager.h"
#include "UI/Window/WindowFrameWidget.h"
#include "Prototyping.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/WidgetLayoutLibrary.h"

UWindowManager::UWindowManager()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWindowManager::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: ready"));
}

void UWindowManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	WindowStack.Empty();
	Super::EndPlay(EndPlayReason);
}

void UWindowManager::RegisterWindow(UWindowFrameWidget* Window)
{
	if (!IsValid(Window) || WindowStack.Contains(Window))
	{
		return;
	}
	WindowStack.Add(Window);
	Window->OnWindowFocusRequested.RemoveDynamic(this, &UWindowManager::HandleFrameFocus);
	Window->OnWindowFocusRequested.AddDynamic(this, &UWindowManager::HandleFrameFocus);
	Window->OnWindowClosed.RemoveDynamic(this, &UWindowManager::HandleFrameClosed);
	Window->OnWindowClosed.AddDynamic(this, &UWindowManager::HandleFrameClosed);
	// New windows open on top inside their kind band.
	RenormalizeBandZ(Window->WindowKind);
}

void UWindowManager::UnregisterWindow(UWindowFrameWidget* Window)
{
	if (!IsValid(Window))
	{
		return;
	}
	Window->OnWindowFocusRequested.RemoveDynamic(this, &UWindowManager::HandleFrameFocus);
	Window->OnWindowClosed.RemoveDynamic(this, &UWindowManager::HandleFrameClosed);
	WindowStack.Remove(Window);
}

void UWindowManager::PlaceWidgetAtDefault(UUserWidget* Widget, EWindowPlacement Placement,
	const FVector2D& Margin)
{
	if (!IsValid(Widget) || !IsValid(Widget->GetWorld()))
	{
		return;
	}
	Widget->SetAnchorsInViewport(FAnchors(0.f, 0.f, 0.f, 0.f));
	Widget->SetAlignmentInViewport(FVector2D::ZeroVector);
	APlayerController* PC = Widget->GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	int32 W = 0, H = 0;
	PC->GetViewportSize(W, H);
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(Widget), 0.01f);
	const FVector2D VPSize = FVector2D(W, H) / Scale;
	Widget->ForceLayoutPrepass();
	FVector2D Size = Widget->GetDesiredSize();
	if (Size.IsZero())
	{
		Size = FWindowFrameRule::DefaultSizeFor(EWindowSizePreset::Medium);
	}
	const FVector2D BasePos = FWindowFrameRule::PlacementPosition(VPSize, Size, Placement, Margin);
	const int32 Step = FindCascadeStep(Cast<UWindowFrameWidget>(Widget), BasePos, Size, VPSize);
	const FVector2D Pos = FWindowFrameRule::CascadeApply(BasePos, Step, VPSize, Size);
	Widget->SetPositionInViewport(Pos, false);
	UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: placed '%s' at (%.1f,%.1f) step=%d"),
		*Widget->GetName(), Pos.X, Pos.Y, Step);
}

int32 UWindowManager::FindCascadeStep(UWindowFrameWidget* Requester, const FVector2D& BasePos,
	const FVector2D& Size, const FVector2D& ViewportSizeVP)
{
	const int32 MaxSteps = FWindowFrameRule::MaxCascadeSteps();
	for (int32 Step = 0; Step <= MaxSteps; ++Step)
	{
		const FVector2D Pos = FWindowFrameRule::CascadeApply(BasePos, Step, ViewportSizeVP, Size);
		if (!OverlapsVisible(Requester, Pos, Size))
		{
			return Step;
		}
	}
	return MaxSteps;
}

bool UWindowManager::OverlapsVisible(const UWindowFrameWidget* Requester, const FVector2D& Pos,
	const FVector2D& Size) const
{
	UGameViewportSubsystem* Sub = UGameViewportSubsystem::Get();
	if (!Sub)
	{
		return false;
	}
	for (const UWindowFrameWidget* W : WindowStack)
	{
		if (!IsValid(W) || W == Requester || !W->IsVisible())
		{
			continue;
		}
		if (!Sub->IsWidgetAdded(W))
		{
			continue;
		}
		const FGameViewportWidgetSlot Slot = Sub->GetWidgetSlot(W);
		if (FWindowFrameRule::RectsOverlap(Pos, Size,
			FVector2D(Slot.Offsets.Left, Slot.Offsets.Top), W->GetDesiredSize()))
		{
			return true;
		}
	}
	return false;
}

void UWindowManager::BringToFront(UWindowFrameWidget* Window)
{
	if (!IsValid(Window) || !WindowStack.Contains(Window))
	{
		return;
	}
	WindowStack.Remove(Window);
	WindowStack.Add(Window);
	// The stack is the source of truth for GetTopWindow/HasModalOpen AND
	// for the real viewport Z-order: rewrite Zs in stack order so the
	// clicked window renders above the rest of its kind band.
	RenormalizeBandZ(Window->WindowKind);
	UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: front '%s' depth=%d"),
		*Window->WindowId.ToString(), WindowStack.Num());
}

void UWindowManager::RenormalizeBandZ(EWindowKind Kind)
{
	// Only draggable window kinds participate: popups close on focus loss,
	// screens are single fullscreen layers with authored Z.
	if (Kind != EWindowKind::Modal && Kind != EWindowKind::Modeless)
	{
		return;
	}
	UGameViewportSubsystem* Sub = UGameViewportSubsystem::Get();
	if (!Sub)
	{
		return;
	}
	const int32 Base = FWindowFrameRule::ZBandBase(Kind);
	int32 Index = 0;
	for (UWindowFrameWidget* W : WindowStack)
	{
		if (!IsValid(W) || W->WindowKind != Kind)
		{
			continue;
		}
		if (!Sub->IsWidgetAdded(W))
		{
			continue;
		}
		FGameViewportWidgetSlot Slot = Sub->GetWidgetSlot(W);
		Slot.ZOrder = Base + Index++;
		Sub->SetWidgetSlot(W, Slot);
	}
}

bool UWindowManager::HasAnyOpen() const
{
	for (const UWindowFrameWidget* W : WindowStack)
	{
		if (IsValid(W) && W->GetVisibility() == ESlateVisibility::Visible)
		{
			return true;
		}
	}
	return false;
}

bool UWindowManager::HasModalOpen() const
{
	for (const UWindowFrameWidget* W : WindowStack)
	{
		if (IsValid(W) && W->GetVisibility() == ESlateVisibility::Visible && W->WindowKind == EWindowKind::Modal)
		{
			return true;
		}
	}
	return false;
}

UWindowFrameWidget* UWindowManager::GetTopWindow() const
{
	for (int32 i = WindowStack.Num() - 1; i >= 0; --i)
	{
		UWindowFrameWidget* W = WindowStack[i];
		if (IsValid(W) && W->GetVisibility() == ESlateVisibility::Visible)
		{
			return W;
		}
	}
	return nullptr;
}

void UWindowManager::HandleFrameFocus(UUserWidget* Widget)
{
	BringToFront(Cast<UWindowFrameWidget>(Widget));
}

void UWindowManager::HandleFrameClosed(UUserWidget* Widget)
{
	UWindowFrameWidget* Frame = Cast<UWindowFrameWidget>(Widget);
	if (IsValid(Frame) && WindowStack.Num() > 0 && WindowStack.Last() == Frame)
	{
		UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: top window closed"));
	}
}
