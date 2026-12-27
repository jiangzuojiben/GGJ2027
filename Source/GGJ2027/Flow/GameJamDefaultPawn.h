// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameJamDefaultPawn.generated.h"

class USceneComponent;
class UCameraComponent;

/**
 * Minimal gameplay-agnostic camera anchor Pawn used before concrete gameplay Pawns are introduced.
 * Intentionally contains zero movement, combat, or genre-specific mechanics.
 */
UCLASS(Blueprintable)
class GGJ2027_API AGameJamDefaultPawn : public APawn
{
	GENERATED_BODY()

public:
	AGameJamDefaultPawn();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> ViewCamera;
};
