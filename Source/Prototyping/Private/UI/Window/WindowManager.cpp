#include "UI/Window/WindowManager.h"
#include "UI/Window/WindowFrameWidget.h"
#include "Prototyping.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "UI/Window/WindowTheme.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/Layout/SConstraintCanvas.h"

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
	if (UGameViewportSubsystem* Sub = UGameViewportSubsystem::Get())
	{
		if (IsValid(DimLayer))
		{
			Sub->RemoveWidget(DimLayer);
		}
	}
	DimLayer = nullptr;
	WindowStack.Empty();
	PendingOuterSync.Reset();
	bOuterSyncScheduled = false;
	bDimSyncPending = false;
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
	// New windows open on top in the shared Z order.
	RenormalizeZ();
	RefreshDim();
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
	RefreshDim();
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
	UE_LOG(LogGameplay, Display, TEXT("WindowManager: placed '%s' at (%.1f,%.1f) step=%d"),
		*Widget->GetName(), Pos.X, Pos.Y, Step);
	if (Step >= FWindowFrameRule::MaxCascadeSteps())
	{
		// Diagnostic: cascade exhausted — dump who blocks the authored spot
		// (visible + viewport-added stack members with live slots/sizes).
		UGameViewportSubsystem* DumpSub = UGameViewportSubsystem::Get();
		for (UWindowFrameWidget* Other : WindowStack)
		{
			if (!IsValid(Other) || !Other->IsVisible())
			{
				continue;
			}
			const bool bAdded = DumpSub ? DumpSub->IsWidgetAdded(Other) : false;
			FVector2D WP = FVector2D::ZeroVector;
			int32 WZ = -1;
			const FVector2D WS = Other->GetDesiredSize();
			if (bAdded)
			{
				const FGameViewportWidgetSlot S = DumpSub->GetWidgetSlot(Other);
				WP = FVector2D(S.Offsets.Left, S.Offsets.Top);
				WZ = S.ZOrder;
			}
			UE_LOG(LogGameplay, Display, TEXT("WindowManager: cascade-blocker '%s' this=%p added=%d pos=(%.1f,%.1f) size=(%.0f,%.0f) z=%d"),
				*Other->WindowId.ToString(), Other, bAdded ? 1 : 0, WP.X, WP.Y, WS.X, WS.Y, WZ);
		}
	}
}

void UWindowManager::RefreshDim()
{
	const UWindowFrameWidget* Top = FindTopDimmedWindow();
	UGameViewportSubsystem* Sub = UGameViewportSubsystem::Get();
	if (!Sub || !Top)
	{
		if (IsValid(DimLayer))
		{
			DimLayer->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}
	EnsureDimLayer();
	if (!IsValid(DimLayer))
	{
		return;
	}
	const FGameViewportWidgetSlot WinSlot = Sub->GetWidgetSlot(Top);
	FGameViewportWidgetSlot DimSlot;
	DimSlot.Anchors = FAnchors(0.f, 0.f, 1.f, 1.f);
	DimSlot.Offsets = FMargin(0.f);
	DimSlot.Alignment = FVector2D::ZeroVector;
	DimSlot.ZOrder = WinSlot.ZOrder - 1;
	if (Sub->IsWidgetAdded(DimLayer))
	{
		const FGameViewportWidgetSlot OldDimSlot = Sub->GetWidgetSlot(DimLayer);
		Sub->SetWidgetSlot(DimLayer, DimSlot);
		if (OldDimSlot.ZOrder != DimSlot.ZOrder)
		{
			bDimSyncPending = true;
			ScheduleOuterSyncFlush();
		}
	}
	else
	{
		Sub->AddWidget(DimLayer, DimSlot);
	}
	const FLinearColor BaseDim = IsValid(Top->Theme)
		? Top->Theme->DimColor
		: FLinearColor(0.f, 0.f, 0.f, 0.5f);
	DimLayer->SetBrushColor(FWindowFrameRule::ApplyDimOpacity(BaseDim, Top->DimOpacity));
	// Fullscreen dim must never eat clicks meant for windows below it.
	DimLayer->SetVisibility(ESlateVisibility::HitTestInvisible);
	UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: dim on behind '%s' z=%d"),
		*Top->WindowId.ToString(), DimSlot.ZOrder);
}

const UWindowFrameWidget* UWindowManager::FindTopDimmedWindow() const
{
	for (int32 i = WindowStack.Num() - 1; i >= 0; --i)
	{
		const UWindowFrameWidget* W = WindowStack[i];
		if (IsValid(W) && W->bDimBackground && W->IsVisible())
		{
			return W;
		}
	}
	return nullptr;
}

void UWindowManager::EnsureDimLayer()
{
	if (IsValid(DimLayer))
	{
		return;
	}
	const UWindowFrameWidget* Top = FindTopDimmedWindow();
	UWorld* World = IsValid(Top) ? Top->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (!GI)
	{
		return;
	}
	DimLayer = NewObject<UBorder>(GI, UBorder::StaticClass());
	if (IsValid(DimLayer))
	{
		DimLayer->SetVisibility(ESlateVisibility::Collapsed);
	}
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
	if (!IsValid(Window))
	{
		UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: front-ignored invalid"));
		return;
	}
	if (!WindowStack.Contains(Window))
	{
		UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: front-ignored unregistered '%s' this=%p depth=%d"),
			*Window->WindowId.ToString(), Window, WindowStack.Num());
		return;
	}
	WindowStack.Remove(Window);
	WindowStack.Add(Window);
	// The stack is the source of truth for GetTopWindow/HasModalOpen AND
	// for the real viewport Z-order: rewrite Zs in stack order so the
	// clicked window renders above the rest.
	RenormalizeZ();
	RefreshDim();
	UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: front '%s' depth=%d"),
		*Window->WindowId.ToString(), WindowStack.Num());
	// Outer overlay sync is deferred (re-add fixes the real draw order).
	RequestOuterZSync(Window);
}

void UWindowManager::RequestOuterZSync(UWindowFrameWidget* Window)
{
	if (!IsValid(Window))
	{
		return;
	}
	PendingOuterSync.AddUnique(TWeakObjectPtr<UWindowFrameWidget>(Window));
	ScheduleOuterSyncFlush();
}

void UWindowManager::ScheduleOuterSyncFlush()
{
	if (bOuterSyncScheduled)
	{
		return;
	}
	bOuterSyncScheduled = true;
	TWeakObjectPtr<UWindowManager> WeakThis(this);
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[WeakThis](float) -> bool
		{
			if (UWindowManager* Strong = WeakThis.Get())
			{
				Strong->FlushOuterZSync();
			}
			return false;
		}
	), 0.0f);
}

bool UWindowManager::ReAddHostOuter(UWidget* Widget, int32 StoredZ)
{
	if (!IsValid(Widget))
	{
		return false;
	}
	// The viewport host (SConstraintCanvas) is an ancestor of the widget's
	// Slate wrapper. Re-adding the HOST keeps the wrapper and the whole
	// UWidget subtree alive: no NativeDestruct/NativeConstruct churn (which
	// re-ran every widget's Construct per click, double-binding buttons and
	// recreating popups), no lost mouse capture mid-drag.
	TSharedPtr<SWidget> Node = Widget->GetCachedWidget();
	TSharedPtr<SConstraintCanvas> Host;
	for (int32 Hop = 0; Hop < 4 && Node.IsValid(); ++Hop)
	{
		Node = Node->GetParentWidget();
		if (Node.IsValid() && Node->GetTypeAsString() == TEXT("SConstraintCanvas"))
		{
			Host = StaticCastSharedPtr<SConstraintCanvas>(Node);
			break;
		}
	}
	UWorld* World = Widget->GetWorld();
	UGameViewportClient* VC = World ? World->GetGameViewport() : nullptr;
	if (!Host.IsValid() || !VC)
	{
		UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: re-add-skip '%s' host=%d vc=%d"),
			*Widget->GetName(), Host.IsValid() ? 1 : 0, VC ? 1 : 0);
		return false;
	}
	VC->RemoveViewportWidgetContent(Host.ToSharedRef());
	// +10 mirrors UGameViewportSubsystem::AddToScreen (built-ins stay below).
	VC->AddViewportWidgetContent(Host.ToSharedRef(), StoredZ + 10);
	return true;
}

void UWindowManager::FlushOuterZSync()
{
	bOuterSyncScheduled = false;
	UGameViewportSubsystem* Sub = UGameViewportSubsystem::Get();
	if (!Sub)
	{
		PendingOuterSync.Reset();
		bDimSyncPending = false;
		return;
	}
	for (TWeakObjectPtr<UWindowFrameWidget> WeakW : PendingOuterSync)
	{
		UWindowFrameWidget* W = WeakW.Get();
		if (!IsValid(W) || !Sub->IsWidgetAdded(W))
		{
			continue;
		}
		const FGameViewportWidgetSlot Slot = Sub->GetWidgetSlot(W);
		const bool bOk = ReAddHostOuter(W, Slot.ZOrder);
		UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: re-add '%s' this=%p z=%d ok=%d"),
			*W->WindowId.ToString(), W, Slot.ZOrder, bOk ? 1 : 0);
	}
	PendingOuterSync.Reset();
	if (bDimSyncPending)
	{
		bDimSyncPending = false;
		if (IsValid(DimLayer) && Sub->IsWidgetAdded(DimLayer))
		{
			const FGameViewportWidgetSlot DimSlot = Sub->GetWidgetSlot(DimLayer);
			const bool bOk = ReAddHostOuter(DimLayer, DimSlot.ZOrder);
			UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: dim re-add z=%d ok=%d"),
				DimSlot.ZOrder, bOk ? 1 : 0);
		}
	}
}

void UWindowManager::RenormalizeZ()
{
	UGameViewportSubsystem* Sub = UGameViewportSubsystem::Get();
	if (!Sub)
	{
		return;
	}
	int32 NormalIndex = 0;
	int32 PinnedIndex = 0;
	// Two passes in stack order: plain windows first, pinned ones above.
	// Kinds no longer own Z bands — stack position decides for every kind.
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (UWindowFrameWidget* W : WindowStack)
		{
			if (!IsValid(W))
			{
				continue;
			}
			const bool bPinned = W->bAlwaysOnTop;
			if ((Pass == 1) != bPinned)
			{
				continue;
			}
			if (!Sub->IsWidgetAdded(W))
			{
				UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: renormalize-skip '%s' this=%p not-in-viewport"),
					*W->WindowId.ToString(), W);
				continue;
			}
			FGameViewportWidgetSlot Slot = Sub->GetWidgetSlot(W);
			const int32 OldZ = Slot.ZOrder;
			Slot.ZOrder = FWindowFrameRule::ZForOrderIndex(
				bPinned ? PinnedIndex++ : NormalIndex++, bPinned);
			if (OldZ == Slot.ZOrder)
			{
				continue;
			}
			Sub->SetWidgetSlot(W, Slot);
			UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: renormalize '%s' this=%p z=%d->%d%s"),
				*W->WindowId.ToString(), W, OldZ, Slot.ZOrder, bPinned ? TEXT(" pinned") : TEXT(""));
		}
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
	UWindowFrameWidget* Frame = Cast<UWindowFrameWidget>(Widget);
	UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: focus '%s' this=%p kind=%d depth=%d"),
		Frame ? *Frame->WindowId.ToString() : TEXT("null"), Widget,
		Frame ? (int32)Frame->WindowKind : -1, WindowStack.Num());
	BringToFront(Frame);
}

void UWindowManager::HandleFrameClosed(UUserWidget* Widget)
{
	UWindowFrameWidget* Frame = Cast<UWindowFrameWidget>(Widget);
	if (IsValid(Frame) && WindowStack.Num() > 0 && WindowStack.Last() == Frame)
	{
		UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: top window closed"));
	}
	RefreshDim();
}
