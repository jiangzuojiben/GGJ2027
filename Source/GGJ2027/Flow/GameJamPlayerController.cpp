// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flow/GameJamPlayerController.h"
#include "Flow/GameJamFlowSubsystem.h"
#include "Core/GameJamProjectSettings.h"
#include "UI/JamRootLayoutWidget.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"

AGameJamPlayerController::AGameJamPlayerController()
{
}

void AGameJamPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		EnsureRootLayout();

		if (ULocalPlayer* LP = GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* InputSub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				if (const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get())
				{
					if (UInputMappingContext* SystemIMC = Settings->SystemInputMappingContext.LoadSynchronous())
					{
						InputSub->AddMappingContext(SystemIMC, 100);
					}
				}
			}
		}
	}
}

void AGameJamPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get())
	{
		CachedPauseAction = Settings->PauseInputAction.LoadSynchronous();
	}

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (CachedPauseAction)
		{
			CachedPauseAction->bTriggerWhenPaused = true;
			EIC->BindAction(CachedPauseAction, ETriggerEvent::Started, this, &AGameJamPlayerController::HandlePauseInputTriggered);
		}
	}

	// Fallback key binding so Escape / Gamepad Start works even if input assets are replaced
	if (InputComponent && !CachedPauseAction)
	{
		FInputKeyBinding EscBinding(FInputChord(EKeys::Escape), IE_Pressed);
		EscBinding.bExecuteWhenPaused = true;
		EscBinding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &AGameJamPlayerController::HandlePauseInputTriggered);
		InputComponent->KeyBindings.Add(MoveTemp(EscBinding));
	}
}

UJamRootLayoutWidget* AGameJamPlayerController::EnsureRootLayout()
{
	if (!IsLocalController())
	{
		return nullptr;
	}

	if (IsValid(RootLayoutWidget))
	{
		return RootLayoutWidget;
	}

	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!Settings)
	{
		return nullptr;
	}

	if (TSubclassOf<UJamRootLayoutWidget> LayoutClass = Settings->RootLayoutClass.LoadSynchronous())
	{
		RootLayoutWidget = CreateWidget<UJamRootLayoutWidget>(this, LayoutClass);
		if (RootLayoutWidget)
		{
			RootLayoutWidget->AddToViewport(0);
		}
	}

	return RootLayoutWidget;
}

void AGameJamPlayerController::HandlePauseInputTriggered()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->TogglePause();
		}
	}
}
