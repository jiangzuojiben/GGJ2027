// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "JamSublevelInterface.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UJamSublevelLifecycleInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Optional lifecycle interface implemented by sublevel actors or LevelScriptActors
 * to receive notifications when a streamed sublevel finishes activating or starts unloading.
 */
class GGJ2027_API IJamSublevelLifecycleInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "GameJam|Sublevel")
	void OnJamSublevelActivated();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "GameJam|Sublevel")
	void OnJamSublevelDeactivating();
};
