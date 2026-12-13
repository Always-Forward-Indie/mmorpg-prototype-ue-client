#include "UI/Window/WindowManager.h"
#include "UI/Window/WindowFrameWidget.h"
#include "Prototyping.h"

UWindowManager::UWindowManager()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWindowManager::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: ready"));
}

void UWindowManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	WindowStack.Empty();
	Super::EndPlay(EndPlayReason);
}

void UWindowManager::RegisterWindow(UWindowFrameWidget* Window)
{
	if (!IsValid(Window) || WindowStack.Contains(Window))
	{
		return;
	}
	WindowStack.Add(Window);
	Window->OnWindowFocusRequested.RemoveDynamic(this, &UWindowManager::HandleFrameFocus);
	Window->OnWindowFocusRequested.AddDynamic(this, &UWindowManager::HandleFrameFocus);
	Window->OnWindowClosed.RemoveDynamic(this, &UWindowManager::HandleFrameClosed);
	Window->OnWindowClosed.AddDynamic(this, &UWindowManager::HandleFrameClosed);
}

void UWindowManager::UnregisterWindow(UWindowFrameWidget* Window)
{
	if (!IsValid(Window))
	{
		return;
	}
	Window->OnWindowFocusRequested.RemoveDynamic(this, &UWindowManager::HandleFrameFocus);
	Window->OnWindowClosed.RemoveDynamic(this, &UWindowManager::HandleFrameClosed);
	WindowStack.Remove(Window);
}

void UWindowManager::BringToFront(UWindowFrameWidget* Window)
{
	if (!IsValid(Window) || !WindowStack.Contains(Window))
	{
		return;
	}
	WindowStack.Remove(Window);
	WindowStack.Add(Window);
	// Viewport Z-order stays owned by the creator in slice 1 (UIManager BPs).
	// The stack order is the source of truth for GetTopWindow/HasModalOpen.
	UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: front '%s' depth=%d"),
		*Window->WindowId.ToString(), WindowStack.Num());
}

bool UWindowManager::HasAnyOpen() const
{
	for (const UWindowFrameWidget* W : WindowStack)
	{
		if (IsValid(W) && W->GetVisibility() == ESlateVisibility::Visible)
		{
			return true;
		}
	}
	return false;
}

bool UWindowManager::HasModalOpen() const
{
	for (const UWindowFrameWidget* W : WindowStack)
	{
		if (IsValid(W) && W->GetVisibility() == ESlateVisibility::Visible && W->WindowKind == EWindowKind::Modal)
		{
			return true;
		}
	}
	return false;
}

UWindowFrameWidget* UWindowManager::GetTopWindow() const
{
	for (int32 i = WindowStack.Num() - 1; i >= 0; --i)
	{
		UWindowFrameWidget* W = WindowStack[i];
		if (IsValid(W) && W->GetVisibility() == ESlateVisibility::Visible)
		{
			return W;
		}
	}
	return nullptr;
}

void UWindowManager::HandleFrameFocus(UUserWidget* Widget)
{
	BringToFront(Cast<UWindowFrameWidget>(Widget));
}

void UWindowManager::HandleFrameClosed(UUserWidget* Widget)
{
	UWindowFrameWidget* Frame = Cast<UWindowFrameWidget>(Widget);
	if (IsValid(Frame) && WindowStack.Num() > 0 && WindowStack.Last() == Frame)
	{
		UE_LOG(LogGameplay, Verbose, TEXT("WindowManager: top window closed"));
	}
}
