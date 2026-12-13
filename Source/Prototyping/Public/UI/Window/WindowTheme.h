#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Styling/SlateBrush.h"
#include "WindowTheme.generated.h"

/**
 * Single visual source of truth for all windows.
 * Edit DA_WindowTheme_Main in Content/UI/Theme — every UWindowFrameWidget
 * picks it up in PreConstruct (designer) and Construct (game).
 * No colors/brushes hardcoded in content widgets.
 */
UCLASS(BlueprintType)
class PROTOTYPING_API UWindowTheme : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 9-slice frame background. Set Image + Margin so corners never stretch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Frame")
	FSlateBrush BackgroundBrush;

	/** Frame fill tint (multiplies BackgroundBrush). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Frame")
	FLinearColor BackgroundTint = FLinearColor(0.08f, 0.09f, 0.12f, 0.96f);

	/** 1px border color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Frame")
	FLinearColor BorderColor = FLinearColor(0.32f, 0.35f, 0.42f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Frame", meta = (ClampMin = "0", ClampMax = "24"))
	float CornerRadius = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Frame", meta = (ClampMin = "0", ClampMax = "8"))
	float BorderThickness = 1.0f;

	/** Header title color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Header")
	FLinearColor TitleColor = FLinearColor(0.95f, 0.95f, 0.97f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Header", meta = (ClampMin = "24", ClampMax = "64"))
	float HeaderHeight = 36.0f;

	/** Spacing tokens: content authors use S/M/L, never raw pixels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Spacing")
	float PadS = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Spacing")
	float PadM = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Spacing")
	float PadL = 24.0f;

	/** Dim behind modal/screen windows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window|Modal")
	FLinearColor DimColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.5f);
};
