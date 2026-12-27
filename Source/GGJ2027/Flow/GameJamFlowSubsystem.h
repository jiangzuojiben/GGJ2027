// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/GameJamTypes.h"
#include "Engine/TimerHandle.h"
#include "GameJamFlowSubsystem.generated.h"

class ULevelStreamingDynamic;
class UCommonActivatableWidget;
class UJamRootLayoutWidget;
class APlayerController;
class UWorld;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnJamFlowStateChanged, EJamFlowState, OldState, EJamFlowState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnJamMatchResultsTriggered, const FJamMatchResult&, Result);

/**
 * Core gameplay-agnostic game loop and dynamic sublevel streaming coordinator.
 * Supports both Persistent Shell mode (L_Persistent + streamed sublevels) and
 * Standalone Sublevel PIE Bootstrap mode (pressing Play directly inside any gameplay submap).
 */
UCLASS()
class GGJ2027_API UGameJamFlowSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Validates whether a transition between two flow states is permitted. */
	UFUNCTION(BlueprintPure, Category = "GameJam|Flow")
	static bool CanTransitionState(EJamFlowState FromState, EJamFlowState ToState);

	/** Entry point called by AGameJamGameMode::StartPlay. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	void BootFlow(APlayerController* PrimaryPC);

	/** Unloads gameplay sublevel, streams MenuBackdropMap, and activates Main Menu UI + BGM. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	void ReturnToMainMenu();

	/** Starts gameplay using a registered MapKey from GameJamProjectSettings (or DefaultGameplayMap when None). */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	void StartGameplay(FName MapKey = NAME_None);

	/** Starts gameplay by streaming a specific sublevel asset. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	void StartGameplayByMap(TSoftObjectPtr<UWorld> TargetMap);

	/** Cleanly unloads and re-instances the active gameplay sublevel (or restarts level in standalone PIE mode). */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	void RestartCurrentGameplay();

	/** Toggles between InGame and Paused states. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	bool TogglePause();

	/** Explicitly sets pause state and pushes/removes PauseMenu widget. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	bool SetPauseState(bool bPaused);

	/** Enters Results state (Victory / Game Over) and displays ResultsScreen widget. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	void TriggerMatchResults(const FJamMatchResult& Result);

	/** Pushes SettingsScreen onto UI.Layer.Menu from either Main Menu or Pause Menu. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	UCommonActivatableWidget* OpenSettingsScreen();

	UFUNCTION(BlueprintPure, Category = "GameJam|Flow")
	EJamFlowState GetFlowState() const { return CurrentState; }

	UFUNCTION(BlueprintPure, Category = "GameJam|Flow")
	bool IsPersistentShellMode() const { return bIsPersistentShellMode; }

	UFUNCTION(BlueprintPure, Category = "GameJam|Flow")
	ULevelStreamingDynamic* GetActiveStreamedLevel() const { return ActiveStreamedLevel; }

	UPROPERTY(BlueprintAssignable, Category = "GameJam|Flow")
	FOnJamFlowStateChanged OnFlowStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "GameJam|Flow")
	FOnJamMatchResultsTriggered OnMatchResultsTriggered;

private:
	void SetFlowState(EJamFlowState NewState);
	void BeginStreamTransition(const TSoftObjectPtr<UWorld>& TargetMap, EJamFlowState PostLoadState);
	void UnloadActiveStreamedLevel();
	void FinalizeStreamTransition();
	void ApplyMenuCameraFromSublevel(ULevel* LoadedLevel);
	void NotifySublevelActors(ULevel* TargetLevel, bool bActivated);
	UJamRootLayoutWidget* GetPrimaryRootLayout() const;
	APlayerController* GetPrimaryPlayerController() const;

	UFUNCTION()
	void HandleStreamedLevelShown();

	EJamFlowState CurrentState = EJamFlowState::Boot;
	EJamFlowState PendingPostLoadState = EJamFlowState::MainMenu;
	bool bIsPersistentShellMode = true;

	UPROPERTY(Transient)
	TObjectPtr<ULevelStreamingDynamic> ActiveStreamedLevel;

	UPROPERTY(Transient)
	TSoftObjectPtr<UWorld> CurrentGameplayMap;

	UPROPERTY(Transient)
	TObjectPtr<UCommonActivatableWidget> ActivePauseWidget;

	UPROPERTY(Transient)
	TObjectPtr<UCommonActivatableWidget> ActiveLoadingWidget;

	double TransitionStartRealTime = 0.0;
	int32 StreamInstanceSerial = 0;
	FTimerHandle MinimumLoadTimerHandle;
};
