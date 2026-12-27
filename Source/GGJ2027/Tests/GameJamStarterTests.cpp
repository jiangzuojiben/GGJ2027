// Copyright Epic Games, Inc. All Rights Reserved.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Core/GameJamTypes.h"
#include "Core/GameJamProjectSettings.h"
#include "Flow/GameJamFlowSubsystem.h"
#include "Settings/GameJamSettingsSubsystem.h"
#include "Settings/JamSettingsSaveGame.h"
#include "Localization/GameJamLocalizationSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameJamSettingsPersistenceTest,
	"GGJ2027.Starter.SettingsPersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGameJamSettingsPersistenceTest::RunTest(const FString& Parameters)
{
	const FString TestSlot = TEXT("JamUserSettings_AutomationTest");
	UGameplayStatics::DeleteGameInSlot(TestSlot, UJamSettingsSaveGame::DefaultUserIndex);

	UGameInstance* TempGI = NewObject<UGameInstance>();
	TempGI->Init();

	UGameJamSettingsSubsystem* SettingsSub = TempGI->GetSubsystem<UGameJamSettingsSubsystem>();
	TestNotNull(TEXT("SettingsSubsystem initialized"), SettingsSub);
	if (!SettingsSub)
	{
		TempGI->Shutdown();
		return false;
	}

	SettingsSub->LoadSettings(TestSlot);
	SettingsSub->SetBusVolume(EJamAudioBus::Master, 0.65f, false);
	SettingsSub->SetBusVolume(EJamAudioBus::Music, 0.42f, false);
	SettingsSub->SetBusVolume(EJamAudioBus::SFX, 0.88f, false);
	SettingsSub->SetBusVolume(EJamAudioBus::UI, 0.55f, false);
	SettingsSub->SetMouseSensitivity(1.75f);
	SettingsSub->SetInvertYAxis(true);

	TestTrue(TEXT("SaveSettings succeeded"), SettingsSub->SaveSettings(TestSlot));

	// Reset in memory without saving, then reload from slot to verify disk persistence
	SettingsSub->SetBusVolume(EJamAudioBus::Master, 0.1f, false);
	SettingsSub->SetMouseSensitivity(0.2f);
	SettingsSub->SetInvertYAxis(false);

	SettingsSub->LoadSettings(TestSlot);
	TestEqual(TEXT("MasterVolume restored"), SettingsSub->GetBusVolume(EJamAudioBus::Master), 0.65f);
	TestEqual(TEXT("MusicVolume restored"), SettingsSub->GetBusVolume(EJamAudioBus::Music), 0.42f);
	TestEqual(TEXT("SFXVolume restored"), SettingsSub->GetBusVolume(EJamAudioBus::SFX), 0.88f);
	TestEqual(TEXT("UIVolume restored"), SettingsSub->GetBusVolume(EJamAudioBus::UI), 0.55f);
	TestEqual(TEXT("MouseSensitivity restored"), SettingsSub->GetMouseSensitivity(), 1.75f);
	TestTrue(TEXT("InvertYAxis restored"), SettingsSub->GetInvertYAxis());

	TempGI->Shutdown();
	UGameplayStatics::DeleteGameInSlot(TestSlot, UJamSettingsSaveGame::DefaultUserIndex);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameJamFlowStateMachineTest,
	"GGJ2027.Starter.FlowStateMachine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGameJamFlowStateMachineTest::RunTest(const FString& Parameters)
{
	// Valid transitions
	TestTrue(TEXT("Boot -> MainMenu allowed"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::Boot, EJamFlowState::MainMenu));
	TestTrue(TEXT("Boot -> InGame standalone bootstrap allowed"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::Boot, EJamFlowState::InGame));
	TestTrue(TEXT("MainMenu -> Loading allowed"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::MainMenu, EJamFlowState::Loading));
	TestTrue(TEXT("Loading -> InGame allowed"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::Loading, EJamFlowState::InGame));
	TestTrue(TEXT("InGame -> Paused allowed"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::InGame, EJamFlowState::Paused));
	TestTrue(TEXT("Paused -> InGame allowed"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::Paused, EJamFlowState::InGame));
	TestTrue(TEXT("InGame -> Results allowed"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::InGame, EJamFlowState::Results));
	TestTrue(TEXT("Results -> Loading allowed"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::Results, EJamFlowState::Loading));

	// Invalid transitions guarded
	TestFalse(TEXT("MainMenu -> Paused rejected"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::MainMenu, EJamFlowState::Paused));
	TestFalse(TEXT("MainMenu -> Results rejected"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::MainMenu, EJamFlowState::Results));
	TestFalse(TEXT("Loading -> Paused rejected"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::Loading, EJamFlowState::Paused));
	TestFalse(TEXT("Results -> Paused rejected"), UGameJamFlowSubsystem::CanTransitionState(EJamFlowState::Results, EJamFlowState::Paused));

	// Verify DeveloperSettings default paths are configured
	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	TestNotNull(TEXT("GameJamProjectSettings CDO exists"), Settings);
	if (Settings)
	{
		TestEqual(TEXT("PersistentShellMap path"), Settings->PersistentShellMap.GetLongPackageName(), FString(TEXT("/Game/Core/Maps/L_Persistent")));
		TestEqual(TEXT("MenuBackdropMap path"), Settings->MenuBackdropMap.GetLongPackageName(), FString(TEXT("/Game/Core/Maps/L_MenuBackdrop")));
		TestEqual(TEXT("DefaultGameplayMap path"), Settings->DefaultGameplayMap.GetLongPackageName(), FString(TEXT("/Game/Core/Maps/L_Gameplay_Template")));
	}

	// Verify Native GameplayTags registered
	TestTrue(TEXT("UI.Layer.Game registered"), FGameplayTag(GameJamTags::TAG_UI_Layer_Game).IsValid());
	TestTrue(TEXT("UI.Layer.GameMenu registered"), FGameplayTag(GameJamTags::TAG_UI_Layer_GameMenu).IsValid());
	TestTrue(TEXT("UI.Layer.Menu registered"), FGameplayTag(GameJamTags::TAG_UI_Layer_Menu).IsValid());
	TestTrue(TEXT("UI.Layer.Modal registered"), FGameplayTag(GameJamTags::TAG_UI_Layer_Modal).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameJamLocalizationSwitchTest,
	"GGJ2027.Starter.LocalizationSwitch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGameJamLocalizationSwitchTest::RunTest(const FString& Parameters)
{
	const FString TestSlot = TEXT("JamLocalization_AutomationTest");
	UGameplayStatics::DeleteGameInSlot(TestSlot, UJamSettingsSaveGame::DefaultUserIndex);

	UGameInstance* TempGI = NewObject<UGameInstance>();
	TempGI->Init();

	UGameJamLocalizationSubsystem* LocSub = TempGI->GetSubsystem<UGameJamLocalizationSubsystem>();
	UGameJamSettingsSubsystem* SettingsSub = TempGI->GetSubsystem<UGameJamSettingsSubsystem>();
	TestNotNull(TEXT("LocalizationSubsystem initialized"), LocSub);
	TestNotNull(TEXT("SettingsSubsystem initialized"), SettingsSub);
	if (!LocSub || !SettingsSub)
	{
		TempGI->Shutdown();
		return false;
	}

	// Switch to English and verify FText resolves English string
	LocSub->SetLanguage(TEXT("en"));
	TestEqual(TEXT("English Menu.Start"), UGameJamLocalizationSubsystem::GetJamText(TEXT("Menu.Start")).ToString(), FString(TEXT("START GAME")));
	TestEqual(TEXT("English Settings.Title"), UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Title")).ToString(), FString(TEXT("SETTINGS")));

	// Switch to Simplified Chinese and verify FText resolves Chinese string dynamically
	SettingsSub->SetLanguageCode(TEXT("zh-Hans"), true);
	SettingsSub->SaveSettings(TestSlot);
	TestEqual(TEXT("Chinese Menu.Start"), UGameJamLocalizationSubsystem::GetJamText(TEXT("Menu.Start")).ToString(), FString(TEXT("开始游戏")));
	TestEqual(TEXT("Chinese Settings.Title"), UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Title")).ToString(), FString(TEXT("游戏设置")));

	// Verify SaveGame language persistence round-trip
	SettingsSub->SetLanguageCode(TEXT("en"), true);
	TestEqual(TEXT("Switched back to en"), UGameJamLocalizationSubsystem::GetJamText(TEXT("Menu.Start")).ToString(), FString(TEXT("START GAME")));
	SettingsSub->LoadSettings(TestSlot);
	TestEqual(TEXT("Reloaded zh-Hans from SaveGame"), SettingsSub->GetLanguageCode(), FString(TEXT("zh-Hans")));
	TestEqual(TEXT("Reloaded Chinese text active"), UGameJamLocalizationSubsystem::GetJamText(TEXT("Menu.Start")).ToString(), FString(TEXT("开始游戏")));

	TempGI->Shutdown();
	UGameplayStatics::DeleteGameInSlot(TestSlot, UJamSettingsSaveGame::DefaultUserIndex);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
