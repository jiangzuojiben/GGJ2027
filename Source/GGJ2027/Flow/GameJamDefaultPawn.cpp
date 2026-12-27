// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flow/GameJamDefaultPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"

AGameJamDefaultPawn::AGameJamDefaultPawn()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	ViewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ViewCamera"));
	ViewCamera->SetupAttachment(SceneRoot);
	ViewCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
	ViewCamera->bUsePawnControlRotation = false;
}
