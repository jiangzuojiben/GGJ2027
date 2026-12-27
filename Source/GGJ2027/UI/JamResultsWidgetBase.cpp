// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/JamResultsWidgetBase.h"
#include "Localization/GameJamLocalizationSubsystem.h"
#include "CommonTextBlock.h"
#include "CommonButtonBase.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/Font.h"
#include "Flow/GameJamFlowSubsystem.h"
#include "Engine/GameInstance.h"

UJamResultsWidgetBase::UJamResultsWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputConfig = EJamWidgetInputMode::Menu;
	bSupportsActivationFocus = true;
}

void UJamResultsWidgetBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Btn_Retry)
	{
		Btn_Retry->OnClicked().AddUObject(this, &UJamResultsWidgetBase::HandleRetryClicked);
	}
	if (Btn_MainMenu)
	{
		Btn_MainMenu->OnClicked().AddUObject(this, &UJamResultsWidgetBase::HandleMainMenuClicked);
	}
}

UWidget* UJamResultsWidgetBase::NativeGetDesiredFocusTarget() const
{
	if (Btn_Retry)
	{
		return Btn_Retry;
	}
	if (Btn_MainMenu)
	{
		return Btn_MainMenu;
	}
	return Super::NativeGetDesiredFocusTarget();
}

void UJamResultsWidgetBase::SetMatchResult(const FJamMatchResult& InResult)
{
	CachedResult = InResult;
	RefreshResultDisplay();
	BP_OnMatchResultUpdated(CachedResult);
}

void UJamResultsWidgetBase::RefreshResultDisplay()
{
	if (Text_Title)
	{
		Text_Title->SetText(CachedResult.TitleText);
	}
	if (Text_Subtitle)
	{
		Text_Subtitle->SetText(CachedResult.SubtitleText);
		Text_Subtitle->SetVisibility(CachedResult.SubtitleText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}

	if (Box_StatsContainer && WidgetTree)
	{
		Box_StatsContainer->ClearChildren();
		for (const TPair<FString, FString>& Pair : CachedResult.SummaryStats)
		{
			if (UTextBlock* StatLine = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass()))
			{
				StatLine->SetText(FText::FromString(FString::Printf(TEXT("%s:  %s"), *Pair.Key, *Pair.Value)));
				FSlateFontInfo FontInfo = StatLine->GetFont();
				if (UFont* PrimaryFont = UGameJamLocalizationSubsystem::GetPrimaryUIFont())
				{
					FontInfo.FontObject = PrimaryFont;
					FontInfo.TypefaceFontName = NAME_None;
				}
				FontInfo.Size = 18;
				StatLine->SetFont(FontInfo);
				Box_StatsContainer->AddChild(StatLine);
			}
		}
	}
}

void UJamResultsWidgetBase::HandleRetryClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->RestartCurrentGameplay();
		}
	}
}

void UJamResultsWidgetBase::HandleMainMenuClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->ReturnToMainMenu();
		}
	}
}
