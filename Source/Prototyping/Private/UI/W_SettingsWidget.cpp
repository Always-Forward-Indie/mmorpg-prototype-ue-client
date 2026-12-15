#include "UI/W_SettingsWidget.h"
#include "UI/Window/WindowManager.h"
#include "MyGameInstance.h"

void UW_SettingsWidget::NativeConstruct()
{
    WindowId = TEXT("Settings");
    WindowKind = EWindowKind::Screen;
    // Screen is fixed by default; settings drag like the rest (C++ side,
    // no BP changes): header drag moves the window.
    bOverrideBehavior = true;
    bDraggable = true;
    Super::NativeConstruct();

    if (bDelegatesBound) { return; }
    bDelegatesBound = true;

    if (Tab_AudioButton)
    {
        Tab_AudioButton->OnClicked.AddDynamic(this, &UW_SettingsWidget::HandleTabAudio);
    }

	if (Tab_GraphicsButton)
	{
		Tab_GraphicsButton->OnClicked.AddDynamic(this, &UW_SettingsWidget::HandleTabGraphics);
	}

	if (Tab_LanguageButton)
	{
		Tab_LanguageButton->OnClicked.AddDynamic(this, &UW_SettingsWidget::HandleTabLanguage);
	}

	if (Tab_ControlsButton)
	{
		Tab_ControlsButton->OnClicked.AddDynamic(this, &UW_SettingsWidget::HandleTabControls);
	}

	// Frame owns close: base CloseButton saves + hides (see CloseSettings).
	if (CloseButton)
	{
		CloseButton->OnClicked.RemoveDynamic(this, &UW_SettingsWidget::HandleClose);
		CloseButton->OnClicked.AddDynamic(this, &UW_SettingsWidget::HandleClose);
	}

    SetVisibility(ESlateVisibility::Collapsed);

    if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (UWindowManager* WM = GI->GetWindowManager())
        {
            WM->RegisterWindow(this);
        }
    }
}

void UW_SettingsWidget::NativeDestruct()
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

void UW_SettingsWidget::OpenSettings(ESettingsTab Tab)
{
    // First-show placement is ensured centrally by UWindowFrameWidget::Raise
    // (authored Center spot + cascade); reopens keep the user's position.
    // Draggable via the bOverrideBehavior override in NativeConstruct.
    SetVisibility(ESlateVisibility::Visible);
    Raise();
    SwitchToTab(Tab);
    if (UMyGameInstance* DimGI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (UWindowManager* WM = DimGI->GetWindowManager())
        {
            WM->RefreshDim();
        }
    }
}

void UW_SettingsWidget::CloseSettings()
{
    if (AudioSettingsPanel)
    {
        AudioSettingsPanel->ApplySettings();
        AudioSettingsPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    }

    if (GraphicsSettingsPanel)
    {
        GraphicsSettingsPanel->CloseWidget();
    }

    if (ControlsPanel)
    {
        // Abort a mid-capture key press; the panel itself stays visible
        // (visibility belongs to the switcher slot, not the tab content).
        ControlsPanel->CancelCapture();
    }

    SetVisibility(ESlateVisibility::Collapsed);
    OnSettingsWindowClosed.Broadcast();
    if (UMyGameInstance* DimGI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (UWindowManager* WM = DimGI->GetWindowManager())
        {
            WM->RefreshDim();
        }
    }
}

void UW_SettingsWidget::SwitchToTab(ESettingsTab Tab)
{
    ActiveTab = Tab;

    if (TabContentSwitcher)
    {
        TabContentSwitcher->SetActiveWidgetIndex(static_cast<int32>(Tab));
    }

    switch (Tab)
    {
        case ESettingsTab::Audio:
            if (AudioSettingsPanel)
            {
                AudioSettingsPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
                AudioSettingsPanel->InitializeSettings();
            }
            break;

        case ESettingsTab::Graphics:
            if (GraphicsSettingsPanel)
            {
                GraphicsSettingsPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
                GraphicsSettingsPanel->InitializeSettings();
            }
            break;

        case ESettingsTab::Language:
            if (LanguageSettingsPanel)
            {
                LanguageSettingsPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
                LanguageSettingsPanel->InitializeSettings();
            }
            break;

        case ESettingsTab::Controls:
            if (ControlsPanel)
            {
                ControlsPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
                ControlsPanel->RefreshList();
            }
            break;
    }

    OnTabChanged(Tab);
}

void UW_SettingsWidget::HandleTabAudio()
{
    SwitchToTab(ESettingsTab::Audio);
}

void UW_SettingsWidget::HandleTabGraphics()
{
    SwitchToTab(ESettingsTab::Graphics);
}

void UW_SettingsWidget::HandleTabLanguage()
{
    SwitchToTab(ESettingsTab::Language);
}

void UW_SettingsWidget::HandleTabControls()
{
    SwitchToTab(ESettingsTab::Controls);
}

void UW_SettingsWidget::HandleClose()
{
    CloseSettings();
}
