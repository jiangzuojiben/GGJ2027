#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ActionRPGGameMode.generated.h"

UCLASS()
class AActionAimHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};

UCLASS()
class GGJ2027_API AActionRPGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AActionRPGGameMode();
	virtual void StartPlay() override;
};
