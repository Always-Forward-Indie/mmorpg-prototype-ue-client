// Fill out your copyright notice in the Description page of Project Settings.


#include "Gameplay/UI/MessageBoxPopup.h"
#include "UI/Window/WindowManager.h"
#include "MyGameInstance.h"


// Конструктор – делаем виджет фокусируемым
UMessageBoxPopup::UMessageBoxPopup(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SetIsFocusable(true);
}

void UMessageBoxPopup::NativeConstruct()
{
    WindowId = TEXT("MessageBox");
    WindowKind = EWindowKind::Modal;
    Super::NativeConstruct();

    // Authored spot + cascade (frame owns anchors/alignment/position).
    PlaceAtDefault();

    if (UMyGameInstance* GI = Cast<UMyGameInstance>(GetGameInstance()))
    {
        if (UWindowManager* WM = GI->GetWindowManager())
        {
            WM->RegisterWindow(this);
        }
    }

    if (LeftButton)
    {
        // Привязываем обработчик для кнопки "Left"
        LeftButton->OnClicked.AddDynamic(this, &UMessageBoxPopup::HandleLeftButtonClicked);
    }

    if (RightButton)
    {
        // Привязываем обработчик для кнопки "Right"
        RightButton->OnClicked.AddDynamic(this, &UMessageBoxPopup::HandleRightButtonClicked);
    }
}

void UMessageBoxPopup::SetupMessageBox(const FText& InTitle, const FText& InMessage, const FText& InLeftButtonLabel, const FText& InRightButtonLabel)
{
    if (TitleText)
    {
        TitleText->SetText(InTitle);
    }

    if (MessageText)
    {
        MessageText->SetText(InMessage);
    }

    // Предполагается, что текст для кнопки является первым дочерним элементом кнопки.
    if (LeftButton && LeftButton->GetChildAt(0))
    {
        if (UTextBlock* LeftButtonText = Cast<UTextBlock>(LeftButton->GetChildAt(0)))
        {
            LeftButtonText->SetText(InLeftButtonLabel);
        }
    }

    if (RightButton && RightButton->GetChildAt(0))
    {
        if (UTextBlock* RightButtonText = Cast<UTextBlock>(RightButton->GetChildAt(0)))
        {
            RightButtonText->SetText(InRightButtonLabel);
        }
    }
}



void UMessageBoxPopup::NativeDestruct()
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

void UMessageBoxPopup::HandleLeftButtonClicked()
{
    OnLeftButtonClicked.Broadcast();
}

void UMessageBoxPopup::HandleRightButtonClicked()
{
    OnRightButtonClicked.Broadcast();
}