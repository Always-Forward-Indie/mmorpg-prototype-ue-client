#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Utils/NetCore/WindowFrameRule.h"
#include "WindowManager.generated.h"

class UWindowFrameWidget;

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

	/** World-context hooks for the PreLoadMap / PostLoadMap flow. */
	void SetWorldContext(UWorld* InWorld) { WorldContext = InWorld; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TArray<UWindowFrameWidget*> WindowStack;

	UPROPERTY()
	TWeakObjectPtr<UWorld> WorldContext;

	/** Rewrites viewport Z inside one kind band in stack order (last = top). */
	void RenormalizeBandZ(EWindowKind Kind);

	bool OverlapsVisible(const UWindowFrameWidget* Requester, const FVector2D& Pos,
		const FVector2D& Size) const;

	UFUNCTION()
	void HandleFrameFocus(UUserWidget* Widget);

	UFUNCTION()
	void HandleFrameClosed(UUserWidget* Widget);
};
