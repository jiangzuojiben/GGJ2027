// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/GameJamTypes.h"
#include "GameFramework/GameUserSettings.h"
#include "GameJamSettingsSubsystem.generated.h"

class UJamSettingsSaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnJamSettingsChanged);

/**
 * Unified facade for persistent audio/control SaveGame preferences and UGameUserSettings display/scalability options.
 */
UCLASS()
class GGJ2027_API UGameJamSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings")
	void LoadSettings(const FString& SlotOverride = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings")
	bool SaveSettings(const FString& SlotOverride = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings")
	void ResetToDefaults(bool bSaveImmediately = true);

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Audio")
	void SetBusVolume(EJamAudioBus Bus, float NewVolume, bool bApplyImmediately = true);

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Audio")
	float GetBusVolume(EJamAudioBus Bus) const;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Audio")
	void ApplyAudioSettingsToWorld();

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Controls")
	void SetMouseSensitivity(float NewSensitivity);

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Controls")
	float GetMouseSensitivity() const;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Controls")
	void SetInvertYAxis(bool bInvert);

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Controls")
	bool GetInvertYAxis() const;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Video")
	void SetWindowMode(EWindowMode::Type NewMode);

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Video")
	TEnumAsByte<EWindowMode::Type> GetWindowMode() const;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Video")
	void SetScreenResolution(FIntPoint NewResolution);

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Video")
	FIntPoint GetScreenResolution() const;

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Video")
	TArray<FIntPoint> GetSupportedResolutions() const;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Video")
	void SetOverallScalabilityLevel(int32 QualityLevel);

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Video")
	int32 GetOverallScalabilityLevel() const;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Video")
	void SetVSyncEnabled(bool bEnable);

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Video")
	bool IsVSyncEnabled() const;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Video")
	void ApplyVideoSettings();

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Localization")
	void SetLanguageCode(const FString& NewCultureCode, bool bApplyImmediately = true);

	UFUNCTION(BlueprintPure, Category = "GameJam|Settings|Localization")
	FString GetLanguageCode() const;

	UFUNCTION(BlueprintCallable, Category = "GameJam|Settings|Localization")
	void ApplyLanguageSettings();

	UPROPERTY(BlueprintAssignable, Category = "GameJam|Settings")
	FOnJamSettingsChanged OnSettingsChanged;

private:
	FString ResolveSlotName(const FString& SlotOverride) const;

	UPROPERTY(Transient)
	TObjectPtr<UJamSettingsSaveGame> ActiveSave;

	FString ActiveSlotName;
};
