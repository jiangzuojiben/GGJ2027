#include "ActionRPG/ActionCombat.h"
#include "ActionRPG/ActionRPGPawn.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AActionTrainingTarget::AActionTrainingTarget()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add("CameraTarget");
	auto* Capsule = CreateDefaultSubobject<UCapsuleComponent>("Collision");
	Capsule->InitCapsuleSize(38, 90);
	Capsule->SetCollisionProfileName("Pawn");
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	SetRootComponent(Capsule);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Accent(TEXT("/Game/Core/Materials/MI_Grid_Accent_Interactive"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>("Target");
	Body->SetupAttachment(Capsule);
	Body->SetStaticMesh(Cylinder.Object);
	Body->SetRelativeScale3D({.64,.64,1.75});
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	auto* Ring = CreateDefaultSubobject<UStaticMeshComponent>("Bullseye");
	Ring->SetupAttachment(Body);
	Ring->SetStaticMesh(Cylinder.Object);
	Ring->SetMaterial(0, Accent.Object);
	FrostMaterial = Accent.Object;
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetRelativeLocationAndRotation({48,0,13}, FRotator(90,0,0));
	Ring->SetUsingAbsoluteScale(true);
	Ring->SetRelativeScale3D({.48,.48,.06});
	Signal = CreateDefaultSubobject<UTextRenderComponent>("Signal");
	Signal->SetupAttachment(Capsule);
	Signal->SetRelativeLocation({0,0,105});
	Signal->SetHorizontalAlignment(EHTA_Center);
	Signal->SetWorldSize(22);
	Signal->SetText(FText::GetEmpty());
}

void AActionTrainingTarget::React(FVector Direction, float Push, int32 StunFrames, bool bBreak)
{
	if (bGuard && !bBreak) return;
	if (bGuard) ++Breaks;
	bGuard = false;
	StunTime = StunFrames / 60.f;
	Knockback = Direction * Push;
	Cooldown = 1.5f;
	Windup = 0;
}

void AActionTrainingTarget::SetFrozen(bool bFreeze)
{
	if (bFreeze && !Cast<UMaterialInstanceDynamic>(FrostMaterial))
	{
		auto* Ice = UMaterialInstanceDynamic::Create(FrostMaterial, this);
		Ice->SetVectorParameterValue("BaseColor", FLinearColor(.025f,.35f,.78f));
		Ice->SetVectorParameterValue("GridLineColor", FLinearColor(.34f,.92f,1.f));
		FrostMaterial = Ice;
	}
	bFrozen = bFreeze;
	Signal->SetText(bFreeze ? FText::FromString(TEXT("FROZEN")) : FText::GetEmpty());
	Signal->SetTextRenderColor(FColor::Cyan);
	Body->SetMaterial(0, bFreeze ? FrostMaterial.Get() : nullptr);
}

void AActionTrainingTarget::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bFrozen) return;
	auto* Player = Cast<AActionRPGPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Player || Dt <= 0) return;
	const FVector Delta = Player->GetActorLocation() - GetActorLocation();
	SetActorRotation(FRotator(0, Delta.Rotation().Yaw, 0));
	if (StunTime > 0)
	{
		const FVector Step = Knockback * FMath::Min(1.f, Dt / FMath::Min(.075f, StunTime));
		AddActorWorldOffset(Step, true);
		Knockback -= Step;
		StunTime = FMath::Max(0.f, StunTime - Dt);
	}
	else if (bAutoAttack && Delta.Size() < 215)
	{
		Cooldown -= Dt;
		bGuard = Attacks > 0 && Cooldown > 1.55f;
		if (Windup > 0)
		{
			Windup -= Dt;
			if (Windup <= 0)
			{
				Windup = 0;
				++Attacks;
				Cooldown = 2.6f;
				if (!GetWorld()->LineTraceTestByChannel(GetActorLocation(), Player->GetActorLocation(),
					ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(TargetAttack), false, this)))
					Player->Combat->ReceiveStrike(this, bRed);
			}
		}
		else if (Cooldown <= 0)
		{
			bRed = (Attacks % 3) == 2;
			Windup = .75f;
		}
	}
	else
	{
		Windup = 0;
		bGuard = false;
	}
	const bool bWarn = Windup > 0;
	const FString Label = StunTime > 0 ? TEXT("STUN") : bGuard ? TEXT("GUARD") :
		bWarn ? (bRed ? TEXT("BREAK") : Windup < .18f ? TEXT("NOW") : TEXT("ATTACK")) : TEXT("");
	if (Signal->Text.ToString() != Label)
	{
		Signal->SetText(FText::FromString(Label));
		Signal->SetTextRenderColor(bWarn ? (bRed ? FColor::Red : FColor::Yellow) : FColor::Cyan);
	}
	Body->SetRelativeRotation(FRotator(StunTime > 0 ? 16 : bWarn ? 13 * Windup : -8 * FMath::Max(0.f, Cooldown - 2.f), 0, 0));
}
