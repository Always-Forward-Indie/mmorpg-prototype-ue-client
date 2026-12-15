// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/Window/WindowFrameWidget.h"
#include <Components/TextBlock.h>
#include <Components/Button.h>
#include "Components/CanvasPanelSlot.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "MessageBoxPopup.generated.h"

// Делегаты для обработки нажатий кнопок
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMessageBoxDelegate);

/**
 * 
 */
UCLASS()
class PROTOTYPING_API UMessageBoxPopup : public UWindowFrameWidget
{
	GENERATED_BODY()
	
    public:
    // Конструктор, где делаем виджет фокусируемым
    UMessageBoxPopup(const FObjectInitializer& ObjectInitializer);

    public:
        // Текст заголовка (должен быть привязан из дизайнера)
        // Текст сообщения (должен быть привязан из дизайнера)
        UPROPERTY(meta = (BindWidget), BlueprintReadOnly, Category = "MessageBox")
        class UTextBlock* MessageText;

        // Кнопка "Left" (привязана из дизайнера)
        UPROPERTY(meta = (BindWidget), BlueprintReadOnly, Category = "MessageBox")
        class UButton* LeftButton;

        // Кнопка "Right" (привязана из дизайнера)
        UPROPERTY(meta = (BindWidget), BlueprintReadOnly, Category = "MessageBox")
        class UButton* RightButton;

        // Делегаты, которые будут вызываться при нажатии кнопок
        UPROPERTY(BlueprintAssignable, Category = "MessageBox")
        FMessageBoxDelegate OnLeftButtonClicked;

        UPROPERTY(BlueprintAssignable, Category = "MessageBox")
        FMessageBoxDelegate OnRightButtonClicked;

        // Функция для установки текста сообщения и надписей на кнопках
        UFUNCTION(BlueprintCallable, Category = "MessageBox")
        void SetupMessageBox(const FText& InTitle, const FText& InMessage, const FText& InLeftButtonLabel, const FText& InRightButtonLabel);



    protected:
        virtual void NativeConstruct() override;
        virtual void NativeDestruct() override;

    private:
        UFUNCTION()
        void HandleLeftButtonClicked();

        UFUNCTION()
        void HandleRightButtonClicked();




};
