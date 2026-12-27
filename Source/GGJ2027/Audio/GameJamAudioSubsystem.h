// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/GameJamTypes.h"
#include "GameJamAudioSubsystem.generated.h"

class UAudioComponent;
class USoundBase;
class USoundMix;
class USoundClass;

/**
 * Persistent audio manager providing dual-deck BGM crossfading across streamed sublevels,
 * 4-bus SoundMix/SoundClass volume control, and centralized UI sound playback.
 */
UCLASS()
class GGJ2027_API UGameJamAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Prepares the master sound mix and reapplies cached bus volumes in the given world. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Audio")
	void InitializeForWorld(UWorld* TargetWorld);

	/** Crossfades to a new BGM track. Seamless no-op if already playing unless bRestartIfSame is true. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Audio")
	void PlayMusic(USoundBase* NewTrack, float FadeDuration = -1.0f, bool bRestartIfSame = false);

	/** Fades out and stops active BGM. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Audio")
	void StopMusic(float FadeDuration = 0.5f);

	/** Plays a configured UI feedback sound. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Audio")
	void PlayUISound(EJamUISoundType SoundType);

	/** Applies normalized [0..1] bus volumes via the configured SoundMix and SoundClasses. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Audio")
	void ApplyBusVolumes(float MasterVolume, float MusicVolume, float SFXVolume, float UIVolume);

	UFUNCTION(BlueprintPure, Category = "GameJam|Audio")
	USoundBase* GetCurrentMusicTrack() const { return CurrentMusicTrack; }

private:
	UAudioComponent* AcquireNextMusicDeck(UWorld* World);

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicDeckA;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicDeckB;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> CurrentMusicTrack;

	bool bUsingDeckA = false;
	bool bSoundMixPushed = false;

	float CachedMaster = 1.0f;
	float CachedMusic = 0.8f;
	float CachedSFX = 1.0f;
	float CachedUI = 1.0f;
};
