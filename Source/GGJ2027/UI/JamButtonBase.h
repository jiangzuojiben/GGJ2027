// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Core/GameJamTypes.h"
#include "JamButtonBase.generated.h"

class UTextBlock;
class UBorder;

/**
 * Reusable CommonUI button base with built-in label text synchronization,
 * UI audio feedback, and keyboard/gamepad focus visual highlighting.
 */
UCLASS(Abstract, Blueprintable)
class GGJ2027_API UJamButtonBase : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UJamButtonBase();

	UFUNCTION(BlueprintCallable, Category = "GameJam|Button")
	void SetButtonText(const FText& InText);

	UFUNCTION(BlueprintPure, Category = "GameJam|Button")
	FText GetButtonText() const { return ButtonText; }

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeOnHovered() override;
	virtual void NativeOnUnhovered() override;
	virtual void NativeOnClicked() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;

	void RefreshLabelText();
	void RefreshVisualState();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Button", meta = (ExposeOnSpawn = true))
	FText ButtonText;

	/** Optional ST_JamUI / JamUI localization key (e.g. "Menu.Start"); when set, overrides ButtonText dynamically across language switches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Button", meta = (ExposeOnSpawn = true))
	FString TextLocalizationKey;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Button")
	EJamUISoundType ClickSoundType = EJamUISoundType::Confirm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Button")
	bool bPlayHoverSound = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Button|Appearance")
	FLinearColor NormalTint = FLinearColor(0.10f, 0.12f, 0.16f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameJam|Button|Appearance")
	FLinearColor HighlightTint = FLinearColor(0.20f, 0.48f, 0.85f, 0.98f);

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UBorder> BackgroundBorder;

private:
	bool bHasKeyboardOrGamepadFocus = false;
};
