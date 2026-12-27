// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameJamGameMode.generated.h"

class ULevel;
class APlayerController;

/**
 * Default gameplay-agnostic GameMode for both L_Persistent and standalone sublevel PIE testing.
 */
UCLASS(Blueprintable)
class GGJ2027_API AGameJamGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGameJamGameMode();

	virtual void StartPlay() override;

	/** Places or respawns the player's Pawn at a PlayerStart inside TargetLevel (or world origin fallback). */
	UFUNCTION(BlueprintCallable, Category = "GameJam|Flow")
	void PlacePlayerInSublevel(APlayerController* PlayerController, ULevel* TargetLevel);
};
