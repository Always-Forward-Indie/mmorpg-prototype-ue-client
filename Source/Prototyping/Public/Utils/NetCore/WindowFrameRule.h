#pragma once

#include "CoreMinimal.h"
#include "WindowFrameRule.generated.h"

/** Window behavior kind. Single source of truth for modal/block/drag rules. */
UENUM(BlueprintType)
enum class EWindowKind : uint8
{
	/** Blocking dialog: dim behind, Esc closes, draggable. */
	Modal    UMETA(DisplayName = "Modal"),
	/** Non-blocking panel: inventory, stats, journal. Toggled by its own key. */
	Modeless UMETA(DisplayName = "Modeless"),
	/** Lightweight popup: context menu, quantity. Closes on focus loss. */
	Popup    UMETA(DisplayName = "Popup"),
	/** Fullscreen screen: game menu, settings. Blocks world, centered. */
	Screen   UMETA(DisplayName = "Screen")
};

/** Size presets so content authors never hardcode pixels twice. */
UENUM(BlueprintType)
enum class EWindowSizePreset : uint8
{
	Small      UMETA(DisplayName = "Small"),
	Medium     UMETA(DisplayName = "Medium"),
	Large      UMETA(DisplayName = "Large"),
	Fullscreen UMETA(DisplayName = "Fullscreen"),
	Custom     UMETA(DisplayName = "Custom")
};

/**
 * Pure window-frame policy (no UWorld, no widgets).
 * Client owns these predicates: which kind blocks, drags, closes on Esc.
 * Pinned by MMO.UI.WindowFrame.
 */
/** Authored first-show spot; the manager cascade-shifts it when occupied. */
UENUM(BlueprintType)
enum class EWindowPlacement : uint8
{
	Center      UMETA(DisplayName = "Center"),
	Left        UMETA(DisplayName = "Left"),
	Right       UMETA(DisplayName = "Right"),
	Top         UMETA(DisplayName = "Top"),
	Bottom      UMETA(DisplayName = "Bottom"),
	TopLeft     UMETA(DisplayName = "TopLeft"),
	TopRight    UMETA(DisplayName = "TopRight"),
	BottomLeft  UMETA(DisplayName = "BottomLeft"),
	BottomRight UMETA(DisplayName = "BottomRight")
};

struct PROTOTYPING_API FWindowFrameRule
{
	static bool IsModal(EWindowKind Kind)
	{
		return Kind == EWindowKind::Modal;
	}

	static bool BlocksWorldInteraction(EWindowKind Kind)
	{
		return Kind == EWindowKind::Modal || Kind == EWindowKind::Screen;
	}

	static bool ClosesOnEsc(EWindowKind Kind)
	{
		return Kind == EWindowKind::Modal || Kind == EWindowKind::Popup || Kind == EWindowKind::Screen;
	}

	static bool IsDraggable(EWindowKind Kind)
	{
		return Kind == EWindowKind::Modal || Kind == EWindowKind::Modeless;
	}

	static bool HasDimBackground(EWindowKind Kind)
	{
		return Kind == EWindowKind::Modal || Kind == EWindowKind::Screen;
	}

	static FVector2D DefaultSizeFor(EWindowSizePreset Preset)
	{
		switch (Preset)
		{
		case EWindowSizePreset::Small:      return FVector2D(480.0f, 360.0f);
		case EWindowSizePreset::Medium:     return FVector2D(720.0f, 480.0f);
		case EWindowSizePreset::Large:      return FVector2D(1024.0f, 640.0f);
		case EWindowSizePreset::Fullscreen: return FVector2D::ZeroVector;
		case EWindowSizePreset::Custom:
		default:                            return FVector2D::ZeroVector;
		}
	}

	static float DimOpacityFor(EWindowKind Kind)
	{
		switch (Kind)
		{
		case EWindowKind::Modal:  return 0.5f;
		case EWindowKind::Screen: return 0.7f;
		default:                  return 0.0f;
		}
	}

	/**
	 * Delta-drag math (pure, headless-pinned): press snapshot plus scaled
	 * cursor delta, then viewport clamping. Producers call these, never
	 * re-implement: a bare press (zero delta) must return the press position
	 * unchanged (no click-jump), and desktop origin must cancel out.
	 */
	static FVector2D PressDelta(const FVector2D& PressScreen, const FVector2D& CursorScreen, float Scale)
	{
		const float SafeScale = FMath::Max(Scale, 0.01f);
		return (CursorScreen - PressScreen) / SafeScale;
	}

	static FVector2D ClampDragPosition(const FVector2D& PressPos, const FVector2D& Delta,
		const FVector2D& ViewportSizeVP, const FVector2D& WindowSize)
	{
		FVector2D Pos = PressPos + Delta;
		Pos.X = FMath::Clamp(Pos.X, 0.0f, FMath::Max(0.0f, ViewportSizeVP.X - WindowSize.X));
		Pos.Y = FMath::Clamp(Pos.Y, 0.0f, FMath::Max(0.0f, ViewportSizeVP.Y - WindowSize.Y));
		return Pos;
	}

	/**
	 * Viewport Z order (pure, headless-pinned): every raisable window takes
	 * part in ONE shared order, regardless of kind — stack position decides
	 * who is on top, so any window can be raised above or sunk below any
	 * other by click/show order. Kinds still own behavior (Esc, dim, drag,
	 * world blocking); only Z is uniform. bAlwaysOnTop lifts a window into
	 * the pin band above all unpinned windows (designer opt-in per window,
	 * editor checkbox); pinned windows order among themselves by stack
	 * position too. Tooltips live above everything (1000+).
	 */
	static int32 ZOrderBase()
	{
		return 100;
	}

	static int32 ZPinnedBase()
	{
		return 500;
	}

	static int32 ZForOrderIndex(int32 OrderIndex, bool bPinned)
	{
		return (bPinned ? ZPinnedBase() : ZOrderBase()) + FMath::Max(OrderIndex, 0);
	}

	/**
	 * First-show placement (pure, headless-pinned): authored spot inside the
	 * viewport, clamped on-screen. Margin insets edge/corner spots from the
	 * viewport borders (Center ignores it). Producers call PlaceAtDefault,
	 * never re-implement this math per window.
	 */
	static FVector2D PlacementPosition(const FVector2D& ViewportSizeVP, const FVector2D& WindowSize,
		EWindowPlacement Placement, const FVector2D& Margin)
	{
		const float W = FMath::Max(0.0f, ViewportSizeVP.X - WindowSize.X);
		const float H = FMath::Max(0.0f, ViewportSizeVP.Y - WindowSize.Y);
		const float MX = FMath::Clamp(Margin.X, 0.0f, W);
		const float MY = FMath::Clamp(Margin.Y, 0.0f, H);
		switch (Placement)
		{
		case EWindowPlacement::Left:        return FVector2D(MX, H * 0.5f);
		case EWindowPlacement::Right:       return FVector2D(W - MX, H * 0.5f);
		case EWindowPlacement::Top:         return FVector2D(W * 0.5f, MY);
		case EWindowPlacement::Bottom:      return FVector2D(W * 0.5f, H - MY);
		case EWindowPlacement::TopLeft:     return FVector2D(MX, MY);
		case EWindowPlacement::TopRight:    return FVector2D(W - MX, MY);
		case EWindowPlacement::BottomLeft:  return FVector2D(MX, H - MY);
		case EWindowPlacement::BottomRight: return FVector2D(W - MX, H - MY);
		case EWindowPlacement::Center:
		default:                            return FVector2D(W * 0.5f, H * 0.5f);
		}
	}

	/** Down-right cascade step in viewport units. */
	static float CascadeStepPx()
	{
		return 32.0f;
	}

	/** How many cascade shifts the manager tries before giving up. */
	static int32 MaxCascadeSteps()
	{
		return 12;
	}

	/** Shifted base spot, clamped on-screen. Zero step returns base unchanged. */
	static FVector2D CascadeApply(const FVector2D& BasePos, int32 Step,
		const FVector2D& ViewportSizeVP, const FVector2D& WindowSize)
	{
		const float Shift = FMath::Max(Step, 0) * CascadeStepPx();
		FVector2D Pos = BasePos + FVector2D(Shift, Shift);
		Pos.X = FMath::Clamp(Pos.X, 0.0f, FMath::Max(0.0f, ViewportSizeVP.X - WindowSize.X));
		Pos.Y = FMath::Clamp(Pos.Y, 0.0f, FMath::Max(0.0f, ViewportSizeVP.Y - WindowSize.Y));
		return Pos;
	}

	/** AABB overlap test for the cascade scan. Touching edges do not overlap. */
	static bool RectsOverlap(const FVector2D& PosA, const FVector2D& SizeA,
		const FVector2D& PosB, const FVector2D& SizeB)
	{
		return PosA.X < PosB.X + SizeB.X && PosB.X < PosA.X + SizeA.X
			&& PosA.Y < PosB.Y + SizeB.Y && PosB.Y < PosA.Y + SizeA.Y;
	}

	/**
	 * Dim final color (pure, headless-pinned): theme RGB with alpha scaled
	 * by the per-window opacity. Dim is opt-in per window (bDimBackground).
	 */
	static FLinearColor ApplyDimOpacity(const FLinearColor& ThemeDim, float Opacity)
	{
		FLinearColor Out = ThemeDim;
		Out.A = FMath::Clamp(ThemeDim.A * Opacity, 0.0f, 1.0f);
		return Out;
	}
};
