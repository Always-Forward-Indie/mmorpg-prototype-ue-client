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
	 * Viewport Z bands (pure, headless-pinned): the manager owns Z-order and
	 * assigns every window a Z inside its kind band, in stack order. Bands
	 * never overlap, so a modal can never sink under a modeless no matter
	 * how many times the modeless is clicked. Popups/tooltips live above.
	 */
	static int32 ZBandBase(EWindowKind Kind)
	{
		switch (Kind)
		{
		case EWindowKind::Modal:  return 400;
		case EWindowKind::Screen: return 400;
		case EWindowKind::Popup:  return 700;
		case EWindowKind::Modeless:
		default:                  return 100;
		}
	}

	static int32 ZBandSize()
	{
		return 200;
	}
};
