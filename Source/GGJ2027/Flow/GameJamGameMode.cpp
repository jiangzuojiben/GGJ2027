// Copyright Epic Games, Inc. All Rights Reserved.

#include "Flow/GameJamGameMode.h"
#include "Flow/GameJamPlayerController.h"
#include "Flow/GameJamDefaultPawn.h"
#include "Flow/GameJamFlowSubsystem.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

AGameJamGameMode::AGameJamGameMode()
{
	PlayerControllerClass = AGameJamPlayerController::StaticClass();
	DefaultPawnClass = AGameJamDefaultPawn::StaticClass();
}

void AGameJamGameMode::StartPlay()
{
	Super::StartPlay();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameJamFlowSubsystem* Flow = GI->GetSubsystem<UGameJamFlowSubsystem>())
		{
			APlayerController* PrimaryPC = UGameplayStatics::GetPlayerController(this, 0);
			Flow->BootFlow(PrimaryPC);
		}
	}
}

void AGameJamGameMode::PlacePlayerInSublevel(APlayerController* PlayerController, ULevel* TargetLevel)
{
	if (!PlayerController)
	{
		return;
	}

	FTransform SpawnTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, 120.0f));

	if (TargetLevel)
	{
		for (AActor* Actor : TargetLevel->Actors)
		{
			if (const APlayerStart* PlayerStart = Cast<APlayerStart>(Actor))
			{
				SpawnTransform = PlayerStart->GetActorTransform();
				break;
			}
		}
	}
	else if (AActor* FallbackStart = ChoosePlayerStart(PlayerController))
	{
		SpawnTransform = FallbackStart->GetActorTransform();
	}

	APawn* ExistingPawn = PlayerController->GetPawn();
	if (!IsValid(ExistingPawn))
	{
		UClass* PawnClassToSpawn = GetDefaultPawnClassForController(PlayerController);
		if (!PawnClassToSpawn)
		{
			PawnClassToSpawn = AGameJamDefaultPawn::StaticClass();
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ExistingPawn = GetWorld()->SpawnActor<APawn>(PawnClassToSpawn, SpawnTransform, SpawnParams);
		if (ExistingPawn)
		{
			PlayerController->Possess(ExistingPawn);
		}
	}
	else
	{
		ExistingPawn->SetActorLocationAndRotation(
			SpawnTransform.GetLocation(),
			SpawnTransform.GetRotation().Rotator(),
			false,
			nullptr,
			ETeleportType::TeleportPhysics);
	}

	PlayerController->SetControlRotation(SpawnTransform.GetRotation().Rotator());
	if (IsValid(ExistingPawn))
	{
		PlayerController->SetViewTarget(ExistingPawn);
	}
}
