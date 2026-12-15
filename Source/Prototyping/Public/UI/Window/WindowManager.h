#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Utils/NetCore/WindowFrameRule.h"
#include "WindowManager.generated.h"

class UWindowFrameWidget;
class UBorder;

/**
 * Single owner of the window stack: Z-order, modal queries, Esc routing.
 * Created and owned by UMyGameInstance. Content widgets register on construct.
 * UIManager keeps its toggles for now; migration moves them here slice by slice.
 */
UCLASS(BlueprintType, Blueprintable)
class PROTOTYPING_API UWindowManager : public UActorComponent
{
	GENERATED_BODY()

public:
	UWindowManager();

	UFUNCTION(BlueprintCallable, Category = "Window")
	void RegisterWindow(UWindowFrameWidget* Window);

	UFUNCTION(BlueprintCallable, Category = "Window")
	void UnregisterWindow(UWindowFrameWidget* Window);

	UFUNCTION(BlueprintCallable, Category = "Window")
	void BringToFront(UWindowFrameWidget* Window);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Window")
	bool HasAnyOpen() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Window")
	bool HasModalOpen() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Window")
	UWindowFrameWidget* GetTopWindow() const;

	/**
	 * First free cascade step for a new window rect: 0 when the authored
	 * spot is free, higher when shifted down-right past visible windows.
	 */
	UFUNCTION(BlueprintCallable, Category = "Window")
	int32 FindCascadeStep(UWindowFrameWidget* Requester, const FVector2D& BasePos,
		const FVector2D& Size, const FVector2D& ViewportSizeVP);

	/**
	 * Single first-show placement implementation for every window, framed or
	 * not: canonical slot, authored spot, cascade on overlap. Frame windows
	 * call it via PlaceAtDefault; standalone panels (keybinds) call it
	 * directly so no one re-implements positioning math.
	 */
	UFUNCTION(BlueprintCallable, Category = "Window")
	void PlaceWidgetAtDefault(UUserWidget* Widget, EWindowPlacement Placement,
		const FVector2D& Margin);

	/**
	 * Shows/hides the shared fullscreen dim behind the topmost visible
	 * window with bDimBackground. No window opts in by default; authors
	 * enable the flag per window (e.g. in Class Defaults).
	 */
	UFUNCTION(BlueprintCallable, Category = "Window")
	void RefreshDim();

	/** World-context hooks for the PreLoadMap / PostLoadMap flow. */
	void SetWorldContext(UWorld* InWorld) { WorldContext = InWorld; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TArray<UWindowFrameWidget*> WindowStack;

	/** Shared fullscreen dim, shown one Z below the top dimmed window. */
	UPROPERTY()
	UBorder* DimLayer = nullptr;

	UPROPERTY()
	TWeakObjectPtr<UWorld> WorldContext;

	/** Rewrites viewport Z for the whole stack in order (last = top).
	 *  Unpinned windows take ZOrderBase()+i, pinned ones ZPinnedBase()+j. */
	void RenormalizeZ();

	/** Deferred outer-overlay sync: SetWidgetSlot only updates the stored
	 *  slot and the inner canvas — the outer SOverlay Z is fixed once at
	 *  AddWidget time, so without a re-add the visual order never follows
	 *  the stack (clicked window stays visually under). The re-add runs on
	 *  the next tick, never inside Preview input routing. */
	void RequestOuterZSync(UWindowFrameWidget* Window);
	void ScheduleOuterSyncFlush();
	void FlushOuterZSync();
	bool ReAddHostOuter(UWidget* Widget, int32 StoredZ);

	TArray<TWeakObjectPtr<UWindowFrameWidget>> PendingOuterSync;
	bool bOuterSyncScheduled = false;
	bool bDimSyncPending = false;

	bool OverlapsVisible(const UWindowFrameWidget* Requester, const FVector2D& Pos,
		const FVector2D& Size) const;

	const UWindowFrameWidget* FindTopDimmedWindow() const;
	void EnsureDimLayer();

	UFUNCTION()
	void HandleFrameFocus(UUserWidget* Widget);

	UFUNCTION()
	void HandleFrameClosed(UUserWidget* Widget);
};
