#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Utils/NetCore/WindowFrameRule.h"
#include "WindowFrameWidget.generated.h"

class UBorder;
class UButton;
class UNamedSlot;
class USizeBox;
class UTextBlock;
class UWindowTheme;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFrameFocusRequested, UUserWidget*, Widget);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFrameClosed, UUserWidget*, Widget);

/**
 * Reusable window frame: background + header + Top/Content/Bottom slots.
 * Content BPs inherit and fill the slots; they never redraw frame/close/drag.
 * Theme comes from UWindowTheme and is applied in PreConstruct so the
 * designer canvas matches the game. No legacy drag copies in content.
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class PROTOTYPING_API UWindowFrameWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Focus request for WindowManager Z-order (same contract as legacy). */
	UPROPERTY(BlueprintAssignable, Category = "Window|Frame")
	FOnFrameFocusRequested OnWindowFocusRequested;

	UPROPERTY(BlueprintAssignable, Category = "Window|Frame")
	FOnFrameClosed OnWindowClosed;

	UFUNCTION(BlueprintCallable, Category = "Window|Frame")
	void SetTitle(const FText& InTitle);

	UFUNCTION(BlueprintCallable, Category = "Window|Frame")
	void SetKind(EWindowKind InKind);

	UFUNCTION(BlueprintCallable, Category = "Window|Frame")
	void SetTheme(UWindowTheme* InTheme);

	UFUNCTION(BlueprintCallable, Category = "Window|Frame")
	void CloseWindow();

	/** Push a content widget into the main slot (composition path). */
	UFUNCTION(BlueprintCallable, Category = "Window|Frame")
	void SetContent(UWidget* InContent);

	/** Re-apply theme + kind defaults. Called by PreConstruct/Construct. */
	UFUNCTION(BlueprintCallable, Category = "Window|Frame")
	void ApplyTheme();

	/** First-show placement: canonical slot, authored spot, cascade on overlap. */
	UFUNCTION(BlueprintCallable, Category = "Window|Frame")
	void PlaceAtDefault();

	/** Bring to front on show/reopen (clicks already raise via focus). */
	UFUNCTION(BlueprintCallable, Category = "Window|Frame")
	void Raise();

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	void UpdateDragPosition(const FVector2D& ScreenCursorPos);
	bool IsPressOnHandle(const UWidget* Handle, const FVector2D& ScreenPos) const;
	FVector2D ResolveDefaultSize() const;

protected:
	// Frame parts (bind in WBP_WindowFrame; content BPs get them for free).
	UPROPERTY(meta = (BindWidget))
	UBorder* FrameBorder = nullptr;

	UPROPERTY(meta = (BindWidgetOptional))
	UTextBlock* TitleText = nullptr;

	UPROPERTY(meta = (BindWidget))
	UButton* CloseButton = nullptr;

	UPROPERTY(meta = (BindWidget))
	UNamedSlot* TopSlot = nullptr;

	UPROPERTY(meta = (BindWidget))
	UNamedSlot* ContentSlot = nullptr;

	UPROPERTY(meta = (BindWidget))
	UNamedSlot* BottomSlot = nullptr;

	UPROPERTY(meta = (BindWidget))
	USizeBox* FrameSizeBox = nullptr;

	UPROPERTY(meta = (BindWidget))
	UWidget* HeaderDragArea = nullptr;

	UPROPERTY(meta = (BindWidgetOptional))
	UWidget* ResizeHandle = nullptr;

public:
	/** Stable id for size/pos persistence + manager stack. Code-owned (set in
	 *  NativeConstruct); visible in editor for diagnostics, not editable. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Window")
	FName WindowId = NAME_None;

	/** Behavior contract. Code-owned like WindowId; per-window tweaks go
	 *  through bOverrideBehavior + bClosable/bDraggable/bResizable. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Window")
	EWindowKind WindowKind = EWindowKind::Modeless;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	EWindowSizePreset SizePreset = EWindowSizePreset::Medium;

	/** Used only when SizePreset == Custom. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window", meta = (EditCondition = "SizePreset == EWindowSizePreset::Custom"))
	FVector2D CustomSize = FVector2D(720.0f, 480.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	FVector2D MinSize = FVector2D(320.0f, 200.0f);

	/** Authored first-show spot; the manager cascade-shifts it when occupied. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	EWindowPlacement DefaultPlacement = EWindowPlacement::Center;

	/** Inward margin from viewport edges for edge/corner placements. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	FVector2D PlacementMargin = FVector2D::ZeroVector;

	/** Opt-in fullscreen dim behind this window (default off). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Dim")
	bool bDimBackground = false;

	/** Scales the theme dim alpha for this window. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Dim", meta = (ClampMin = "0", ClampMax = "1"))
	float DimOpacity = 1.0f;

	/** Designer opt-in (editor checkbox): stay above all non-pinned windows.
	 *  Pinned windows order among themselves by click/show order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window")
	bool bAlwaysOnTop = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	FText WindowTitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window")
	UWindowTheme* Theme = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Sections")
	bool bShowHeader = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Sections")
	bool bShowTop = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Sections")
	bool bShowBottom = true;

	/** When false, closable/draggable/resizable derive from WindowKind. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Behavior")
	bool bOverrideBehavior = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Behavior", meta = (EditCondition = "bOverrideBehavior"))
	bool bClosable = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Behavior", meta = (EditCondition = "bOverrideBehavior"))
	bool bDraggable = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Window|Behavior", meta = (EditCondition = "bOverrideBehavior"))
	bool bResizable = true;

private:
	bool bDragging = false;
	bool bResizing = false;
	// Diagnostic: first drag-move already logged (Verbose spam guard).
	bool bDragMoveLogged = false;
	// First-show placement guard: pre-built windows construct hidden in a
	// burst (cascade sees no neighbours yet, step=0 for all); Raise()
	// resolves the authored spot + cascade once, re-shows keep the user's
	// (possibly dragged) position.
	bool bPlacementDone = false;
	// Delta-drag state: press snapshot in stable spaces, never desktop-absolute.
	// PressSlotPos is viewport-relative (slot offsets = SetPositionInViewport
	// space); PressScreenCursor is raw screen pixels. Move applies only the
	// scaled delta, so viewport origin can never leak into the position and a
	// bare click (no move) changes nothing.
	FVector2D PressScreenCursor = FVector2D::ZeroVector;
	FVector2D PressSlotPos = FVector2D::ZeroVector;
	FVector2D ResizeStartSize = FVector2D::ZeroVector;
	FVector2D ResizeStartCursor = FVector2D::ZeroVector;
	FVector2D CurrentViewportPosition = FVector2D::ZeroVector;

	UFUNCTION()
	void HandleFrameCloseClicked();
};
