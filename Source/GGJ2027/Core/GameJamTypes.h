// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"
#include "GameJamTypes.generated.h"

namespace GameJamTags
{
	GGJ2027_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UI_Layer_Game);
	GGJ2027_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UI_Layer_GameMenu);
	GGJ2027_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UI_Layer_Menu);
	GGJ2027_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_UI_Layer_Modal);
}

UENUM(BlueprintType)
enum class EJamFlowState : uint8
{
	Boot		UMETA(DisplayName = "Boot"),
	MainMenu	UMETA(DisplayName = "Main Menu"),
	Loading		UMETA(DisplayName = "Loading"),
	InGame		UMETA(DisplayName = "In Game"),
	Paused		UMETA(DisplayName = "Paused"),
	Results		UMETA(DisplayName = "Results")
};

UENUM(BlueprintType)
enum class EJamUISoundType : uint8
{
	Hover			UMETA(DisplayName = "Hover"),
	Confirm			UMETA(DisplayName = "Confirm"),
	Back			UMETA(DisplayName = "Back"),
	Notification	UMETA(DisplayName = "Notification")
};

UENUM(BlueprintType)
enum class EJamAudioBus : uint8
{
	Master	UMETA(DisplayName = "Master"),
	Music	UMETA(DisplayName = "Music"),
	SFX		UMETA(DisplayName = "SFX"),
	UI		UMETA(DisplayName = "UI")
};

USTRUCT(BlueprintType)
struct GGJ2027_API FJamMatchResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Results")
	bool bIsVictory = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Results")
	FText TitleText = NSLOCTEXT("GameJam", "DefaultVictoryTitle", "Stage Clear");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Results")
	FText SubtitleText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Results")
	TMap<FString, FString> SummaryStats;
};

USTRUCT(BlueprintType)
struct GGJ2027_API FJamLanguageOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Localization")
	FString CultureCode = TEXT("zh-Hans");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Localization")
	FText DisplayName = FText::FromString(TEXT("简体中文"));
};

