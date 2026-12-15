#include "UI/Window/WindowFrameWidget.h"
#include "UI/Window/WindowTheme.h"
#include "Prototyping.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/GameViewportSubsystem.h"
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
	SetAnchorsInViewport(FAnchors(0.f, 0.f, 0.f, 0.f));
	SetAlignmentInViewport(FVector2D::ZeroVector);
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	int32 W = 0, H = 0;
	PC->GetViewportSize(W, H);
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	const FVector2D VPSize = FVector2D(W, H) / Scale;
	ForceLayoutPrepass();
	FVector2D Size = GetDesiredSize();
	if (Size.IsZero())
	{
		Size = ResolveDefaultSize();
	}
	const FVector2D BasePos = FWindowFrameRule::PlacementPosition(VPSize, Size, DefaultPlacement, PlacementMargin);
	int32 Step = 0;
	if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
	{
		if (UWindowManager* WM = GI->GetWindowManager())
		{
			Step = WM->FindCascadeStep(this, BasePos, Size, VPSize);
		}
	}
	const FVector2D Pos = FWindowFrameRule::CascadeApply(BasePos, Step, VPSize, Size);
	SetPositionInViewport(Pos, false);
	UE_LOG(LogGameplay, Verbose, TEXT("WindowFrame: placed '%s' at (%.1f,%.1f) step=%d"),
		*WindowId.ToString(), Pos.X, Pos.Y, Step);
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

	if (bEffResizable && IsValid(ResizeHandle) && IsPressOnHandle(ResizeHandle, ScreenCursor))
	{
		ResizeStartCursor = ScreenCursor;
		ResizeStartSize = ResolveDefaultSize();
		if (IsValid(FrameSizeBox) && FrameSizeBox->GetWidthOverride() > 0.0f)
		{
			ResizeStartSize = FVector2D(FrameSizeBox->GetWidthOverride(), FrameSizeBox->GetHeightOverride());
		}
		bResizing = true;
		if (TSharedPtr<SWidget> Slate = GetCachedWidget())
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
		if (UGameViewportSubsystem* ViewportSub = UGameViewportSubsystem::Get())
		{
			if (ViewportSub->IsWidgetAdded(this))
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
		UE_LOG(LogGameplay, Verbose, TEXT("WindowFrame: drag start '%s' slot=(%.1f,%.1f)%s"),
			*WindowId.ToString(), PressPos.X, PressPos.Y,
			bFromSlot ? TEXT("") : TEXT(" fallback-viewport-geo"));
		if (TSharedPtr<SWidget> Slate = GetCachedWidget())
		{
			return FReply::Handled().CaptureMouse(Slate.ToSharedRef());
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply UWindowFrameWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if ((bDragging || bResizing) && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = false;
		bResizing = false;
		if (TSharedPtr<SWidget> Slate = GetCachedWidget())
		{
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply UWindowFrameWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bDragging)
	{
		UpdateDragPosition(InMouseEvent.GetScreenSpacePosition());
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
