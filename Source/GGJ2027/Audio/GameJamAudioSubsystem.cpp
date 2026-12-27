// Copyright Epic Games, Inc. All Rights Reserved.

#include "Audio/GameJamAudioSubsystem.h"
#include "Core/GameJamProjectSettings.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundClass.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"

void UGameJamAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UGameJamAudioSubsystem::Deinitialize()
{
	MusicDeckA = nullptr;
	MusicDeckB = nullptr;
	CurrentMusicTrack = nullptr;
	Super::Deinitialize();
}

void UGameJamAudioSubsystem::InitializeForWorld(UWorld* TargetWorld)
{
	if (!TargetWorld)
	{
		return;
	}

	bSoundMixPushed = false;
	ApplyBusVolumes(CachedMaster, CachedMusic, CachedSFX, CachedUI);
}

UAudioComponent* UGameJamAudioSubsystem::AcquireNextMusicDeck(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}

	bUsingDeckA = !bUsingDeckA;
	TObjectPtr<UAudioComponent>& TargetSlot = bUsingDeckA ? MusicDeckA : MusicDeckB;

	if (!IsValid(TargetSlot) || TargetSlot->GetWorld() != World)
	{
		TargetSlot = NewObject<UAudioComponent>(World);
		if (TargetSlot)
		{
			TargetSlot->bAutoActivate = false;
			TargetSlot->bAutoDestroy = false;
			TargetSlot->bIsUISound = true;
			TargetSlot->bAllowSpatialization = false;
			if (const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get())
			{
				if (USoundClass* MusicClass = Settings->MusicSoundClass.LoadSynchronous())
				{
					TargetSlot->SoundClassOverride = MusicClass;
				}
			}
			TargetSlot->RegisterComponentWithWorld(World);
		}
	}

	return TargetSlot;
}

void UGameJamAudioSubsystem::PlayMusic(USoundBase* NewTrack, float FadeDuration, bool bRestartIfSame)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	if (!NewTrack)
	{
		StopMusic(FadeDuration >= 0.0f ? FadeDuration : 0.5f);
		return;
	}

	UAudioComponent* ActiveDeck = bUsingDeckA ? MusicDeckA.Get() : MusicDeckB.Get();
	if (!bRestartIfSame && CurrentMusicTrack == NewTrack && IsValid(ActiveDeck) && ActiveDeck->IsPlaying())
	{
		return;
	}

	const float ResolvedFade = FadeDuration >= 0.0f
		? FadeDuration
		: UGameJamProjectSettings::Get()->DefaultMusicFadeDuration;

	if (IsValid(ActiveDeck) && ActiveDeck->IsPlaying())
	{
		ActiveDeck->FadeOut(ResolvedFade, 0.0f);
	}

	if (UAudioComponent* NextDeck = AcquireNextMusicDeck(World))
	{
		NextDeck->SetSound(NewTrack);
		NextDeck->FadeIn(ResolvedFade, 1.0f);
		CurrentMusicTrack = NewTrack;
	}
}

void UGameJamAudioSubsystem::StopMusic(float FadeDuration)
{
	const float ResolvedFade = FMath::Max(0.0f, FadeDuration);
	if (IsValid(MusicDeckA) && MusicDeckA->IsPlaying())
	{
		MusicDeckA->FadeOut(ResolvedFade, 0.0f);
	}
	if (IsValid(MusicDeckB) && MusicDeckB->IsPlaying())
	{
		MusicDeckB->FadeOut(ResolvedFade, 0.0f);
	}
	CurrentMusicTrack = nullptr;
}

void UGameJamAudioSubsystem::PlayUISound(EJamUISoundType SoundType)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!Settings)
	{
		return;
	}

	if (const TSoftObjectPtr<USoundBase>* FoundSound = Settings->UISounds.Find(SoundType))
	{
		if (USoundBase* LoadedSound = FoundSound->LoadSynchronous())
		{
			UGameplayStatics::PlaySound2D(World, LoadedSound);
		}
	}
}

void UGameJamAudioSubsystem::ApplyBusVolumes(float MasterVolume, float MusicVolume, float SFXVolume, float UIVolume)
{
	CachedMaster = FMath::Clamp(MasterVolume, 0.0f, 1.0f);
	CachedMusic = FMath::Clamp(MusicVolume, 0.0f, 1.0f);
	CachedSFX = FMath::Clamp(SFXVolume, 0.0f, 1.0f);
	CachedUI = FMath::Clamp(UIVolume, 0.0f, 1.0f);

	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!Settings)
	{
		return;
	}

	USoundMix* MasterMix = Settings->MasterSoundMix.LoadSynchronous();
	if (!MasterMix)
	{
		return;
	}

	if (!bSoundMixPushed)
	{
		UGameplayStatics::PushSoundMixModifier(World, MasterMix);
		bSoundMixPushed = true;
	}

	auto ApplyClassVolume = [World, MasterMix](const TSoftObjectPtr<USoundClass>& ClassPtr, float Volume)
	{
		if (USoundClass* SoundClass = ClassPtr.LoadSynchronous())
		{
			// SoundMix treats near-zero accurately when clamped to small floor
			const float EffectiveVolume = FMath::Max(0.0001f, Volume);
			UGameplayStatics::SetSoundMixClassOverride(World, MasterMix, SoundClass, EffectiveVolume, 1.0f, 0.05f, true);
		}
	};

	ApplyClassVolume(Settings->MasterSoundClass, CachedMaster);
	ApplyClassVolume(Settings->MusicSoundClass, CachedMaster * CachedMusic);
	ApplyClassVolume(Settings->SFXSoundClass, CachedMaster * CachedSFX);
	ApplyClassVolume(Settings->UISoundClass, CachedMaster * CachedUI);
}
