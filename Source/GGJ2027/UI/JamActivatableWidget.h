// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "JamActivatableWidget.generated.h"

UENUM(BlueprintType)
enum class EJamWidgetInputMode : uint8
{
	Default		UMETA(DisplayName = "Inherit / Default"),
	GameAndMenu	UMETA(DisplayName = "Game And Menu"),
	Game		UMETA(DisplayName = "Game Only"),
	Menu		UMETA(DisplayName = "Menu Only")
};

/**
 * Base activatable widget for all Game Jam screens.
 * Automatically configures CommonUI input mode and mouse capture behavior upon activation.
 */
UCLASS(Abstract, Blueprintable)
class GGJ2027_API UJamActivatableWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UJamActivatableWidget(const FObjectInitializer& ObjectInitializer);

	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GameJam|Input")
	EJamWidgetInputMode InputConfig = EJamWidgetInputMode::Menu;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GameJam|Input")
	EMouseCaptureMode GameMouseCaptureMode = EMouseCaptureMode::CapturePermanently;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GameJam|Input")
	bool bHideCursorDuringCapture = true;
};
