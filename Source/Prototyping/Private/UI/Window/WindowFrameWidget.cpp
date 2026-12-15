#include "UI/Window/WindowFrameWidget.h"
#include "UI/Window/WindowTheme.h"
#include "Prototyping.h"
#include "Blueprint/WidgetLayoutLibrary.h"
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
		const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
		const FVector2D CursorVP = ScreenCursor / Scale;
		// Live event geometry, never the tick cache: GetCachedGeometry()
		// lags one frame after layout invalidation (show/resize/theme),
		// and that stale delta was the drag-start jump.
		const FVector2D TopLeftVP = InGeometry.GetAbsolutePosition() / Scale;
		DragOffset = FWindowFrameRule::ComputeDragOffset(CursorVP, TopLeftVP);
		// Canonicalize slot space so SetPositionInViewport round-trips:
		// the engine resets anchors to (0,0) but keeps alignment, so a
		// centered alignment would reinterpret Pos and jump. Re-assert the
		// same visual spot in (0,0)/(0,0) space before capturing.
		SetAnchorsInViewport(FAnchors(0.f, 0.f, 0.f, 0.f));
		SetAlignmentInViewport(FVector2D::ZeroVector);
		SetPositionInViewport(TopLeftVP, false);
		CurrentViewportPosition = TopLeftVP;
		bDragging = true;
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
	const FVector2D CursorVP = ScreenCursorPos / Scale;
	const FVector2D Pos = FWindowFrameRule::ClampDragPosition(CursorVP, DragOffset, VP, Size);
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
