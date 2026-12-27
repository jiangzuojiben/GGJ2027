// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/JamScreenWidgets.h"
#include "Flow/GameJamFlowSubsystem.h"
#include "Settings/GameJamSettingsSubsystem.h"
#include "Localization/GameJamLocalizationSubsystem.h"
#include "CommonButtonBase.h"
#include "Components/NamedSlot.h"
#include "Components/Slider.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/TextBlock.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/GameInstance.h"

//////////////////////////////////////////////////////////////////////////
// UJamMainMenuWidgetBase
//////////////////////////////////////////////////////////////////////////

UJamMainMenuWidgetBase::UJamMainMenuWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputConfig = EJamWidgetInputMode::Menu;
	bSupportsActivationFocus = true;
}

void UJamMainMenuWidgetBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Btn_Start)
	{
		Btn_Start->OnClicked().AddUObject(this, &UJamMainMenuWidgetBase::HandleStartClicked);
	}
	if (Btn_Settings)
	{
		Btn_Settings->OnClicked().AddUObject(this, &UJamMainMenuWidgetBase::HandleSettingsClicked);
	}
	if (Btn_Quit)
	{
		Btn_Quit->OnClicked().AddUObject(this, &UJamMainMenuWidgetBase::HandleQuitClicked);
	}
}

UWidget* UJamMainMenuWidgetBase::NativeGetDesiredFocusTarget() const
{
	if (Btn_Start)
	{
		return Btn_Start;
	}
	return Super::NativeGetDesiredFocusTarget();
}

void UJamMainMenuWidgetBase::HandleStartClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->StartGameplay();
		}
	}
}

void UJamMainMenuWidgetBase::HandleSettingsClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->OpenSettingsScreen();
		}
	}
}

void UJamMainMenuWidgetBase::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

//////////////////////////////////////////////////////////////////////////
// UJamGameplayHUDWidgetBase
//////////////////////////////////////////////////////////////////////////

UJamGameplayHUDWidgetBase::UJamGameplayHUDWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputConfig = EJamWidgetInputMode::Game;
	bSupportsActivationFocus = true;
	bIsBackHandler = false;
}

bool UJamGameplayHUDWidgetBase::SetSlotContentByName(FName SlotName, UWidget* ContentWidget)
{
	UNamedSlot* TargetSlot = nullptr;
	if (SlotName == TEXT("TopLeft") || SlotName == TEXT("Slot_TopLeft"))
	{
		TargetSlot = Slot_TopLeft;
	}
	else if (SlotName == TEXT("TopCenter") || SlotName == TEXT("Slot_TopCenter"))
	{
		TargetSlot = Slot_TopCenter;
	}
	else if (SlotName == TEXT("TopRight") || SlotName == TEXT("Slot_TopRight"))
	{
		TargetSlot = Slot_TopRight;
	}
	else if (SlotName == TEXT("Center") || SlotName == TEXT("Slot_Center"))
	{
		TargetSlot = Slot_Center;
	}
	else if (SlotName == TEXT("Bottom") || SlotName == TEXT("Slot_Bottom"))
	{
		TargetSlot = Slot_Bottom;
	}

	if (TargetSlot)
	{
		TargetSlot->SetContent(ContentWidget);
		return true;
	}
	return false;
}

//////////////////////////////////////////////////////////////////////////
// UJamPauseMenuWidgetBase
//////////////////////////////////////////////////////////////////////////

UJamPauseMenuWidgetBase::UJamPauseMenuWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputConfig = EJamWidgetInputMode::Menu;
	bSupportsActivationFocus = true;
	bIsBackHandler = true;
}

void UJamPauseMenuWidgetBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Btn_Resume)
	{
		Btn_Resume->OnClicked().AddUObject(this, &UJamPauseMenuWidgetBase::HandleResumeClicked);
	}
	if (Btn_Restart)
	{
		Btn_Restart->OnClicked().AddUObject(this, &UJamPauseMenuWidgetBase::HandleRestartClicked);
	}
	if (Btn_Settings)
	{
		Btn_Settings->OnClicked().AddUObject(this, &UJamPauseMenuWidgetBase::HandleSettingsClicked);
	}
	if (Btn_MainMenu)
	{
		Btn_MainMenu->OnClicked().AddUObject(this, &UJamPauseMenuWidgetBase::HandleMainMenuClicked);
	}
}

UWidget* UJamPauseMenuWidgetBase::NativeGetDesiredFocusTarget() const
{
	if (Btn_Resume)
	{
		return Btn_Resume;
	}
	return Super::NativeGetDesiredFocusTarget();
}

bool UJamPauseMenuWidgetBase::NativeOnHandleBackAction()
{
	HandleResumeClicked();
	return true;
}

void UJamPauseMenuWidgetBase::HandleResumeClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->SetPauseState(false);
		}
	}
}

void UJamPauseMenuWidgetBase::HandleRestartClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->RestartCurrentGameplay();
		}
	}
}

void UJamPauseMenuWidgetBase::HandleSettingsClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->OpenSettingsScreen();
		}
	}
}

void UJamPauseMenuWidgetBase::HandleMainMenuClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			Flow->ReturnToMainMenu();
		}
	}
}

//////////////////////////////////////////////////////////////////////////
// UJamSettingsWidgetBase
//////////////////////////////////////////////////////////////////////////

UJamSettingsWidgetBase::UJamSettingsWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputConfig = EJamWidgetInputMode::Menu;
	bSupportsActivationFocus = true;
	bIsBackHandler = true;
}

void UJamSettingsWidgetBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Slider_MasterVolume)
	{
		Slider_MasterVolume->SetMinValue(0.0f);
		Slider_MasterVolume->SetMaxValue(1.0f);
		Slider_MasterVolume->OnValueChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleMasterVolumeChanged);
	}
	if (Slider_MusicVolume)
	{
		Slider_MusicVolume->SetMinValue(0.0f);
		Slider_MusicVolume->SetMaxValue(1.0f);
		Slider_MusicVolume->OnValueChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleMusicVolumeChanged);
	}
	if (Slider_SFXVolume)
	{
		Slider_SFXVolume->SetMinValue(0.0f);
		Slider_SFXVolume->SetMaxValue(1.0f);
		Slider_SFXVolume->OnValueChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleSFXVolumeChanged);
	}
	if (Slider_UIVolume)
	{
		Slider_UIVolume->SetMinValue(0.0f);
		Slider_UIVolume->SetMaxValue(1.0f);
		Slider_UIVolume->OnValueChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleUIVolumeChanged);
	}
	if (Slider_MouseSensitivity)
	{
		Slider_MouseSensitivity->SetMinValue(0.1f);
		Slider_MouseSensitivity->SetMaxValue(3.0f);
		Slider_MouseSensitivity->OnValueChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleSensitivityChanged);
	}
	if (Check_InvertY)
	{
		Check_InvertY->OnCheckStateChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleInvertYChanged);
	}
	if (Check_VSync)
	{
		Check_VSync->OnCheckStateChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleVSyncChanged);
	}
	if (Combo_Language)
	{
		Combo_Language->OnSelectionChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleLanguageChanged);
	}
	if (Combo_WindowMode)
	{
		Combo_WindowMode->OnSelectionChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleWindowModeChanged);
	}
	if (Combo_Quality)
	{
		Combo_Quality->OnSelectionChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleQualityChanged);
	}
	if (Combo_Resolution)
	{
		Combo_Resolution->OnSelectionChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleResolutionChanged);
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamLocalizationSubsystem* LocSub = GI->GetSubsystem<UGameJamLocalizationSubsystem>())
		{
			LocSub->OnLanguageChanged.AddDynamic(this, &UJamSettingsWidgetBase::HandleExternalLanguageUpdated);
		}
	}

	if (Btn_Apply)
	{
		Btn_Apply->OnClicked().AddUObject(this, &UJamSettingsWidgetBase::HandleApplyClicked);
	}
	if (Btn_Reset)
	{
		Btn_Reset->OnClicked().AddUObject(this, &UJamSettingsWidgetBase::HandleResetClicked);
	}
	if (Btn_Back)
	{
		Btn_Back->OnClicked().AddUObject(this, &UJamSettingsWidgetBase::HandleBackClicked);
	}
}

void UJamSettingsWidgetBase::NativeOnActivated()
{
	Super::NativeOnActivated();
	RefreshControlsFromSubsystem();
}

UWidget* UJamSettingsWidgetBase::NativeGetDesiredFocusTarget() const
{
	if (Btn_Back)
	{
		return Btn_Back;
	}
	if (Btn_Apply)
	{
		return Btn_Apply;
	}
	return Super::NativeGetDesiredFocusTarget();
}

bool UJamSettingsWidgetBase::NativeOnHandleBackAction()
{
	HandleBackClicked();
	return true;
}

void UJamSettingsWidgetBase::PopulateLocalizedComboOptions()
{
	if (Combo_WindowMode)
	{
		Combo_WindowMode->ClearOptions();
		Combo_WindowMode->AddOption(UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Window.Fullscreen"), TEXT("Fullscreen")).ToString());
		Combo_WindowMode->AddOption(UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Window.Borderless"), TEXT("Windowed Fullscreen")).ToString());
		Combo_WindowMode->AddOption(UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Window.Windowed"), TEXT("Windowed")).ToString());
	}
	if (Combo_Quality)
	{
		Combo_Quality->ClearOptions();
		Combo_Quality->AddOption(UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Quality.Low"), TEXT("Low")).ToString());
		Combo_Quality->AddOption(UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Quality.Medium"), TEXT("Medium")).ToString());
		Combo_Quality->AddOption(UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Quality.High"), TEXT("High")).ToString());
		Combo_Quality->AddOption(UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Quality.Epic"), TEXT("Epic")).ToString());
		Combo_Quality->AddOption(UGameJamLocalizationSubsystem::GetJamText(TEXT("Settings.Quality.Cinematic"), TEXT("Cinematic")).ToString());
	}
}

void UJamSettingsWidgetBase::RefreshControlsFromSubsystem()
{
	UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr;
	if (!SettingsSub)
	{
		return;
	}

	TGuardValue<bool> UpdateGuard(bUpdatingControls, true);

	PopulateLocalizedComboOptions();

	if (Combo_Language)
	{
		Combo_Language->ClearOptions();
		CachedLanguages.Reset();
		if (UGameJamLocalizationSubsystem* LocSub = GetGameInstance()->GetSubsystem<UGameJamLocalizationSubsystem>())
		{
			CachedLanguages = LocSub->GetSupportedLanguages();
		}
		const FString CurrentLang = SettingsSub->GetLanguageCode();
		int32 ActiveLangIdx = 0;
		for (int32 Idx = 0; Idx < CachedLanguages.Num(); ++Idx)
		{
			Combo_Language->AddOption(CachedLanguages[Idx].DisplayName.ToString());
			if (CurrentLang.StartsWith(CachedLanguages[Idx].CultureCode, ESearchCase::IgnoreCase)
				|| CachedLanguages[Idx].CultureCode.StartsWith(CurrentLang, ESearchCase::IgnoreCase))
			{
				ActiveLangIdx = Idx;
			}
		}
		if (CachedLanguages.Num() > 0)
		{
			Combo_Language->SetSelectedIndex(ActiveLangIdx);
		}
	}

	if (Slider_MasterVolume)
	{
		Slider_MasterVolume->SetValue(SettingsSub->GetBusVolume(EJamAudioBus::Master));
	}
	if (Slider_MusicVolume)
	{
		Slider_MusicVolume->SetValue(SettingsSub->GetBusVolume(EJamAudioBus::Music));
	}
	if (Slider_SFXVolume)
	{
		Slider_SFXVolume->SetValue(SettingsSub->GetBusVolume(EJamAudioBus::SFX));
	}
	if (Slider_UIVolume)
	{
		Slider_UIVolume->SetValue(SettingsSub->GetBusVolume(EJamAudioBus::UI));
	}
	if (Slider_MouseSensitivity)
	{
		Slider_MouseSensitivity->SetValue(SettingsSub->GetMouseSensitivity());
	}
	if (Check_InvertY)
	{
		Check_InvertY->SetIsChecked(SettingsSub->GetInvertYAxis());
	}
	if (Check_VSync)
	{
		Check_VSync->SetIsChecked(SettingsSub->IsVSyncEnabled());
	}
	if (Combo_WindowMode)
	{
		switch (SettingsSub->GetWindowMode())
		{
		case EWindowMode::Fullscreen:
			Combo_WindowMode->SetSelectedIndex(0);
			break;
		case EWindowMode::WindowedFullscreen:
			Combo_WindowMode->SetSelectedIndex(1);
			break;
		case EWindowMode::Windowed:
		default:
			Combo_WindowMode->SetSelectedIndex(2);
			break;
		}
	}
	if (Combo_Quality)
	{
		Combo_Quality->SetSelectedIndex(FMath::Clamp(SettingsSub->GetOverallScalabilityLevel(), 0, 4));
	}
	if (Combo_Resolution)
	{
		Combo_Resolution->ClearOptions();
		CachedResolutions = SettingsSub->GetSupportedResolutions();
		const FIntPoint CurrentRes = SettingsSub->GetScreenResolution();
		int32 MatchingIndex = 0;
		for (int32 Index = 0; Index < CachedResolutions.Num(); ++Index)
		{
			const FIntPoint& Res = CachedResolutions[Index];
			Combo_Resolution->AddOption(FString::Printf(TEXT("%d x %d"), Res.X, Res.Y));
			if (Res == CurrentRes)
			{
				MatchingIndex = Index;
			}
		}
		if (CachedResolutions.Num() > 0)
		{
			Combo_Resolution->SetSelectedIndex(MatchingIndex);
		}
	}

	UpdateValueLabels();
}

void UJamSettingsWidgetBase::UpdateValueLabels()
{
	UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr;
	if (!SettingsSub)
	{
		return;
	}

	if (Text_MasterValue)
	{
		Text_MasterValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(SettingsSub->GetBusVolume(EJamAudioBus::Master) * 100.0f))));
	}
	if (Text_MusicValue)
	{
		Text_MusicValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(SettingsSub->GetBusVolume(EJamAudioBus::Music) * 100.0f))));
	}
	if (Text_SFXValue)
	{
		Text_SFXValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(SettingsSub->GetBusVolume(EJamAudioBus::SFX) * 100.0f))));
	}
	if (Text_UIValue)
	{
		Text_UIValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(SettingsSub->GetBusVolume(EJamAudioBus::UI) * 100.0f))));
	}
	if (Text_SensitivityValue)
	{
		Text_SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("%.2fx"), SettingsSub->GetMouseSensitivity())));
	}
}

void UJamSettingsWidgetBase::HandleMasterVolumeChanged(float Value)
{
	if (bUpdatingControls) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SetBusVolume(EJamAudioBus::Master, Value, true);
		UpdateValueLabels();
	}
}

void UJamSettingsWidgetBase::HandleMusicVolumeChanged(float Value)
{
	if (bUpdatingControls) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SetBusVolume(EJamAudioBus::Music, Value, true);
		UpdateValueLabels();
	}
}

void UJamSettingsWidgetBase::HandleSFXVolumeChanged(float Value)
{
	if (bUpdatingControls) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SetBusVolume(EJamAudioBus::SFX, Value, true);
		UpdateValueLabels();
	}
}

void UJamSettingsWidgetBase::HandleUIVolumeChanged(float Value)
{
	if (bUpdatingControls) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SetBusVolume(EJamAudioBus::UI, Value, true);
		UpdateValueLabels();
	}
}

void UJamSettingsWidgetBase::HandleSensitivityChanged(float Value)
{
	if (bUpdatingControls) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SetMouseSensitivity(Value);
		UpdateValueLabels();
	}
}

void UJamSettingsWidgetBase::HandleInvertYChanged(bool bIsChecked)
{
	if (bUpdatingControls) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SetInvertYAxis(bIsChecked);
	}
}

void UJamSettingsWidgetBase::HandleVSyncChanged(bool bIsChecked)
{
	if (bUpdatingControls) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SetVSyncEnabled(bIsChecked);
	}
}

void UJamSettingsWidgetBase::HandleLanguageChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (bUpdatingControls || !Combo_Language) return;
	const int32 SelectedIdx = Combo_Language->GetSelectedIndex();
	if (CachedLanguages.IsValidIndex(SelectedIdx))
	{
		if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
		{
			SettingsSub->SetLanguageCode(CachedLanguages[SelectedIdx].CultureCode, true);
		}
	}
}

void UJamSettingsWidgetBase::HandleExternalLanguageUpdated(const FString& NewCultureCode)
{
	if (!IsActivated())
	{
		return;
	}
	RefreshControlsFromSubsystem();
}

void UJamSettingsWidgetBase::HandleWindowModeChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (bUpdatingControls || !Combo_WindowMode) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		switch (Combo_WindowMode->GetSelectedIndex())
		{
		case 0:
			SettingsSub->SetWindowMode(EWindowMode::Fullscreen);
			break;
		case 1:
			SettingsSub->SetWindowMode(EWindowMode::WindowedFullscreen);
			break;
		case 2:
		default:
			SettingsSub->SetWindowMode(EWindowMode::Windowed);
			break;
		}
	}
}

void UJamSettingsWidgetBase::HandleResolutionChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (bUpdatingControls || !Combo_Resolution) return;
	const int32 SelectedIdx = Combo_Resolution->GetSelectedIndex();
	if (CachedResolutions.IsValidIndex(SelectedIdx))
	{
		if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
		{
			SettingsSub->SetScreenResolution(CachedResolutions[SelectedIdx]);
		}
	}
}

void UJamSettingsWidgetBase::HandleQualityChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (bUpdatingControls || !Combo_Quality) return;
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SetOverallScalabilityLevel(Combo_Quality->GetSelectedIndex());
	}
}

void UJamSettingsWidgetBase::HandleApplyClicked()
{
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SaveSettings();
		SettingsSub->ApplyVideoSettings();
	}
}

void UJamSettingsWidgetBase::HandleResetClicked()
{
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->ResetToDefaults(true);
		RefreshControlsFromSubsystem();
	}
}

void UJamSettingsWidgetBase::HandleBackClicked()
{
	if (UGameJamSettingsSubsystem* SettingsSub = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGameJamSettingsSubsystem>() : nullptr)
	{
		SettingsSub->SaveSettings();
	}
	DeactivateWidget();
}

//////////////////////////////////////////////////////////////////////////
// UJamLoadingOverlayWidgetBase
//////////////////////////////////////////////////////////////////////////

UJamLoadingOverlayWidgetBase::UJamLoadingOverlayWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputConfig = EJamWidgetInputMode::Menu;
	bSupportsActivationFocus = false;
	bIsBackHandler = false;
}
