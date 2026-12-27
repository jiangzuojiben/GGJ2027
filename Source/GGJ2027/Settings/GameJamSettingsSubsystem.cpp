// Copyright Epic Games, Inc. All Rights Reserved.

#include "Settings/GameJamSettingsSubsystem.h"
#include "Settings/JamSettingsSaveGame.h"
#include "Audio/GameJamAudioSubsystem.h"
#include "Localization/GameJamLocalizationSubsystem.h"
#include "Core/GameJamProjectSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/GameInstance.h"

void UGameJamSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UGameJamAudioSubsystem>();
	Collection.InitializeDependency<UGameJamLocalizationSubsystem>();
	ActiveSlotName = UJamSettingsSaveGame::DefaultSlotName;
	LoadSettings();
}

FString UGameJamSettingsSubsystem::ResolveSlotName(const FString& SlotOverride) const
{
	return SlotOverride.IsEmpty() ? ActiveSlotName : SlotOverride;
}

void UGameJamSettingsSubsystem::LoadSettings(const FString& SlotOverride)
{
	const FString Slot = ResolveSlotName(SlotOverride);
	ActiveSlotName = Slot;

	if (UGameplayStatics::DoesSaveGameExist(Slot, UJamSettingsSaveGame::DefaultUserIndex))
	{
		ActiveSave = Cast<UJamSettingsSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, UJamSettingsSaveGame::DefaultUserIndex));
	}

	if (!ActiveSave)
	{
		ActiveSave = Cast<UJamSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UJamSettingsSaveGame::StaticClass()));
		if (ActiveSave)
		{
			if (const UGameJamProjectSettings* ProjSettings = UGameJamProjectSettings::Get())
			{
				if (!ProjSettings->DefaultLanguageCode.IsEmpty())
				{
					ActiveSave->LanguageCode = ProjSettings->DefaultLanguageCode;
				}
			}
		}
	}

	ApplyAudioSettingsToWorld();
	ApplyLanguageSettings();
	OnSettingsChanged.Broadcast();
}

bool UGameJamSettingsSubsystem::SaveSettings(const FString& SlotOverride)
{
	if (!ActiveSave)
	{
		ActiveSave = Cast<UJamSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UJamSettingsSaveGame::StaticClass()));
	}

	const FString Slot = ResolveSlotName(SlotOverride);
	ActiveSlotName = Slot;
	const bool bSaved = UGameplayStatics::SaveGameToSlot(ActiveSave, Slot, UJamSettingsSaveGame::DefaultUserIndex);
	OnSettingsChanged.Broadcast();
	return bSaved;
}

void UGameJamSettingsSubsystem::ResetToDefaults(bool bSaveImmediately)
{
	ActiveSave = Cast<UJamSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UJamSettingsSaveGame::StaticClass()));
	if (ActiveSave)
	{
		if (const UGameJamProjectSettings* ProjSettings = UGameJamProjectSettings::Get())
		{
			if (!ProjSettings->DefaultLanguageCode.IsEmpty())
			{
				ActiveSave->LanguageCode = ProjSettings->DefaultLanguageCode;
			}
		}
	}
	ApplyAudioSettingsToWorld();
	ApplyLanguageSettings();
	if (bSaveImmediately)
	{
		SaveSettings();
	}
	else
	{
		OnSettingsChanged.Broadcast();
	}
}

void UGameJamSettingsSubsystem::SetBusVolume(EJamAudioBus Bus, float NewVolume, bool bApplyImmediately)
{
	if (!ActiveSave)
	{
		ActiveSave = Cast<UJamSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UJamSettingsSaveGame::StaticClass()));
	}

	const float Clamped = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	switch (Bus)
	{
	case EJamAudioBus::Master:
		ActiveSave->MasterVolume = Clamped;
		break;
	case EJamAudioBus::Music:
		ActiveSave->MusicVolume = Clamped;
		break;
	case EJamAudioBus::SFX:
		ActiveSave->SFXVolume = Clamped;
		break;
	case EJamAudioBus::UI:
		ActiveSave->UIVolume = Clamped;
		break;
	}

	if (bApplyImmediately)
	{
		ApplyAudioSettingsToWorld();
	}
	OnSettingsChanged.Broadcast();
}

float UGameJamSettingsSubsystem::GetBusVolume(EJamAudioBus Bus) const
{
	if (!ActiveSave)
	{
		return 1.0f;
	}

	switch (Bus)
	{
	case EJamAudioBus::Master:
		return ActiveSave->MasterVolume;
	case EJamAudioBus::Music:
		return ActiveSave->MusicVolume;
	case EJamAudioBus::SFX:
		return ActiveSave->SFXVolume;
	case EJamAudioBus::UI:
		return ActiveSave->UIVolume;
	default:
		return 1.0f;
	}
}

void UGameJamSettingsSubsystem::ApplyAudioSettingsToWorld()
{
	if (!ActiveSave || !GetGameInstance())
	{
		return;
	}

	if (UGameJamAudioSubsystem* AudioSub = GetGameInstance()->GetSubsystem<UGameJamAudioSubsystem>())
	{
		AudioSub->ApplyBusVolumes(
			ActiveSave->MasterVolume,
			ActiveSave->MusicVolume,
			ActiveSave->SFXVolume,
			ActiveSave->UIVolume);
	}
}

void UGameJamSettingsSubsystem::SetMouseSensitivity(float NewSensitivity)
{
	if (!ActiveSave)
	{
		ActiveSave = Cast<UJamSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UJamSettingsSaveGame::StaticClass()));
	}
	ActiveSave->MouseSensitivity = FMath::Clamp(NewSensitivity, 0.05f, 5.0f);
	OnSettingsChanged.Broadcast();
}

float UGameJamSettingsSubsystem::GetMouseSensitivity() const
{
	return ActiveSave ? ActiveSave->MouseSensitivity : 1.0f;
}

void UGameJamSettingsSubsystem::SetInvertYAxis(bool bInvert)
{
	if (!ActiveSave)
	{
		ActiveSave = Cast<UJamSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UJamSettingsSaveGame::StaticClass()));
	}
	ActiveSave->bInvertYAxis = bInvert;
	OnSettingsChanged.Broadcast();
}

bool UGameJamSettingsSubsystem::GetInvertYAxis() const
{
	return ActiveSave ? ActiveSave->bInvertYAxis : false;
}

void UGameJamSettingsSubsystem::SetWindowMode(EWindowMode::Type NewMode)
{
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UserSettings->SetFullscreenMode(NewMode);
	}
}

TEnumAsByte<EWindowMode::Type> UGameJamSettingsSubsystem::GetWindowMode() const
{
	if (const UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		return UserSettings->GetFullscreenMode();
	}
	return EWindowMode::WindowedFullscreen;
}

void UGameJamSettingsSubsystem::SetScreenResolution(FIntPoint NewResolution)
{
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		if (NewResolution.X > 0 && NewResolution.Y > 0)
		{
			UserSettings->SetScreenResolution(NewResolution);
		}
	}
}

FIntPoint UGameJamSettingsSubsystem::GetScreenResolution() const
{
	if (const UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		return UserSettings->GetScreenResolution();
	}
	return FIntPoint(1920, 1080);
}

TArray<FIntPoint> UGameJamSettingsSubsystem::GetSupportedResolutions() const
{
	TArray<FIntPoint> Resolutions;
	if (!UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions) || Resolutions.IsEmpty())
	{
		Resolutions = { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440) };
	}
	return Resolutions;
}

void UGameJamSettingsSubsystem::SetOverallScalabilityLevel(int32 QualityLevel)
{
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UserSettings->SetOverallScalabilityLevel(FMath::Clamp(QualityLevel, 0, 4));
	}
}

int32 UGameJamSettingsSubsystem::GetOverallScalabilityLevel() const
{
	if (const UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const int32 Level = UserSettings->GetOverallScalabilityLevel();
		return Level >= 0 ? Level : 3;
	}
	return 3;
}

void UGameJamSettingsSubsystem::SetVSyncEnabled(bool bEnable)
{
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UserSettings->SetVSyncEnabled(bEnable);
	}
}

bool UGameJamSettingsSubsystem::IsVSyncEnabled() const
{
	if (const UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		return UserSettings->IsVSyncEnabled();
	}
	return false;
}

void UGameJamSettingsSubsystem::ApplyVideoSettings()
{
	if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		UserSettings->ApplySettings(false);
		UserSettings->SaveSettings();
	}
}

void UGameJamSettingsSubsystem::SetLanguageCode(const FString& NewCultureCode, bool bApplyImmediately)
{
	if (!ActiveSave)
	{
		ActiveSave = Cast<UJamSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UJamSettingsSaveGame::StaticClass()));
	}
	if (ActiveSave && !NewCultureCode.IsEmpty())
	{
		ActiveSave->LanguageCode = NewCultureCode;
	}
	if (bApplyImmediately)
	{
		ApplyLanguageSettings();
	}
	OnSettingsChanged.Broadcast();
}

FString UGameJamSettingsSubsystem::GetLanguageCode() const
{
	if (ActiveSave && !ActiveSave->LanguageCode.IsEmpty())
	{
		return ActiveSave->LanguageCode;
	}
	if (const UGameJamProjectSettings* ProjSettings = UGameJamProjectSettings::Get())
	{
		if (!ProjSettings->DefaultLanguageCode.IsEmpty())
		{
			return ProjSettings->DefaultLanguageCode;
		}
	}
	return TEXT("zh-Hans");
}

void UGameJamSettingsSubsystem::ApplyLanguageSettings()
{
	if (!GetGameInstance())
	{
		return;
	}
	if (UGameJamLocalizationSubsystem* LocSub = GetGameInstance()->GetSubsystem<UGameJamLocalizationSubsystem>())
	{
		LocSub->SetLanguage(GetLanguageCode());
	}
}
