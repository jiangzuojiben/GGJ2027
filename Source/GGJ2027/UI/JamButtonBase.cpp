// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/JamButtonBase.h"
#include "Audio/GameJamAudioSubsystem.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Engine/GameInstance.h"

UJamButtonBase::UJamButtonBase()
{
}

void UJamButtonBase::SetButtonText(const FText& InText)
{
	ButtonText = InText;
	if (LabelText)
	{
		LabelText->SetText(ButtonText);
	}
}

void UJamButtonBase::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (LabelText && !ButtonText.IsEmpty())
	{
		LabelText->SetText(ButtonText);
	}
	RefreshVisualState();
}

void UJamButtonBase::NativeOnHovered()
{
	Super::NativeOnHovered();
	RefreshVisualState();

	if (bPlayHoverSound)
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UGameJamAudioSubsystem* AudioSub = GI->GetSubsystem<UGameJamAudioSubsystem>())
			{
				AudioSub->PlayUISound(EJamUISoundType::Hover);
			}
		}
	}
}

void UJamButtonBase::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
	RefreshVisualState();
}

void UJamButtonBase::NativeOnClicked()
{
	Super::NativeOnClicked();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamAudioSubsystem* AudioSub = GI->GetSubsystem<UGameJamAudioSubsystem>())
		{
			AudioSub->PlayUISound(ClickSoundType);
		}
	}
}

void UJamButtonBase::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bHasKeyboardOrGamepadFocus = true;
	RefreshVisualState();
}

void UJamButtonBase::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bHasKeyboardOrGamepadFocus = false;
	RefreshVisualState();
}

void UJamButtonBase::RefreshVisualState()
{
	if (BackgroundBorder)
	{
		const bool bHighlighted = IsHovered() || bHasKeyboardOrGamepadFocus;
		BackgroundBorder->SetBrushColor(bHighlighted ? HighlightTint : NormalTint);
	}
}
