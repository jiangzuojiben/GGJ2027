// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameJamPlayerController.generated.h"

class UJamRootLayoutWidget;
class UInputAction;

/**
 * Default PlayerController mounting the CommonUI 4-layer RootLayout and binding system-level Pause input.
 */
UCLASS(Blueprintable)
class GGJ2027_API AGameJamPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AGameJamPlayerController();

	UFUNCTION(BlueprintCallable, Category = "GameJam|UI")
	UJamRootLayoutWidget* EnsureRootLayout();

	UFUNCTION(BlueprintPure, Category = "GameJam|UI")
	UJamRootLayoutWidget* GetRootLayout() const { return RootLayoutWidget; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UFUNCTION()
	void HandlePauseInputTriggered();

private:
	UPROPERTY(Transient)
	TObjectPtr<UJamRootLayoutWidget> RootLayoutWidget;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CachedPauseAction;
};
