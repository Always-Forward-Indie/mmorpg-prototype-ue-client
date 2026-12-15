#include "UI/QuestJournalWidget.h"
#include "UI/Window/WindowManager.h"
#include "MyGameInstance.h"
#include "Gameplay/Quest/QuestManager.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBox.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Services/LocalizationSubsystem.h"
#include "Engine/GameInstance.h"

void UQuestJournalWidget::NativeConstruct()
{
    WindowId = TEXT("QuestJournal");
    WindowKind = EWindowKind::Modeless;
    Super::NativeConstruct();

    if (CloseButton)
    {
        CloseButton->OnClicked.AddDynamic(this, &UQuestJournalWidget::HandleCloseButtonClicked);
    }

    // Position window in the center of the viewport initially
    PlaceAtDefault();

    SetVisibility(ESlateVisibility::Collapsed);

    if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (UWindowManager* WM = GI->GetWindowManager())
        {
            WM->RegisterWindow(this);
        }
    }

    if (ULocalizationSubsystem* LocSys = GetLocSys())
    {
        LocSys->OnLocaleChanged.AddDynamic(this, &UQuestJournalWidget::HandleLocaleChanged);
    }
}

void UQuestJournalWidget::NativeDestruct()
{
    if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (UWindowManager* WM = GI->GetWindowManager())
        {
            WM->UnregisterWindow(this);
        }
    }
    if (ULocalizationSubsystem* LocSys = GetLocSys())
    {
        LocSys->OnLocaleChanged.RemoveDynamic(this, &UQuestJournalWidget::HandleLocaleChanged);
    }
    Super::NativeDestruct();
}

void UQuestJournalWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
}

void UQuestJournalWidget::BindToQuestManager(UQuestManager* InQuestManager)
{
    if (!InQuestManager)
    {
        return;
    }

    // Unbind from old manager
    if (QuestManager)
    {
        QuestManager->OnQuestUpdatedDelegate.RemoveDynamic(this, &UQuestJournalWidget::HandleQuestUpdated);
        QuestManager->OnQuestOfferedDelegate.RemoveDynamic(this, &UQuestJournalWidget::HandleQuestOffered);
        QuestManager->OnQuestTurnedInDelegate.RemoveDynamic(this, &UQuestJournalWidget::HandleQuestTurnedIn);
    }

    QuestManager = InQuestManager;

    QuestManager->OnQuestUpdatedDelegate.AddDynamic(this, &UQuestJournalWidget::HandleQuestUpdated);
    QuestManager->OnQuestOfferedDelegate.AddDynamic(this, &UQuestJournalWidget::HandleQuestOffered);
    QuestManager->OnQuestTurnedInDelegate.AddDynamic(this, &UQuestJournalWidget::HandleQuestTurnedIn);

    RefreshQuestList();
}

