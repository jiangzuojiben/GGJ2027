// Copyright Epic Games, Inc. All Rights Reserved.

#include "Localization/GameJamLocalizationSubsystem.h"
#include "Core/GameJamProjectSettings.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableCore.h"
#include "Internationalization/StringTableRegistry.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/ComboBoxString.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"

namespace GameJamLocalizationConsole
{
	static FAutoConsoleCommandWithWorldAndArgs CmdJamLang(
		TEXT("Jam.Lang"),
		TEXT("Switch Game Jam active language immediately. Usage: Jam.Lang zh-Hans | Jam.Lang en"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 1 || !World || !World->GetGameInstance())
			{
				return;
			}
			if (UGameJamLocalizationSubsystem* LocSub = World->GetGameInstance()->GetSubsystem<UGameJamLocalizationSubsystem>())
			{
				LocSub->SetLanguage(Args[0]);
			}
		}));
}

const TMap<FName, FJamLocalizationRow>& UGameJamLocalizationSubsystem::GetBuiltInStarterRows()
{
	static TMap<FName, FJamLocalizationRow> Rows;
	if (Rows.Num() == 0)
	{
		auto AddRow = [](const TCHAR* Key, const TCHAR* EnText, const TCHAR* ZhHansText)
		{
			FJamLocalizationRow Row;
			Row.Namespace = DefaultNamespace;
			Row.En = EnText;
			Row.ZhHans = ZhHansText;
			Rows.Add(FName(Key), MoveTemp(Row));
		};

		// Main Menu
		AddRow(TEXT("Menu.Title"),       TEXT("GGJ 2027"),          TEXT("GGJ 2027"));
		AddRow(TEXT("Menu.Subtitle"),    TEXT("GAME JAM STARTER"),  TEXT("通用 GAME JAM 启动模板"));
		AddRow(TEXT("Menu.Start"),       TEXT("START GAME"),        TEXT("开始游戏"));
		AddRow(TEXT("Menu.Settings"),    TEXT("SETTINGS"),          TEXT("游戏设置"));
		AddRow(TEXT("Menu.Quit"),        TEXT("QUIT GAME"),         TEXT("退出游戏"));

		// Gameplay HUD
		AddRow(TEXT("HUD.PauseHint"),    TEXT("[ESC] Pause"),       TEXT("[ESC] 暂停"));

		// Pause Menu
		AddRow(TEXT("Pause.Title"),      TEXT("PAUSED"),            TEXT("游戏暂停"));
		AddRow(TEXT("Pause.Resume"),     TEXT("RESUME"),            TEXT("继续游戏"));
		AddRow(TEXT("Pause.Restart"),    TEXT("RESTART LEVEL"),     TEXT("重新开始"));
		AddRow(TEXT("Pause.Settings"),   TEXT("SETTINGS"),          TEXT("游戏设置"));
		AddRow(TEXT("Pause.MainMenu"),   TEXT("MAIN MENU"),         TEXT("返回主菜单"));

		// Results Screen
		AddRow(TEXT("Results.Victory"),          TEXT("STAGE CLEAR"),               TEXT("顺利通关"));
		AddRow(TEXT("Results.Defeat"),           TEXT("GAME OVER"),                 TEXT("挑战失败"));
		AddRow(TEXT("Results.DebugWinSub"),      TEXT("Starter Flow Verification"), TEXT("通用流程验收通过"));
		AddRow(TEXT("Results.DebugLoseSub"),     TEXT("Try Again"),                 TEXT("再接再厉"));
		AddRow(TEXT("Results.StatOutcome"),      TEXT("Outcome"),                   TEXT("本局结果"));
		AddRow(TEXT("Results.OutcomeVictory"),   TEXT("Victory"),                   TEXT("胜利"));
		AddRow(TEXT("Results.OutcomeDefeat"),    TEXT("Defeat"),                    TEXT("失败"));
		AddRow(TEXT("Results.PlayAgain"),        TEXT("PLAY AGAIN"),                TEXT("再来一局"));
		AddRow(TEXT("Results.MainMenu"),         TEXT("MAIN MENU"),                 TEXT("返回主菜单"));

		// Settings Screen
		AddRow(TEXT("Settings.Title"),              TEXT("SETTINGS"),            TEXT("游戏设置"));
		AddRow(TEXT("Settings.Language"),           TEXT("Language"),            TEXT("语言 / Language"));
		AddRow(TEXT("Settings.MasterVolume"),       TEXT("Master Volume"),       TEXT("主音量"));
		AddRow(TEXT("Settings.MusicVolume"),        TEXT("Music Volume"),        TEXT("音乐音量"));
		AddRow(TEXT("Settings.SFXVolume"),          TEXT("SFX Volume"),          TEXT("音效音量"));
		AddRow(TEXT("Settings.UIVolume"),           TEXT("UI Volume"),           TEXT("界面音量"));
		AddRow(TEXT("Settings.MouseSensitivity"),   TEXT("Mouse Sensitivity"),   TEXT("鼠标灵敏度"));
		AddRow(TEXT("Settings.InvertY"),            TEXT("Invert Y-Axis"),       TEXT("反转 Y 轴"));
		AddRow(TEXT("Settings.WindowMode"),         TEXT("Window Mode"),         TEXT("窗口模式"));
		AddRow(TEXT("Settings.Resolution"),         TEXT("Resolution"),          TEXT("屏幕分辨率"));
		AddRow(TEXT("Settings.Quality"),            TEXT("Graphics Preset"),     TEXT("画质预设"));
		AddRow(TEXT("Settings.VSync"),              TEXT("VSync"),               TEXT("垂直同步"));
		AddRow(TEXT("Settings.Apply"),              TEXT("APPLY"),               TEXT("应用设置"));
		AddRow(TEXT("Settings.Reset"),              TEXT("RESET"),               TEXT("恢复默认"));
		AddRow(TEXT("Settings.Back"),               TEXT("BACK"),                TEXT("返回"));

		// Settings Combo Options
		AddRow(TEXT("Settings.Window.Fullscreen"),  TEXT("Fullscreen"),          TEXT("全屏"));
		AddRow(TEXT("Settings.Window.Borderless"),  TEXT("Windowed Fullscreen"), TEXT("无边框全屏"));
		AddRow(TEXT("Settings.Window.Windowed"),    TEXT("Windowed"),            TEXT("窗口化"));
		AddRow(TEXT("Settings.Quality.Low"),        TEXT("Low"),                 TEXT("低"));
		AddRow(TEXT("Settings.Quality.Medium"),     TEXT("Medium"),              TEXT("中"));
		AddRow(TEXT("Settings.Quality.High"),       TEXT("High"),                TEXT("高"));
		AddRow(TEXT("Settings.Quality.Epic"),       TEXT("Epic"),                TEXT("史诗"));
		AddRow(TEXT("Settings.Quality.Cinematic"),  TEXT("Cinematic"),           TEXT("影视级"));

		// Loading Overlay
		AddRow(TEXT("Loading.Status"),              TEXT("LOADING..."),          TEXT("加载中..."));
	}
	return Rows;
}

void UGameJamLocalizationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	RefreshPolyglotRegistrations();

	const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get();
	const FString InitialLang = (Settings && !Settings->DefaultLanguageCode.IsEmpty())
		? Settings->DefaultLanguageCode
		: TEXT("zh-Hans");
	ActiveCultureCode = InitialLang;
}

void UGameJamLocalizationSubsystem::Deinitialize()
{
#if WITH_EDITOR
	// Ensure exiting PIE never leaves the Editor locked in non-native localization preview mode
	FTextLocalizationManager::Get().DisableGameLocalizationPreview();
#endif
	Super::Deinitialize();
}

void UGameJamLocalizationSubsystem::RefreshPolyglotRegistrations()
{
	TMap<FName, FJamLocalizationRow> MergedRows = GetBuiltInStarterRows();

	if (const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get())
	{
		// Preload StringTable asset so FStringTableRegistry resolves ST_JamUI entries immediately
		if (!Settings->PrimaryUIStringTable.IsNull())
		{
			Settings->PrimaryUIStringTable.LoadSynchronous();
		}

		if (UDataTable* LocTable = Settings->LocalizationDataTable.LoadSynchronous())
		{
			for (const TPair<FName, uint8*>& RowPair : LocTable->GetRowMap())
			{
				if (const FJamLocalizationRow* RowData = reinterpret_cast<const FJamLocalizationRow*>(RowPair.Value))
				{
					MergedRows.Add(RowPair.Key, *RowData);
				}
			}
		}
	}

	TArray<FPolyglotTextData> PolyglotBatch;
	PolyglotBatch.Reserve(MergedRows.Num());

	for (const TPair<FName, FJamLocalizationRow>& Pair : MergedRows)
	{
		const FString KeyStr = Pair.Key.ToString();
		const FJamLocalizationRow& Row = Pair.Value;
		const FString ResolvedNamespace = Row.Namespace.IsEmpty() ? DefaultNamespace : Row.Namespace;
		const FString NativeSource = Row.En.IsEmpty() ? KeyStr : Row.En;

		FPolyglotTextData Polyglot(ELocalizedTextSourceCategory::Game, ResolvedNamespace, KeyStr, NativeSource, TEXT("en"));
		Polyglot.AddLocalizedString(TEXT("en"), NativeSource);
		Polyglot.AddLocalizedString(TEXT("en-US"), NativeSource);

		if (!Row.ZhHans.IsEmpty())
		{
			Polyglot.AddLocalizedString(TEXT("zh-Hans"), Row.ZhHans);
			Polyglot.AddLocalizedString(TEXT("zh-CN"), Row.ZhHans);
			Polyglot.AddLocalizedString(TEXT("zh"), Row.ZhHans);
		}

		for (const TPair<FString, FString>& Extra : Row.AdditionalCultures)
		{
			if (!Extra.Key.IsEmpty() && !Extra.Value.IsEmpty())
			{
				Polyglot.AddLocalizedString(Extra.Key, Extra.Value);
			}
		}

		if (Polyglot.IsValid())
		{
			PolyglotBatch.Add(MoveTemp(Polyglot));
		}
	}

	if (PolyglotBatch.Num() > 0)
	{
		FTextLocalizationManager::Get().RegisterPolyglotTextData(PolyglotBatch, true);
	}
}

bool UGameJamLocalizationSubsystem::SetLanguage(const FString& CultureCode)
{
	FString Normalized = CultureCode.TrimStartAndEnd();
	if (Normalized.IsEmpty())
	{
		Normalized = TEXT("zh-Hans");
	}
	else if (Normalized.StartsWith(TEXT("zh"), ESearchCase::IgnoreCase))
	{
		Normalized = TEXT("zh-Hans");
	}
	else if (Normalized.StartsWith(TEXT("en"), ESearchCase::IgnoreCase))
	{
		Normalized = TEXT("en");
	}

	RefreshPolyglotRegistrations();

	const bool bApplied = FInternationalization::Get().SetCurrentLanguageAndLocale(Normalized);
#if WITH_EDITOR
	FTextLocalizationManager::Get().EnableGameLocalizationPreview(Normalized);
#endif
	FTextLocalizationManager::Get().WaitForAsyncTasks();

	ActiveCultureCode = Normalized;
	OnLanguageChanged.Broadcast(ActiveCultureCode);
	return bApplied;
}

FString UGameJamLocalizationSubsystem::GetCurrentLanguage() const
{
	if (!ActiveCultureCode.IsEmpty())
	{
		return ActiveCultureCode;
	}
	return FInternationalization::Get().GetCurrentLanguage()->GetName();
}

TArray<FJamLanguageOption> UGameJamLocalizationSubsystem::GetSupportedLanguages() const
{
	if (const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get())
	{
		if (Settings->SupportedLanguages.Num() > 0)
		{
			return Settings->SupportedLanguages;
		}
	}

	TArray<FJamLanguageOption> Defaults;
	Defaults.Add({ TEXT("zh-Hans"), FText::FromString(TEXT("简体中文")) });
	Defaults.Add({ TEXT("en"), FText::FromString(TEXT("English")) });
	return Defaults;
}

FText UGameJamLocalizationSubsystem::GetJamText(const FString& Key, const FString& FallbackSource)
{
	if (Key.IsEmpty())
	{
		return FText::GetEmpty();
	}

	if (const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get())
	{
		if (UStringTable* TableAsset = Settings->PrimaryUIStringTable.LoadSynchronous())
		{
			const FName TableId = TableAsset->GetStringTableId();
			FString DummySource;
			if (TableAsset->GetStringTable()->GetSourceString(FTextKey(Key), DummySource))
			{
				return FText::FromStringTable(TableId, Key);
			}
		}
	}

	FString NativeSource = FallbackSource;
	if (NativeSource.IsEmpty())
	{
		if (const FJamLocalizationRow* BuiltIn = GetBuiltInStarterRows().Find(FName(*Key)))
		{
			NativeSource = BuiltIn->En;
		}
		else
		{
			NativeSource = Key;
		}
	}

	return FText::ChangeKey(FTextKey(DefaultNamespace), FTextKey(Key), FText::FromString(NativeSource));
}

UFont* UGameJamLocalizationSubsystem::GetPrimaryUIFont()
{
	if (const UGameJamProjectSettings* Settings = UGameJamProjectSettings::Get())
	{
		return Settings->PrimaryUIFont.LoadSynchronous();
	}
	return nullptr;
}

void UGameJamLocalizationSubsystem::ApplyPrimaryFontToWidgetTree(UUserWidget* RootWidget)
{
	if (!RootWidget || !RootWidget->WidgetTree)
	{
		return;
	}

	UFont* PrimaryFont = GetPrimaryUIFont();
	if (!PrimaryFont)
	{
		return;
	}

	RootWidget->WidgetTree->ForEachWidget([PrimaryFont](UWidget* Widget)
	{
		if (UTextBlock* TextWidget = Cast<UTextBlock>(Widget))
		{
			FSlateFontInfo FontInfo = TextWidget->GetFont();
			if (FontInfo.FontObject != PrimaryFont)
			{
				FontInfo.FontObject = PrimaryFont;
				FontInfo.TypefaceFontName = NAME_None;
				TextWidget->SetFont(FontInfo);
			}
		}
	});
}
