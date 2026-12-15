#include "UI/Window/WindowFrameWidget.h"
#include "UI/Window/WindowTheme.h"
#include "Prototyping.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Framework/Application/SlateApplication.h"
#include "MyGameInstance.h"
#include "UI/Window/WindowManager.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/NamedSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

void UWindowFrameWidget::SetTitle(const FText& InTitle)
{
	WindowTitle = InTitle;
	if (IsValid(TitleText))
	{
		TitleText->SetText(WindowTitle);
	}
}

void UWindowFrameWidget::SetKind(EWindowKind InKind)
{
	WindowKind = InKind;
	ApplyTheme();
}

void UWindowFrameWidget::SetTheme(UWindowTheme* InTheme)
{
	Theme = InTheme;
	ApplyTheme();
}

void UWindowFrameWidget::PlaceAtDefault()
{
	// Single implementation lives in the manager (shared with standalone
	// panels like keybinds); the frame only supplies authored placement.
	if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
	{
		if (UWindowManager* WM = GI->GetWindowManager())
		{
			WM->PlaceWidgetAtDefault(this, DefaultPlacement, PlacementMargin);
			return;
		}
	}
	SetAnchorsInViewport(FAnchors(0.f, 0.f, 0.f, 0.f));
	SetAlignmentInViewport(FVector2D::ZeroVector);
}

void UWindowFrameWidget::Raise()
{
	// First-show placement lives here, not in NativeConstruct: pre-built
	// windows are constructed hidden in one burst, so construct-time
	// placement cascades against nothing (step=0 for all) and a dozen
	// windows land on the identical spot, hiding each other from clicks.
	// On first show the neighbours are actually visible and the cascade can
	// shift; re-shows keep the user's (possibly dragged) position.
	if (!bPlacementDone)
	{
		PlaceAtDefault();
		bPlacementDone = true;
	}
	if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
	{
		if (UWindowManager* WM = GI->GetWindowManager())
		{
			WM->BringToFront(this);
		}
	}
}

void UWindowFrameWidget::CloseWindow()
{
	OnWindowClosed.Broadcast(this);
	SetVisibility(ESlateVisibility::Collapsed);
	UE_LOG(LogGameplay, Verbose, TEXT("WindowFrame: closed '%s'"), *WindowId.ToString());
}

void UWindowFrameWidget::SetContent(UWidget* InContent)
{
	if (!IsValid(ContentSlot) || !IsValid(InContent))
	{
		return;
	}
	ContentSlot->ClearChildren();
	ContentSlot->AddChild(InContent);
}

void UWindowFrameWidget::ApplyTheme()
{
	const bool bEffClosable = bOverrideBehavior ? bClosable : (WindowKind != EWindowKind::Popup);
	const bool bEffResizable = bOverrideBehavior ? bResizable : (WindowKind == EWindowKind::Modeless);

	if (IsValid(TitleText))
	{
		TitleText->SetText(WindowTitle);
		if (IsValid(Theme))
		{
			TitleText->SetColorAndOpacity(Theme->TitleColor);
		}
	}
	if (IsValid(FrameBorder) && IsValid(Theme))
	{
		FrameBorder->SetBrush(Theme->BackgroundBrush);
		FrameBorder->SetBrushColor(Theme->BackgroundTint);
	}
	if (IsValid(HeaderDragArea))
	{
		HeaderDragArea->SetVisibility(bShowHeader ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (IsValid(TopSlot))
	{
		TopSlot->SetVisibility(bShowTop ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (IsValid(BottomSlot))
	{
		BottomSlot->SetVisibility(bShowBottom ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (IsValid(CloseButton))
	{
		CloseButton->SetVisibility(bEffClosable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (IsValid(ResizeHandle))
	{
		ResizeHandle->SetVisibility(bEffResizable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (IsValid(FrameSizeBox))
	{
		const FVector2D Size = ResolveDefaultSize();
		if (!Size.IsZero())
		{
			FrameSizeBox->SetWidthOverride(Size.X);
			FrameSizeBox->SetHeightOverride(Size.Y);
		}
		else
		{
			FrameSizeBox->ClearWidthOverride();
			FrameSizeBox->ClearHeightOverride();
		}
		FrameSizeBox->SetMinDesiredWidth(MinSize.X);
		FrameSizeBox->SetMinDesiredHeight(MinSize.Y);
	}
}

void UWindowFrameWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	ApplyTheme();
}

void UWindowFrameWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ApplyTheme();
	if (IsValid(CloseButton))
	{
		CloseButton->OnClicked.RemoveDynamic(this, &UWindowFrameWidget::HandleFrameCloseClicked);
		CloseButton->OnClicked.AddDynamic(this, &UWindowFrameWidget::HandleFrameCloseClicked);
	}
}

void UWindowFrameWidget::NativeDestruct()
{
	if (IsValid(CloseButton))
	{
		CloseButton->OnClicked.RemoveDynamic(this, &UWindowFrameWidget::HandleFrameCloseClicked);
	}
	Super::NativeDestruct();
}

FReply UWindowFrameWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UE_LOG(LogGameplay, Verbose, TEXT("WindowFrame: preview-down '%s' this=%p vis=%d btn=%s"),
		*WindowId.ToString(), this, (int32)GetVisibility(),
		*InMouseEvent.GetEffectingButton().ToString());
	OnWindowFocusRequested.Broadcast(this);
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UWindowFrameWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	const bool bEffDraggable = bOverrideBehavior ? bDraggable : FWindowFrameRule::IsDraggable(WindowKind);
	const bool bEffResizable = bOverrideBehavior ? bResizable : (WindowKind == EWindowKind::Modeless);
	const FVector2D ScreenCursor = InMouseEvent.GetScreenSpacePosition();
	// Press-coverage probe: WHO actually got this press (vs who the user
	// aimed at), with the frame rect and the live viewport slot/Z.
	if (UGameViewportSubsystem* ProbeSub = UGameViewportSubsystem::Get())
	{
		const bool bProbeAdded = ProbeSub->IsWidgetAdded(this);
		const FGameViewportWidgetSlot ProbeSlot = ProbeSub->GetWidgetSlot(this);
		const FVector2D FramePos = InGeometry.GetAbsolutePosition();
		const FVector2D FrameSize = InGeometry.GetAbsoluteSize();
		UE_LOG(LogGameplay, Verbose, TEXT("WindowFrame: press-hit '%s' this=%p cursor=(%.1f,%.1f) frame=(%.1f,%.1f %.0fx%.0f) slot=(%.1f,%.1f) z=%d added=%d"),
			*WindowId.ToString(), this, ScreenCursor.X, ScreenCursor.Y,
			FramePos.X, FramePos.Y, FrameSize.X, FrameSize.Y,
			ProbeSlot.Offsets.Left, ProbeSlot.Offsets.Top, ProbeSlot.ZOrder, bProbeAdded ? 1 : 0);
	}

	if (bEffResizable && IsValid(ResizeHandle) && IsPressOnHandle(ResizeHandle, ScreenCursor))
	{
		ResizeStartCursor = ScreenCursor;
		ResizeStartSize = ResolveDefaultSize();
		if (IsValid(FrameSizeBox) && FrameSizeBox->GetWidthOverride() > 0.0f)
		{
			ResizeStartSize = FVector2D(FrameSizeBox->GetWidthOverride(), FrameSizeBox->GetHeightOverride());
		}
		bResizing = true;
		TSharedPtr<SWidget> Slate = GetCachedWidget();
		UE_LOG(LogGameplay, Display, TEXT("WindowFrame: resize start '%s' this=%p size=(%.1f,%.1f) capture=%d"),
			*WindowId.ToString(), this, ResizeStartSize.X, ResizeStartSize.Y, Slate.IsValid() ? 1 : 0);
		if (Slate.IsValid())
		{
			return FReply::Handled().CaptureMouse(Slate.ToSharedRef());
		}
		return FReply::Handled();
	}
	if (bEffDraggable && (!IsValid(HeaderDragArea) || IsPressOnHandle(HeaderDragArea, ScreenCursor)))
	{
		// Delta-drag: snapshot the press in stable spaces, move nothing yet.
		// Slot offsets live in SetPositionInViewport space (viewport-relative),
		// so the desktop origin cancels out in the delta and a bare click
		// without mouse movement cannot shift the window.
		FVector2D PressPos = CurrentViewportPosition;
		bool bFromSlot = false;
		int32 AddedFlag = -1;
		if (UGameViewportSubsystem* ViewportSub = UGameViewportSubsystem::Get())
		{
			AddedFlag = ViewportSub->IsWidgetAdded(this) ? 1 : 0;
			if (AddedFlag == 1)
			{
				const FGameViewportWidgetSlot ViewportSlot = ViewportSub->GetWidgetSlot(this);
				PressPos = FVector2D(ViewportSlot.Offsets.Left, ViewportSlot.Offsets.Top);
				bFromSlot = true;
			}
		}
		if (!bFromSlot)
		{
			const FGeometry ViewportGeo = UWidgetLayoutLibrary::GetViewportWidgetGeometry(this);
			PressPos = ViewportGeo.AbsoluteToLocal(InGeometry.GetAbsolutePosition());
		}
		PressScreenCursor = ScreenCursor;
		PressSlotPos = PressPos;
		CurrentViewportPosition = PressPos;
		bDragging = true;
		bDragMoveLogged = false;
		TSharedPtr<SWidget> DragSlate = GetCachedWidget();
		UE_LOG(LogGameplay, Display, TEXT("WindowFrame: drag start '%s' this=%p slot=(%.1f,%.1f)%s capture=%d added=%d"),
			*WindowId.ToString(), this, PressPos.X, PressPos.Y,
			bFromSlot ? TEXT("") : TEXT(" fallback-viewport-geo"),
			DragSlate.IsValid() ? 1 : 0, AddedFlag);
		if (DragSlate.IsValid())
		{
			return FReply::Handled().CaptureMouse(DragSlate.ToSharedRef());
		}
		return FReply::Handled();
	}
	const bool bOnHandle = !IsValid(HeaderDragArea) || IsPressOnHandle(HeaderDragArea, ScreenCursor);
	UE_LOG(LogGameplay, Verbose, TEXT("WindowFrame: down-mimo '%s' this=%p drag=%d resize=%d onhandle=%d header=%d kind=%d"),
		*WindowId.ToString(), this, bEffDraggable ? 1 : 0, bEffResizable ? 1 : 0,
		bOnHandle ? 1 : 0, IsValid(HeaderDragArea) ? 1 : 0, (int32)WindowKind);
	return FReply::Unhandled();
}

FReply UWindowFrameWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const bool bLeft = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton;
	if ((bDragging || bResizing) && bLeft)
	{
		bDragging = false;
		bResizing = false;
		UE_LOG(LogGameplay, Display, TEXT("WindowFrame: up-clear '%s' this=%p"),
			*WindowId.ToString(), this);
		if (TSharedPtr<SWidget> Slate = GetCachedWidget())
		{
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Handled();
	}
	if (bDragging || bResizing)
	{
		UE_LOG(LogGameplay, Display, TEXT("WindowFrame: up-ignored '%s' this=%p drag=%d resize=%d btn=%s"),
			*WindowId.ToString(), this, bDragging ? 1 : 0, bResizing ? 1 : 0,
			*InMouseEvent.GetEffectingButton().ToString());
	}
	return FReply::Unhandled();
}

FReply UWindowFrameWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if ((bDragging || bResizing) && !InMouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton))
	{
		// Lost-Up guard: the release never reached NativeOnMouseButtonUp
		// (observed on login level: stuck bDragging, window following the
		// bare cursor until the next click). End the gesture here instead of
		// moving the window. A legit release still delivers its own Up event,
		// which then arrives with the flags already clear and is harmless.
		bDragging = false;
		bResizing = false;
		const bool bAnyCaptor = FSlateApplication::Get().HasAnyMouseCaptor();
		UE_LOG(LogGameplay, Display, TEXT("WindowFrame: drag abort-no-button '%s' this=%p anycapture=%d"),
			*WindowId.ToString(), this, bAnyCaptor ? 1 : 0);
		if (TSharedPtr<SWidget> Slate = GetCachedWidget())
		{
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Handled();
	}
	if (bDragging)
	{
		const FVector2D MoveCursor = InMouseEvent.GetScreenSpacePosition();
		const bool bHeld = InMouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton);
		if (!bDragMoveLogged)
		{
			bDragMoveLogged = true;
			UE_LOG(LogGameplay, Verbose, TEXT("WindowFrame: drag first-move '%s' this=%p held=%d cursor=(%.1f,%.1f) press=(%.1f,%.1f)"),
				*WindowId.ToString(), this, bHeld ? 1 : 0, MoveCursor.X, MoveCursor.Y,
				PressScreenCursor.X, PressScreenCursor.Y);
		}
		UpdateDragPosition(MoveCursor);
		return FReply::Handled();
	}
	if (bResizing && IsValid(FrameSizeBox))
	{
		const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
		FVector2D Delta = (InMouseEvent.GetScreenSpacePosition() - ResizeStartCursor) / Scale;
		FVector2D NewSize = ResizeStartSize + Delta;
		NewSize.X = FMath::Max(NewSize.X, MinSize.X);
		NewSize.Y = FMath::Max(NewSize.Y, MinSize.Y);
		FrameSizeBox->SetWidthOverride(NewSize.X);
		FrameSizeBox->SetHeightOverride(NewSize.Y);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

void UWindowFrameWidget::UpdateDragPosition(const FVector2D& ScreenCursorPos)
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	int32 W = 0, H = 0;
	PC->GetViewportSize(W, H);
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	const FVector2D VP = FVector2D(W, H) / Scale;
	FVector2D Size = GetDesiredSize();
	if (Size.IsZero())
	{
		Size = ResolveDefaultSize();
	}
	const FVector2D Delta = FWindowFrameRule::PressDelta(PressScreenCursor, ScreenCursorPos, Scale);
	const FVector2D Pos = FWindowFrameRule::ClampDragPosition(PressSlotPos, Delta, VP, Size);
	CurrentViewportPosition = Pos;
	UE_LOG(LogGameplay, Verbose, TEXT("WindowFrame: drag pos '%s' this=%p pos=(%.1f,%.1f) delta=(%.1f,%.1f) vp=(%.0f,%.0f)"),
		*WindowId.ToString(), this, Pos.X, Pos.Y, Delta.X, Delta.Y, VP.X, VP.Y);
	SetPositionInViewport(Pos, false);
}

bool UWindowFrameWidget::IsPressOnHandle(const UWidget* Handle, const FVector2D& ScreenPos) const
{
	if (!IsValid(Handle))
	{
		return false;
	}
	const FGeometry G = Handle->GetCachedGeometry();
	const FVector2D L = G.AbsoluteToLocal(ScreenPos);
	const FVector2D S = G.GetLocalSize();
	return L.X >= 0.0f && L.X <= S.X && L.Y >= 0.0f && L.Y <= S.Y;
}

FVector2D UWindowFrameWidget::ResolveDefaultSize() const
{
	if (SizePreset == EWindowSizePreset::Custom)
	{
		return CustomSize;
	}
	return FWindowFrameRule::DefaultSizeFor(SizePreset);
}

void UWindowFrameWidget::HandleFrameCloseClicked()
{
	CloseWindow();
}
