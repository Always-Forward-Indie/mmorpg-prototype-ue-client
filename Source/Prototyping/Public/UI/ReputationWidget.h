#pragma once

#include "CoreMinimal.h"
#include "UI/Window/WindowFrameWidget.h"
#include "Data/DataStructs.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "ReputationWidget.generated.h"

class UReputationManager;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnReputationWidgetVisibilityChanged);

/**
 * Draggable Reputation window.
 *
 * Blueprint binds:
 *   Close_Button         — UButton
 *   DragHandle           — UWidget (optional)
 *   Reputation_ScrollBox — UScrollBox (faction rows added dynamically)
 *   ReputationRowClass   — TSubclassOf<UUserWidget>
 *
 * Each row widget is expected to expose:
 *   Row_Faction_Text  — UTextBlock  (factionSlug or display name)
 *   Row_Value_Text    — UTextBlock  (numeric value)
 *   Row_Tier_Text     — UTextBlock  ("Friendly", "Enemy", …)
 */
UCLASS(BlueprintType, Blueprintable)
class PROTOTYPING_API UReputationWidget : public UWindowFrameWidget
{
    GENERATED_BODY()

public:
    /** Bind to ReputationManager; call once after creation. */
    UFUNCTION(BlueprintCallable, Category = "Reputation Widget")
    void BindToManager(UReputationManager* InManager);

    UFUNCTION(BlueprintCallable, Category = "Reputation Widget")
    void OpenReputation();

    UFUNCTION(BlueprintCallable, Category = "Reputation Widget")
    void CloseReputation();

    UFUNCTION(BlueprintCallable, Category = "Reputation Widget")
    void ToggleReputation();

    UPROPERTY(BlueprintAssignable, Category = "Reputation Widget|Events")
    FOnReputationWidgetVisibilityChanged OnReputationVisibilityChanged;

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct()  override;

    // ---- Blueprint-bound widgets (all optional) ----
    UPROPERTY(BlueprintReadWrite, meta = (BindWidgetOptional))
    UScrollBox* Reputation_ScrollBox = nullptr;

    /** Optional per-row widget class. Must expose Row_Faction_Text, Row_Value_Text, Row_Tier_Text. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reputation Widget|Classes")
    TSubclassOf<UUserWidget> ReputationRowClass;

private:
    UFUNCTION()
    void HandleCloseButtonClicked();

    UFUNCTION()
    void HandleReputationsLoaded(const FPlayerReputationsState& State);

    UFUNCTION()
    void HandleReputationUpdated(const FReputationUpdateData& Update);

    void RefreshAll();

    /** Create and add one row widget for a reputation entry. */
    void AddReputationRow(const FReputationEntry& Entry);

    UPROPERTY()
    UReputationManager* Manager = nullptr;
};
