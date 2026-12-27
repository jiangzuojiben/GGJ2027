// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Core/GameJamTypes.h"
#include "GameJamProjectSettings.generated.h"

class UWorld;
class UCommonActivatableWidget;
class UJamRootLayoutWidget;
class UJamResultsWidgetBase;
class UInputMappingContext;
class UInputAction;
class USoundMix;
class USoundClass;
class USoundBase;
class UFont;
class UStringTable;
class UDataTable;

/**
 * Central gameplay-agnostic configuration for the Game Jam Starter template.
 * Editable in Project Settings -> Game -> Game Jam Starter.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Game Jam Starter"))
class GGJ2027_API UGameJamProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UGameJamProjectSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	static const UGameJamProjectSettings* Get()
	{
		return GetDefault<UGameJamProjectSettings>();
	}

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Maps")
	TSoftObjectPtr<UWorld> PersistentShellMap;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Maps")
	TSoftObjectPtr<UWorld> MenuBackdropMap;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Maps")
	TSoftObjectPtr<UWorld> DefaultGameplayMap;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Maps")
	TMap<FName, TSoftObjectPtr<UWorld>> GameplayMapRegistry;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSoftClassPtr<UJamRootLayoutWidget> RootLayoutClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSoftClassPtr<UCommonActivatableWidget> MainMenuClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSoftClassPtr<UCommonActivatableWidget> GameplayHUDClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSoftClassPtr<UCommonActivatableWidget> PauseMenuClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSoftClassPtr<UJamResultsWidgetBase> ResultsScreenClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSoftClassPtr<UCommonActivatableWidget> SettingsScreenClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSoftClassPtr<UCommonActivatableWidget> LoadingOverlayClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Typography")
	TSoftObjectPtr<UFont> PrimaryUIFont;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Localization")
	FString DefaultLanguageCode = TEXT("zh-Hans");

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Localization")
	TArray<FJamLanguageOption> SupportedLanguages;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Localization")
	TSoftObjectPtr<UStringTable> PrimaryUIStringTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Localization")
	TSoftObjectPtr<UDataTable> LocalizationDataTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input")
	TSoftObjectPtr<UInputMappingContext> SystemInputMappingContext;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Input")
	TSoftObjectPtr<UInputAction> PauseInputAction;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundMix> MasterSoundMix;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundClass> MasterSoundClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundClass> MusicSoundClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundClass> SFXSoundClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundClass> UISoundClass;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundBase> MenuMusic;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TSoftObjectPtr<USoundBase> DefaultGameplayMusic;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TMap<EJamUISoundType, TSoftObjectPtr<USoundBase>> UISounds;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Transitions", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float MinimumLoadingOverlayDuration = 0.25f;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Transitions", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float DefaultMusicFadeDuration = 0.6f;
};
