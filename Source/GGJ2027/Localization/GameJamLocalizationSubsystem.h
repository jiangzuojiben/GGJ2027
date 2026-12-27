// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/DataTable.h"
#include "Core/GameJamTypes.h"
#include "GameJamLocalizationSubsystem.generated.h"

class UUserWidget;
class UFont;

/**
 * DataTable row schema for rapid Game Jam localization without offline commandlet compilation.
 * Each row registers into UE's FTextLocalizationManager via FPolyglotTextData.
 */
USTRUCT(BlueprintType)
struct GGJ2027_API FJamLocalizationRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Localization namespace (matches ST_JamUI namespace "JamUI" by default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
	FString Namespace = TEXT("JamUI");

	/** Native / English (en) source string. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
	FString En;

	/** Simplified Chinese (zh-Hans) localized string. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
	FString ZhHans;

	/** Optional extra cultures (e.g. "zh-Hant", "ja", "ko"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Localization")
	TMap<FString, FString> AdditionalCultures;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnJamLanguageChanged, const FString&, NewCultureCode);

/**
 * Runtime localization & typography subsystem.
 * Registers built-in and DataTable polyglot entries, manages live culture switching
 * (including PIE GameLocalizationPreview in Editor), and applies the project's primary UI font (Smiley Sans / 得意黑).
 */
UCLASS()
class GGJ2027_API UGameJamLocalizationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* DefaultNamespace = TEXT("JamUI");

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Rebuilds and registers all built-in + DataTable polyglot entries with FTextLocalizationManager. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Localization")
	void RefreshPolyglotRegistrations();

	/** Switches active game language & locale immediately (supports live PIE preview & packaged runtime). */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Localization")
	bool SetLanguage(const FString& CultureCode);

	/** Returns normalized active culture code (e.g. "zh-Hans" or "en"). */
	UFUNCTION(BlueprintPure, Category = "GameJam|Localization")
	FString GetCurrentLanguage() const;

	/** Returns configured language choices from GameJamProjectSettings. */
	UFUNCTION(BlueprintPure, Category = "GameJam|Localization")
	TArray<FJamLanguageOption> GetSupportedLanguages() const;

	/** Resolves a localized FText by key from ST_JamUI StringTable or JamUI namespace fallback. */
	UFUNCTION(BlueprintPure, Category = "GameJam|Localization", meta = (WorldContext = "WorldContextObject"))
	static FText GetJamText(const FString& Key, const FString& FallbackSource = TEXT(""));

	/** Returns the configured primary UI font (Smiley Sans / 得意黑), or nullptr if unavailable. */
	UFUNCTION(BlueprintPure, Category = "GameJam|Typography")
	static UFont* GetPrimaryUIFont();

	/** Applies the configured primary UI font across all TextBlocks and ComboBoxes in RootWidget's WidgetTree. */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Typography")
	static void ApplyPrimaryFontToWidgetTree(UUserWidget* RootWidget);

	/** Returns built-in starter UI localization rows (Key -> Row). */
	static const TMap<FName, FJamLocalizationRow>& GetBuiltInStarterRows();

	UPROPERTY(BlueprintAssignable, Category = "GameJam|Localization")
	FOnJamLanguageChanged OnLanguageChanged;

private:
	FString ActiveCultureCode;
};
