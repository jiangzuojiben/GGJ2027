// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flow/GameJamFlowSubsystem.h"
#include "Flow/GameJamGameMode.h"
#include "Flow/GameJamPlayerController.h"
#include "Core/GameJamProjectSettings.h"
#include "Core/JamSublevelInterface.h"
#include "Audio/GameJamAudioSubsystem.h"
#include "Settings/GameJamSettingsSubsystem.h"
#include "Localization/GameJamLocalizationSubsystem.h"
#include "UI/JamRootLayoutWidget.h"
#include "UI/JamResultsWidgetBase.h"
#include "CommonActivatableWidget.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Camera/CameraActor.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

namespace GameJamConsoleCommands
{
	static UGameJamFlowSubsystem* GetFlowFromWorld(UWorld* World)
	{
		if (!World || !World->GetGameInstance())
		{
			return nullptr;
		}
		return World->GetGameInstance()->GetSubsystem<UGameJamFlowSubsystem>();
	}

	static FAutoConsoleCommandWithWorldAndArgs CmdJamMenu(
		TEXT("Jam.Menu"),
		TEXT("Return to the Game Jam Main Menu."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UGameJamFlowSubsystem* Flow = GetFlowFromWorld(World))
			{
				Flow->ReturnToMainMenu();
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdJamStart(
		TEXT("Jam.Start"),
		TEXT("Start gameplay sublevel. Optional arg: MapKey from GameJamProjectSettings."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UGameJamFlowSubsystem* Flow = GetFlowFromWorld(World))
			{
				const FName MapKey = Args.Num() > 0 ? FName(*Args[0]) : NAME_None;
				Flow->StartGameplay(MapKey);
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdJamRestart(
		TEXT("Jam.Restart"),
		TEXT("Restart the active gameplay sublevel."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UGameJamFlowSubsystem* Flow = GetFlowFromWorld(World))
			{
				Flow->RestartCurrentGameplay();
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdJamPause(
		TEXT("Jam.Pause"),
		TEXT("Toggle Game Jam Pause state."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UGameJamFlowSubsystem* Flow = GetFlowFromWorld(World))
			{
				Flow->TogglePause();
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdJamWin(
		TEXT("Jam.Win"),
		TEXT("Trigger sample Victory results screen."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UGameJamFlowSubsystem* Flow = GetFlowFromWorld(World))
			{
				FJamMatchResult Result;
				Result.bIsVictory = true;
				Result.TitleText = UGameJamLocalizationSubsystem::GetJamText(TEXT("Results.Victory"), TEXT("STAGE CLEAR"));
				Result.SubtitleText = UGameJamLocalizationSubsystem::GetJamText(TEXT("Results.DebugWinSub"), TEXT("Starter Flow Verification"));
				Result.SummaryStats.Add(
					UGameJamLocalizationSubsystem::GetJamText(TEXT("Results.StatOutcome"), TEXT("Outcome")).ToString(),
					UGameJamLocalizationSubsystem::GetJamText(TEXT("Results.OutcomeVictory"), TEXT("Victory")).ToString());
				Flow->TriggerMatchResults(Result);
			}
		}));

	static FAutoConsoleCommandWithWorldAndArgs CmdJamLose(
		TEXT("Jam.Lose"),
		TEXT("Trigger sample Game Over results screen."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UGameJamFlowSubsystem* Flow = GetFlowFromWorld(World))
			{
				FJamMatchResult Result;
				Result.bIsVictory = false;
				Result.TitleText = UGameJamLocalizationSubsystem::GetJamText(TEXT("Results.Defeat"), TEXT("GAME OVER"));
				Result.SubtitleText = UGameJamLocalizationSubsystem::GetJamText(TEXT("Results.DebugLoseSub"), TEXT("Try Again"));
				Result.SummaryStats.Add(
					UGameJamLocalizationSubsystem::GetJamText(TEXT("Results.StatOutcome"), TEXT("Outcome")).ToString(),
					UGameJamLocalizationSubsystem::GetJamText(TEXT("Results.OutcomeDefeat"), TEXT("Defeat")).ToString());
				Flow->TriggerMatchResults(Result);
			}
		}));
}

void UGameJamFlowSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UGameJamLocalizationSubsystem>();
	Collection.InitializeDependency<UGameJamAudioSubsystem>();
	Collection.InitializeDependency<UGameJamSettingsSubsystem>();
	CurrentState = EJamFlowState::Boot;
}

void UGameJamFlowSubsystem::Deinitialize()
{
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		World->GetTimerManager().ClearTimer(MinimumLoadTimerHandle);
	}
	ActiveStreamedLevel = nullptr;
	ActivePauseWidget = nullptr;
	ActiveLoadingWidget = nullptr;
	Super::Deinitialize();
}

bool UGameJamFlowSubsystem::CanTransitionState(EJamFlowState FromState, EJamFlowState ToState)
{
	if (FromState == ToState)
	{
		return false;
	}

	switch (FromState)
	{
	case EJamFlowState::Boot:
		return ToState == EJamFlowState::MainMenu
			|| ToState == EJamFlowState::Loading
			|| ToState == EJamFlowState::InGame;
	case EJamFlowState::MainMenu:
		return ToState == EJamFlowState::Loading
			|| ToState == EJamFlowState::InGame;
	case EJamFlowState::Loading:
		return ToState == EJamFlowState::MainMenu
			|| ToState == EJamFlowState::InGame;
	case EJamFlowState::InGame:
		return ToState == EJamFlowState::Paused
			|| ToState == EJamFlowState::Results
			|| ToState == EJamFlowState::Loading;
	case EJamFlowState::Paused:
		return ToState == EJamFlowState::InGame
			|| ToState == EJamFlowState::Results
			|| ToState == EJamFlowState::Loading;
	case EJamFlowState::Results:
		return ToState == EJamFlowState::Loading
			|| ToState == EJamFlowState::MainMenu
			|| ToState == EJamFlowState::InGame;
	default:
		return false;
	}
}

void UGameJamFlowSubsystem::SetFlowState(EJamFlowState NewState)
{
	if (CurrentState == NewState)
	{
		return;
	}

	const EJamFlowState OldState = CurrentState;
	CurrentState = NewState;
	OnFlowStateChanged.Broadcast(OldState, NewState);
}

APlayerController* UGameJamFlowSubsystem::GetPrimaryPlayerController() const
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	return World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
}

UJamRootLayoutWidget* UGameJamFlowSubsystem::GetPrimaryRootLayout() const
{
	if (AGameJamPlayerController* JamPC = Cast<AGameJamPlayerController>(GetPrimaryPlayerController()))
	{
		return JamPC->EnsureRootLayout();
	}
	return nullptr;
}

void UGameJamFlowSubsystem::BootFlow(APlayerController* PrimaryPC)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (UGameJamAudioSubsystem* AudioSub = GetGameInstance()->GetSubsystem<UGameJamAudioSubsystem>())
	{
		AudioSub->InitializeForWorld(World);
	}
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>())
	{
		SettingsSub->ApplyAudioSettingsToWorld();
	}

	if (AGameJamPlayerController* JamPC = Cast<AGameJamPlayerController>(PrimaryPC))
	{
		JamPC->EnsureRootLayout();
	}

	const FString CurrentMapPackage = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	const FString PersistentPackage = Settings ? Settings->PersistentShellMap.GetLongPackageName() : TEXT("/Game/Core/Maps/L_Persistent");

	bIsPersistentShellMode = CurrentMapPackage.Equals(PersistentPackage, ESearchCase::IgnoreCase);
	CurrentState = EJamFlowState::Boot;

	if (bIsPersistentShellMode)
	{
		ReturnToMainMenu();
	}
	else
	{
		// Standalone sublevel PIE bootstrap: jump directly into InGame for rapid map iteration
		const FString CleanAssetName = FPackageName::GetShortName(CurrentMapPackage);
		CurrentGameplayMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(FString::Printf(TEXT("%s.%s"), *CurrentMapPackage, *CleanAssetName)));

		if (UJamRootLayoutWidget* RootLayout = GetPrimaryRootLayout())
		{
			RootLayout->ClearAllLayersExceptModal();
			if (Settings)
			{
				if (TSubclassOf<UCommonActivatableWidget> HUDClass = Settings->GameplayHUDClass.LoadSynchronous())
				{
					RootLayout->PushWidgetToLayer(GameJamTags::TAG_UI_Layer_Game, HUDClass);
				}
			}
		}

		if (Settings)
		{
			if (UGameJamAudioSubsystem* AudioSub = GetGameInstance()->GetSubsystem<UGameJamAudioSubsystem>())
			{
				AudioSub->PlayMusic(Settings->DefaultGameplayMusic.LoadSynchronous());
			}
		}

		NotifySublevelActors(World->PersistentLevel, true);
		SetFlowState(EJamFlowState::InGame);
	}
}

void UGameJamFlowSubsystem::ReturnToMainMenu()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!World || !Settings)
	{
		return;
	}

	UGameplayStatics::SetGamePaused(World, false);
	ActivePauseWidget = nullptr;

	if (!bIsPersistentShellMode && !Settings->PersistentShellMap.IsNull())
	{
		// If returning to main menu from a standalone sublevel PIE session, open PersistentShellMap
		const FName PersistentName(*Settings->PersistentShellMap.GetLongPackageName());
		UGameplayStatics::OpenLevel(World, PersistentName);
		return;
	}

	BeginStreamTransition(Settings->MenuBackdropMap, EJamFlowState::MainMenu);
}

void UGameJamFlowSubsystem::StartGameplay(FName MapKey)
{
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!Settings)
	{
		return;
	}

	TSoftObjectPtr<UWorld> TargetMap = Settings->DefaultGameplayMap;
	if (!MapKey.IsNone())
	{
		if (const TSoftObjectPtr<UWorld>* Found = Settings->GameplayMapRegistry.Find(MapKey))
		{
			TargetMap = *Found;
		}
	}

	StartGameplayByMap(TargetMap);
}

void UGameJamFlowSubsystem::StartGameplayByMap(TSoftObjectPtr<UWorld> TargetMap)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World || TargetMap.IsNull())
	{
		return;
	}

	CurrentGameplayMap = TargetMap;
	UGameplayStatics::SetGamePaused(World, false);
	ActivePauseWidget = nullptr;

	if (!bIsPersistentShellMode)
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(World, TargetMap);
		return;
	}

	BeginStreamTransition(TargetMap, EJamFlowState::InGame);
}

void UGameJamFlowSubsystem::RestartCurrentGameplay()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!World)
	{
		return;
	}

	UGameplayStatics::SetGamePaused(World, false);
	ActivePauseWidget = nullptr;

	if (!bIsPersistentShellMode)
	{
		const FString CleanPackageName = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
		UGameplayStatics::OpenLevel(World, FName(*CleanPackageName));
		return;
	}

	const TSoftObjectPtr<UWorld> MapToLoad = !CurrentGameplayMap.IsNull()
		? CurrentGameplayMap
		: (Settings ? Settings->DefaultGameplayMap : TSoftObjectPtr<UWorld>());

	StartGameplayByMap(MapToLoad);
}

bool UGameJamFlowSubsystem::TogglePause()
{
	if (CurrentState == EJamFlowState::InGame)
	{
		return SetPauseState(true);
	}
	if (CurrentState == EJamFlowState::Paused)
	{
		return SetPauseState(false);
	}
	return false;
}

bool UGameJamFlowSubsystem::SetPauseState(bool bPaused)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!World || !Settings)
	{
		return false;
	}

	if (bPaused)
	{
		if (!CanTransitionState(CurrentState, EJamFlowState::Paused))
		{
			return false;
		}

		UGameplayStatics::SetGamePaused(World, true);
		if (UJamRootLayoutWidget* RootLayout = GetPrimaryRootLayout())
		{
			if (TSubclassOf<UCommonActivatableWidget> PauseClass = Settings->PauseMenuClass.LoadSynchronous())
			{
				ActivePauseWidget = RootLayout->PushWidgetToLayer(GameJamTags::TAG_UI_Layer_GameMenu, PauseClass);
			}
		}
		SetFlowState(EJamFlowState::Paused);
		return true;
	}
	else
	{
		if (!CanTransitionState(CurrentState, EJamFlowState::InGame))
		{
			return false;
		}

		UGameplayStatics::SetGamePaused(World, false);
		if (UJamRootLayoutWidget* RootLayout = GetPrimaryRootLayout())
		{
			if (IsValid(ActivePauseWidget))
			{
				RootLayout->RemoveWidgetFromLayer(GameJamTags::TAG_UI_Layer_GameMenu, ActivePauseWidget);
			}
			else
			{
				RootLayout->ClearLayer(GameJamTags::TAG_UI_Layer_GameMenu);
			}
		}
		ActivePauseWidget = nullptr;
		SetFlowState(EJamFlowState::InGame);
		return true;
	}
}

void UGameJamFlowSubsystem::TriggerMatchResults(const FJamMatchResult& Result)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!World || !Settings)
	{
		return;
	}

	if (!CanTransitionState(CurrentState, EJamFlowState::Results))
	{
		return;
	}

	ActivePauseWidget = nullptr;
	UGameplayStatics::SetGamePaused(World, true);

	if (UJamRootLayoutWidget* RootLayout = GetPrimaryRootLayout())
	{
		RootLayout->ClearLayer(GameJamTags::TAG_UI_Layer_GameMenu);
		if (TSubclassOf<UJamResultsWidgetBase> ResultsClass = Settings->ResultsScreenClass.LoadSynchronous())
		{
			RootLayout->PushWidgetToLayerTyped<UJamResultsWidgetBase>(
				GameJamTags::TAG_UI_Layer_GameMenu,
				ResultsClass,
				[&Result](UJamResultsWidgetBase& WidgetInstance)
				{
					WidgetInstance.SetMatchResult(Result);
				});
		}
	}

	SetFlowState(EJamFlowState::Results);
	OnMatchResultsTriggered.Broadcast(Result);
}

UCommonActivatableWidget* UGameJamFlowSubsystem::OpenSettingsScreen()
{
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	UJamRootLayoutWidget* RootLayout = GetPrimaryRootLayout();
	if (!Settings || !RootLayout)
	{
		return nullptr;
	}

	if (TSubclassOf<UCommonActivatableWidget> SettingsClass = Settings->SettingsScreenClass.LoadSynchronous())
	{
		return RootLayout->PushWidgetToLayer(GameJamTags::TAG_UI_Layer_Menu, SettingsClass);
	}
	return nullptr;
}

void UGameJamFlowSubsystem::BeginStreamTransition(const TSoftObjectPtr<UWorld>& TargetMap, EJamFlowState PostLoadState)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!World || !Settings)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(MinimumLoadTimerHandle);
	PendingPostLoadState = PostLoadState;
	TransitionStartRealTime = FPlatformTime::Seconds();

	if (UJamRootLayoutWidget* RootLayout = GetPrimaryRootLayout())
	{
		if (!IsValid(ActiveLoadingWidget))
		{
			if (TSubclassOf<UCommonActivatableWidget> LoadingClass = Settings->LoadingOverlayClass.LoadSynchronous())
			{
				ActiveLoadingWidget = RootLayout->PushWidgetToLayer(GameJamTags::TAG_UI_Layer_Modal, LoadingClass);
			}
		}
	}

	SetFlowState(EJamFlowState::Loading);
	UnloadActiveStreamedLevel();

	if (TargetMap.IsNull() || !FPackageName::DoesPackageExist(TargetMap.GetLongPackageName()))
	{
		FinalizeStreamTransition();
		return;
	}

	++StreamInstanceSerial;
	const FString UniqueOverrideName = FString::Printf(TEXT("JamStreamSublevel_%d"), StreamInstanceSerial);
	bool bLoadSuccess = false;
	ActiveStreamedLevel = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(
		World,
		TargetMap,
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		bLoadSuccess,
		UniqueOverrideName);

	if (!bLoadSuccess || !ActiveStreamedLevel)
	{
		ActiveStreamedLevel = nullptr;
		FinalizeStreamTransition();
		return;
	}

	if (ActiveStreamedLevel->IsLevelVisible())
	{
		HandleStreamedLevelShown();
	}
	else
	{
		ActiveStreamedLevel->OnLevelShown.AddDynamic(this, &UGameJamFlowSubsystem::HandleStreamedLevelShown);
	}
}

void UGameJamFlowSubsystem::UnloadActiveStreamedLevel()
{
	if (!IsValid(ActiveStreamedLevel))
	{
		ActiveStreamedLevel = nullptr;
		return;
	}

	ActiveStreamedLevel->OnLevelShown.RemoveAll(this);
	if (ULevel* LoadedLevel = ActiveStreamedLevel->GetLoadedLevel())
	{
		NotifySublevelActors(LoadedLevel, false);
	}
	ActiveStreamedLevel->SetIsRequestingUnloadAndRemoval(true);
	ActiveStreamedLevel = nullptr;
}

void UGameJamFlowSubsystem::HandleStreamedLevelShown()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!World)
	{
		return;
	}

	const double MinDuration = Settings ? static_cast<double>(Settings->MinimumLoadingOverlayDuration) : 0.0;
	const double Elapsed = FPlatformTime::Seconds() - TransitionStartRealTime;
	const double Remaining = MinDuration - Elapsed;

	if (Remaining > 0.02)
	{
		World->GetTimerManager().SetTimer(
			MinimumLoadTimerHandle,
			this,
			&UGameJamFlowSubsystem::FinalizeStreamTransition,
			static_cast<float>(Remaining),
			false);
	}
	else
	{
		FinalizeStreamTransition();
	}
}

void UGameJamFlowSubsystem::FinalizeStreamTransition()
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	if (!World || !Settings)
	{
		return;
	}

	ULevel* LoadedLevel = IsValid(ActiveStreamedLevel) ? ActiveStreamedLevel->GetLoadedLevel() : nullptr;
	UJamRootLayoutWidget* RootLayout = GetPrimaryRootLayout();

	if (RootLayout)
	{
		RootLayout->ClearAllLayersExceptModal();
	}

	if (PendingPostLoadState == EJamFlowState::MainMenu)
	{
		ApplyMenuCameraFromSublevel(LoadedLevel);
		if (RootLayout)
		{
			if (TSubclassOf<UCommonActivatableWidget> MenuClass = Settings->MainMenuClass.LoadSynchronous())
			{
				RootLayout->PushWidgetToLayer(GameJamTags::TAG_UI_Layer_Menu, MenuClass);
			}
		}
		if (UGameJamAudioSubsystem* AudioSub = GetGameInstance()->GetSubsystem<UGameJamAudioSubsystem>())
		{
			AudioSub->PlayMusic(Settings->MenuMusic.LoadSynchronous());
		}
		SetFlowState(EJamFlowState::MainMenu);
	}
	else
	{
		if (AGameJamGameMode* JamGM = Cast<AGameJamGameMode>(World->GetAuthGameMode()))
		{
			JamGM->PlacePlayerInSublevel(GetPrimaryPlayerController(), LoadedLevel);
		}
		if (LoadedLevel)
		{
			NotifySublevelActors(LoadedLevel, true);
		}
		if (RootLayout)
		{
			if (TSubclassOf<UCommonActivatableWidget> HUDClass = Settings->GameplayHUDClass.LoadSynchronous())
			{
				RootLayout->PushWidgetToLayer(GameJamTags::TAG_UI_Layer_Game, HUDClass);
			}
		}
		if (UGameJamAudioSubsystem* AudioSub = GetGameInstance()->GetSubsystem<UGameJamAudioSubsystem>())
		{
			AudioSub->PlayMusic(Settings->DefaultGameplayMusic.LoadSynchronous());
		}
		SetFlowState(EJamFlowState::InGame);
	}

	if (RootLayout)
	{
		RootLayout->ClearLayer(GameJamTags::TAG_UI_Layer_Modal);
	}
	ActiveLoadingWidget = nullptr;
}

void UGameJamFlowSubsystem::ApplyMenuCameraFromSublevel(ULevel* LoadedLevel)
{
	APlayerController* PC = GetPrimaryPlayerController();
	if (!PC)
	{
		return;
	}

	ACameraActor* ChosenCamera = nullptr;
	if (LoadedLevel)
	{
		for (AActor* Actor : LoadedLevel->Actors)
		{
			if (ACameraActor* Cam = Cast<ACameraActor>(Actor))
			{
				if (!ChosenCamera || Cam->ActorHasTag(TEXT("MenuCamera")))
				{
					ChosenCamera = Cam;
					if (Cam->ActorHasTag(TEXT("MenuCamera")))
					{
						break;
					}
				}
			}
		}
	}

	if (ChosenCamera)
	{
		PC->SetViewTarget(ChosenCamera);
	}
	else if (APawn* ExistingPawn = PC->GetPawn())
	{
		PC->SetViewTarget(ExistingPawn);
	}
}

void UGameJamFlowSubsystem::NotifySublevelActors(ULevel* TargetLevel, bool bActivated)
{
	if (!TargetLevel)
	{
		return;
	}

	for (AActor* Actor : TargetLevel->Actors)
	{
		if (IsValid(Actor) && Actor->GetClass()->ImplementsInterface(UJamSublevelLifecycleInterface::StaticClass()))
		{
			if (bActivated)
			{
				IJamSublevelLifecycleInterface::Execute_OnJamSublevelActivated(Actor);
			}
			else
			{
				IJamSublevelLifecycleInterface::Execute_OnJamSublevelDeactivating(Actor);
			}
		}
	}
}
