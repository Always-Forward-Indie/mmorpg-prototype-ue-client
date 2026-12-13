#include "UI/BestiaryWidget.h"
#include "UI/Window/WindowManager.h"
#include "Prototyping.h"
#include "MyGameInstance.h"
#include "Audio/AudioManager.h"
#include "UI/BestiaryWidget.h"
#include "UI/BestiaryEntryWidget.h"
#include "UI/BestiaryMobRowWidget.h"
#include "Gameplay/Bestiary/BestiaryNetworkHandler.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "MyGameInstance.h"
#include "Services/LocalizationSubsystem.h"

void UBestiaryWidget::NativeConstruct()
{
    WindowId = TEXT("Bestiary");
    WindowKind = EWindowKind::Modeless;
    Super::NativeConstruct();

    if (CloseButton)
        CloseButton->OnClicked.AddDynamic(this, &UBestiaryWidget::HandleCloseClicked);

    if (Entry_Panel)
        Entry_Panel->OnCloseRequested.AddDynamic(this, &UBestiaryWidget::HandleEntryPanelCloseRequested);

    // Resolve character ID from game instance
    if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
        CurrentCharacterId = GI->GetCurrentCharacterID();

    // Start collapsed
    SetVisibility(ESlateVisibility::Collapsed);

    // Centre on screen
    if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
    {
        int32 W = 0, H = 0;
        PC->GetViewportSize(W, H);
        const float InitScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
        const FVector2D VPSizeInit = FVector2D(W, H) / InitScale;
        ForceLayoutPrepass();
        const FVector2D Size = GetDesiredSize();
        const FVector2D Centered(
            FMath::Max(0.f, (VPSizeInit.X - Size.X) * 0.5f),
            FMath::Max(0.f, (VPSizeInit.Y - Size.Y) * 0.5f));
        SetPositionInViewport(Centered, false);
    }

    if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (UWindowManager* WM = GI->GetWindowManager())
        {
            WM->RegisterWindow(this);
        }
    }
}

void UBestiaryWidget::NativeDestruct()
{
    if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (UWindowManager* WM = GI->GetWindowManager())
        {
            WM->UnregisterWindow(this);
        }
    }
    Super::NativeDestruct();
}

void UBestiaryWidget::BindToBestiaryHandler(UBestiaryNetworkHandler* InHandler)
{
    if (BestiaryHandler)
    {
        BestiaryHandler->OnBestiaryOverviewReceived.RemoveDynamic(this, &UBestiaryWidget::HandleBestiaryOverviewReceived);
        BestiaryHandler->OnBestiaryEntryReceived   .RemoveDynamic(this, &UBestiaryWidget::HandleBestiaryEntryReceived);
        BestiaryHandler->OnBestiaryTierUnlocked    .RemoveDynamic(this, &UBestiaryWidget::HandleBestiaryTierUnlocked);
        BestiaryHandler->OnBestiaryKillCountUpdated.RemoveDynamic(this, &UBestiaryWidget::HandleBestiaryKillCountUpdated);
    }

    BestiaryHandler = InHandler;

    if (BestiaryHandler)
    {
        BestiaryHandler->OnBestiaryOverviewReceived.AddDynamic(this, &UBestiaryWidget::HandleBestiaryOverviewReceived);
        BestiaryHandler->OnBestiaryEntryReceived   .AddDynamic(this, &UBestiaryWidget::HandleBestiaryEntryReceived);
        BestiaryHandler->OnBestiaryTierUnlocked    .AddDynamic(this, &UBestiaryWidget::HandleBestiaryTierUnlocked);
        BestiaryHandler->OnBestiaryKillCountUpdated.AddDynamic(this, &UBestiaryWidget::HandleBestiaryKillCountUpdated);

        // Replay any overview that arrived before this widget was bound
        if (BestiaryHandler->HasPendingOverview())
        {
            UE_LOG(LogGameplay, Verbose, TEXT("BestiaryWidget: Replaying pending overview received before bind"));
            HandleBestiaryOverviewReceived(BestiaryHandler->ConsumePendingOverview());
        }
    }
}

void UBestiaryWidget::AddOrUpdateMobEntry(const FString& MobSlug, int32 KillCount)
{
    for (FBestiaryMobListEntry& Existing : CachedMobList)
    {
        if (Existing.MobSlug == MobSlug)
        {
            Existing.KillCount = KillCount;
            RebuildMobList();
            return;
        }
    }

    FBestiaryMobListEntry NewEntry;
    NewEntry.MobSlug   = MobSlug;
    NewEntry.KillCount = KillCount;
    CachedMobList.Add(NewEntry);

    RebuildMobList();
}

void UBestiaryWidget::OpenBestiary()
{
    RebuildMobList();
    SetVisibility(ESlateVisibility::Visible);
    OnBestiaryVisibilityChanged.Broadcast(true);
}

void UBestiaryWidget::CloseBestiary()
{
    SetVisibility(ESlateVisibility::Collapsed);
    OnBestiaryVisibilityChanged.Broadcast(false);

    if (Entry_Panel)
        Entry_Panel->SetVisibility(ESlateVisibility::Collapsed);
    if (StandaloneEntryWidget)
        StandaloneEntryWidget->SetVisibility(ESlateVisibility::Collapsed);
}

void UBestiaryWidget::ToggleBestiary()
{
    if (GetVisibility() == ESlateVisibility::Visible)
        CloseBestiary();
    else
        OpenBestiary();
}

void UBestiaryWidget::HandleCloseClicked()
{
    CloseBestiary();
}

void UBestiaryWidget::HandleEntryPanelCloseRequested()
{
    if (Entry_Panel)
        Entry_Panel->SetVisibility(ESlateVisibility::Collapsed);
    if (StandaloneEntryWidget)
        StandaloneEntryWidget->SetVisibility(ESlateVisibility::Collapsed);
}

void UBestiaryWidget::HandleMobRowSelected(const FString& MobSlug)
{
    RequestAndShowEntry(MobSlug);
}

void UBestiaryWidget::HandleBestiaryOverviewReceived(const TArray<FBestiaryOverviewEntryStruct>& Entries)
{
    for (const FBestiaryOverviewEntryStruct& OverviewEntry : Entries)
    {
        AddOrUpdateMobEntry(OverviewEntry.mobSlug, OverviewEntry.killCount);
    }
}

void UBestiaryWidget::HandleBestiaryKillCountUpdated(const FString& MobSlug, int32 KillCount)
{
    AddOrUpdateMobEntry(MobSlug, KillCount);
}

void UBestiaryWidget::HandleBestiaryEntryReceived(const FBestiaryEntryStruct& Entry)
{
    // Update kill count in cached list
    AddOrUpdateMobEntry(Entry.mobSlug, Entry.killCount);

    // Show entry only if this was the pending request
    if (Entry.mobSlug != PendingRequestMobSlug)
        return;
    PendingRequestMobSlug = TEXT("");

    UBestiaryEntryWidget* Target = Entry_Panel;
    if (!Target)
    {
        if (!StandaloneEntryWidget && MobEntryWidgetClass)
        {
            StandaloneEntryWidget = CreateWidget<UBestiaryEntryWidget>(GetOwningPlayer(), MobEntryWidgetClass);
            if (StandaloneEntryWidget)
            {
                StandaloneEntryWidget->AddToViewport(151);
                StandaloneEntryWidget->OnCloseRequested.AddDynamic(
                    this, &UBestiaryWidget::HandleEntryPanelCloseRequested);
            }
        }
        Target = StandaloneEntryWidget;
    }

    if (Target)
    {
        Target->DisplayEntry(Entry);
        Target->SetVisibility(ESlateVisibility::Visible);
    }
}

void UBestiaryWidget::HandleBestiaryTierUnlocked(const FString& MobSlug, int32 UnlockedTier,
                                                   const FString& /*CategorySlug*/)
{
    // Update the list entry kill count if present
    for (FBestiaryMobListEntry& E : CachedMobList)
    {
        if (E.MobSlug == MobSlug)
        {
            RebuildMobList();
            break;
        }
    }

    // If bestiary UI is open and showing this mob, refresh entry
    if (GetVisibility() != ESlateVisibility::Visible) return;
    if (!BestiaryHandler) return;

    UBestiaryEntryWidget* Target = Entry_Panel ? Entry_Panel : StandaloneEntryWidget;
    const bool bEntryVisible = Target && Target->GetVisibility() == ESlateVisibility::Visible;
    if (!bEntryVisible) return;

    if (BestiaryHandler->HasCachedEntry(MobSlug))
    {
        BestiaryHandler->InvalidateCacheEntry(MobSlug);
    }
    PendingRequestMobSlug = MobSlug;
    BestiaryHandler->RequestBestiaryEntry(CurrentCharacterId, MobSlug);
}

void UBestiaryWidget::RequestAndShowEntry(const FString& MobSlug)
{
    if (!BestiaryHandler) return;

    PendingRequestMobSlug = MobSlug;

    if (BestiaryHandler->HasCachedEntry(MobSlug))
    {
        HandleBestiaryEntryReceived(BestiaryHandler->GetCachedEntry(MobSlug));
        return;
    }

    BestiaryHandler->RequestBestiaryEntry(CurrentCharacterId, MobSlug);
}

void UBestiaryWidget::RebuildMobList()
{
    if (!Mob_List_Box)
    {
        UE_LOG(LogGameplay, Warning, TEXT("BestiaryWidget: RebuildMobList skipped - Mob_List_Box is null"));
        return;
    }

    Mob_List_Box->ClearChildren();

    if (!MobRowClass)
    {
        UE_LOG(LogGameplay, Warning, TEXT("BestiaryWidget: RebuildMobList skipped - MobRowClass is not set"));
        return;
    }

    UE_LOG(LogGameplay, Verbose, TEXT("BestiaryWidget: Rebuilding mob list with %d entries"), CachedMobList.Num());

    for (const FBestiaryMobListEntry& Entry : CachedMobList)
    {
        UBestiaryMobRowWidget* Row = CreateWidget<UBestiaryMobRowWidget>(GetOwningPlayer(), MobRowClass);
        if (!Row) continue;

        Row->Setup(Entry.MobSlug, Entry.KillCount);
        Row->OnMobRowSelected.AddDynamic(this, &UBestiaryWidget::HandleMobRowSelected);

        Mob_List_Box->AddChild(Row);
    }

    // Global button sounds on freshly built rows (idempotent, null-safe).
    if (UMyGameInstance* AudioGI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (AudioGI->AudioManager)
        {
            AudioGI->AudioManager->ApplyButtonSoundsToSubtree(Mob_List_Box);
        }
    }
}
