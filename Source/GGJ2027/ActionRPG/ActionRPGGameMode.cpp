#include "ActionRPG/ActionRPGGameMode.h"
#include "ActionRPG/ActionRPGPawn.h"
#include "ActionRPG/ActionCombat.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

void AActionAimHUD::DrawHUD()
{
	Super::DrawHUD();
	auto* Hero = Cast<AActionRPGPawn>(GetOwningPawn());
	if (!Hero || Hero->CameraState != EActionCameraState::AimAxe || !Canvas) return;
	const float X = Canvas->ClipX * .5f, Y = Canvas->ClipY * .5f;
	const float Scale = FMath::Max(1.f, Canvas->ClipY / 900.f);
	for (int Side : {-1, 1})
	{
		for (int Up : {-1, 1})
		{
			const float Outer = X + Side * 10 * Scale, Inner = X + Side * 6 * Scale;
			const float Tip = Y + Up * 5 * Scale;
			DrawLine(Outer,Y,Inner,Tip,FLinearColor(0,.05f,.09f,.8f),3*Scale);
			DrawLine(Outer,Y,Inner,Tip,FLinearColor(.38f,.9f,1),1.5f*Scale);
		}
	}
	DrawRect(FLinearColor::White,X-Scale,Y-Scale,2*Scale,2*Scale);
}

AActionRPGGameMode::AActionRPGGameMode()
{
	HUDClass = AActionAimHUD::StaticClass();
	DefaultPawnClass = AActionRPGPawn::StaticClass();
}

void AActionRPGGameMode::StartPlay()
{
	Super::StartPlay();
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player && GetWorld()->GetMapName().EndsWith(TEXT("L_ActionRPG_Arena")) &&
		!UGameplayStatics::GetActorOfClass(this, AActionTrainingTarget::StaticClass()))
	{
		const FVector Spawn = Player->GetActorLocation() + Player->GetActorForwardVector() * 280 - FVector(0,0,9);
		GetWorld()->SpawnActor<AActionTrainingTarget>(Spawn, FRotator(0, 180, 0));
	}
}
