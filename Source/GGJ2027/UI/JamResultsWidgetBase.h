// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/JamActivatableWidget.h"
#include "Core/GameJamTypes.h"
#include "JamResultsWidgetBase.generated.h"

class UCommonTextBlock;
class UCommonButtonBase;
class UPanelWidget;

/**
 * Base results screen widget (Victory / Game Over).
 * Automatically populates optional bound widgets and triggers BP hook for custom animations.
 */
UCLASS(Abstract, Blueprintable)
class GGJ2027_API UJamResultsWidgetBase : public UJamActivatableWidget
{
	GENERATED_BODY()

public:
	UJamResultsWidgetBase(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintCallable, Category = "GameJam|Results")
	void SetMatchResult(const FJamMatchResult& InResult);

	UFUNCTION(BlueprintPure, Category = "GameJam|Results")
	const FJamMatchResult& GetMatchResult() const { return CachedResult; }

protected:
	virtual void NativeOnInitialized() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "GameJam|Results", meta = (DisplayName = "On Match Result Updated"))
	void BP_OnMatchResultUpdated(const FJamMatchResult& Result);

	UFUNCTION()
	void HandleRetryClicked();

	UFUNCTION()
	void HandleMainMenuClicked();

	void RefreshResultDisplay();

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> Text_Subtitle;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> Box_StatsContainer;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> Btn_Retry;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> Btn_MainMenu;

private:
	FJamMatchResult CachedResult;
};
