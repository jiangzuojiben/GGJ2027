// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/GameJamProjectSettings.h"
#include "CommonActivatableWidget.h"
#include "UI/JamRootLayoutWidget.h"
#include "UI/JamResultsWidgetBase.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"
#include "Engine/Font.h"
#include "Engine/DataTable.h"
#include "Internationalization/StringTable.h"

UGameJamProjectSettings::UGameJamProjectSettings()
{
	PersistentShellMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Core/Maps/L_Persistent.L_Persistent")));
	MenuBackdropMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Core/Maps/L_MenuBackdrop.L_MenuBackdrop")));
	DefaultGameplayMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Core/Maps/L_Gameplay_Template.L_Gameplay_Template")));
	GameplayMapRegistry.Add(TEXT("Template"), DefaultGameplayMap);

	RootLayoutClass = TSoftClassPtr<UJamRootLayoutWidget>(FSoftClassPath(TEXT("/Game/Core/UI/WBP_RootLayout.WBP_RootLayout_C")));
	MainMenuClass = TSoftClassPtr<UCommonActivatableWidget>(FSoftClassPath(TEXT("/Game/Core/UI/Screens/WBP_MainMenu.WBP_MainMenu_C")));
	GameplayHUDClass = TSoftClassPtr<UCommonActivatableWidget>(FSoftClassPath(TEXT("/Game/Core/UI/Screens/WBP_GameplayHUD.WBP_GameplayHUD_C")));
	PauseMenuClass = TSoftClassPtr<UCommonActivatableWidget>(FSoftClassPath(TEXT("/Game/Core/UI/Screens/WBP_PauseMenu.WBP_PauseMenu_C")));
	ResultsScreenClass = TSoftClassPtr<UJamResultsWidgetBase>(FSoftClassPath(TEXT("/Game/Core/UI/Screens/WBP_ResultsScreen.WBP_ResultsScreen_C")));
	SettingsScreenClass = TSoftClassPtr<UCommonActivatableWidget>(FSoftClassPath(TEXT("/Game/Core/UI/Screens/WBP_SettingsScreen.WBP_SettingsScreen_C")));
	LoadingOverlayClass = TSoftClassPtr<UCommonActivatableWidget>(FSoftClassPath(TEXT("/Game/Core/UI/Screens/WBP_LoadingOverlay.WBP_LoadingOverlay_C")));

	PrimaryUIFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/Core/UI/Fonts/F_SmileySans.F_SmileySans")));
	DefaultLanguageCode = TEXT("zh-Hans");
	SupportedLanguages = {
		{ TEXT("zh-Hans"), FText::FromString(TEXT("简体中文")) },
		{ TEXT("en"),      FText::FromString(TEXT("English")) }
	};
	PrimaryUIStringTable = TSoftObjectPtr<UStringTable>(FSoftObjectPath(TEXT("/Game/Core/Localization/ST_JamUI.ST_JamUI")));
	LocalizationDataTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Core/Localization/DT_JamTranslations.DT_JamTranslations")));

	SystemInputMappingContext = TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Core/Input/IMC_System_Global.IMC_System_Global")));
	PauseInputAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_System_Pause.IA_System_Pause")));

	MasterSoundMix = TSoftObjectPtr<USoundMix>(FSoftObjectPath(TEXT("/Game/Core/Audio/Mix/SM_JamMasterMix.SM_JamMasterMix")));
	MasterSoundClass = TSoftObjectPtr<USoundClass>(FSoftObjectPath(TEXT("/Game/Core/Audio/Mix/SC_Master.SC_Master")));
	MusicSoundClass = TSoftObjectPtr<USoundClass>(FSoftObjectPath(TEXT("/Game/Core/Audio/Mix/SC_Music.SC_Music")));
	SFXSoundClass = TSoftObjectPtr<USoundClass>(FSoftObjectPath(TEXT("/Game/Core/Audio/Mix/SC_SFX.SC_SFX")));
	UISoundClass = TSoftObjectPtr<USoundClass>(FSoftObjectPath(TEXT("/Game/Core/Audio/Mix/SC_UI.SC_UI")));

	MenuMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Core/Audio/Placeholders/SCue_Placeholder_MenuMusic.SCue_Placeholder_MenuMusic")));
	DefaultGameplayMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Core/Audio/Placeholders/SCue_Placeholder_GameMusic.SCue_Placeholder_GameMusic")));

	UISounds.Add(EJamUISoundType::Hover, TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Core/Audio/Placeholders/SCue_UI_Hover.SCue_UI_Hover"))));
	UISounds.Add(EJamUISoundType::Confirm, TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Core/Audio/Placeholders/SCue_UI_Confirm.SCue_UI_Confirm"))));
	UISounds.Add(EJamUISoundType::Back, TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Core/Audio/Placeholders/SCue_UI_Back.SCue_UI_Back"))));
}
