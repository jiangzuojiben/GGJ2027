#include "ActionRPG/LeviathanAxeActor.h"
#include "ActionRPG/ActionCombat.h"
#include "ActionRPG/ActionRPGPawn.h"
#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

ALeviathanAxeActor::ALeviathanAxeActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// Read the final animated socket, including Mover and the upper-body IK pass.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>("Grip"));
	auto* Shaft = CreateDefaultSubobject<UStaticMeshComponent>("Shaft");
	Shaft->SetupAttachment(RootComponent);
	Shaft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Accent(TEXT("/Game/Core/Materials/MI_Grid_Accent_Interactive"));
	const TCHAR* Path = TEXT("/Game/ActionRPG/Assets/GoW/Axe/SM_Axe");
	const bool bImported = FPackageName::DoesPackageExist(Path) &&
		FPackageName::DoesPackageExist(TEXT("/Game/ActionRPG/Assets/GoW/Hero/SK_Hero")) &&
		FPackageName::DoesPackageExist(TEXT("/Game/ActionRPG/Locomotion/Imported/CHT_Stance"));
	auto* ImportedMesh = bImported ? LoadObject<UStaticMesh>(nullptr, Path) : nullptr;
	Shaft->SetStaticMesh(ImportedMesh ? ImportedMesh : Cylinder.Object.Get());
	if (!ImportedMesh)
	{
		Shaft->SetRelativeScale3D({.035,.035,.78});
		auto* Blade = CreateDefaultSubobject<UStaticMeshComponent>("Blade");
		Blade->SetupAttachment(RootComponent);
		Blade->SetStaticMesh(Cube.Object);
		Blade->SetMaterial(0, Accent.Object);
		Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Blade->SetRelativeScale3D({.24,.06,.18});
		Blade->SetRelativeLocationAndRotation({6,0,29}, FRotator(-10,0,0));
	}

	FrostTrail = CreateDefaultSubobject<UNiagaraComponent>("FrostTrail");
	FrostTrail->SetupAttachment(RootComponent);
	FrostTrail->SetAutoActivate(false);
	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Trail(TEXT("/Game/ActionRPG/Combat/NS_FrostTrail"));
	FrostTrail->SetAsset(Trail.Object);
}

void ALeviathanAxeActor::BeginPlay()
{
	Super::BeginPlay();
	Hero = CastChecked<AActionRPGPawn>(GetOwner());
	Socket = "hand_r";
	GripOffset = FVector(-8,1,0);
	if (Hero->Hero->DoesSocketExist("AxeSocket"))
	{
		Socket = "AxeSocket";
		GripOffset = FVector::ZeroVector;
	}
	Grip();
	if (HasAuthority())
	{
		auto* ASC = Hero->AbilitySystem.Get();
		LightHandle = ASC->GiveAbility(FGameplayAbilitySpec(UAxeThrowAbility::StaticClass()));
		HeavyHandle = ASC->GiveAbility(FGameplayAbilitySpec(UAxeThrowAbility::StaticClass()));
		RecallHandle = ASC->GiveAbility(FGameplayAbilitySpec(UAxeRecallAbility::StaticClass()));
	}
}

void ALeviathanAxeActor::EndPlay(const EEndPlayReason::Type Reason)
{
	Thaw();
	if (IsValid(Hero) && HasAuthority())
	{
		for (auto Handle : {LightHandle, HeavyHandle, RecallHandle})
			Hero->AbilitySystem->ClearAbility(Handle);
	}
	Super::EndPlay(Reason);
}

UAxeThrowAbility::UAxeThrowAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ActivationBlockedTags.AddTag(ActionRPGInput::Thrown);
}

void UAxeThrowAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
	auto* Pawn = Cast<AActionRPGPawn>(Info->AvatarActor.Get());
	auto* Axe = Pawn ? Pawn->Axe.Get() : nullptr;
	const bool bReady = IsValid(Axe) && Axe->CanThrow() && Axe->Windup <= 0 && CommitAbility(Handle, Info, Activation);
	if (bReady)
	{
		Axe->bHeavy = Handle == Axe->HeavyHandle;
		Axe->Windup = (Axe->bHeavy ? 28.f : 15.f) / 60.f;
	}
	EndAbility(Handle, Info, Activation, false, !bReady);
}

UAxeRecallAbility::UAxeRecallAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ActivationRequiredTags.AddTag(ActionRPGInput::Thrown);
}

void UAxeRecallAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
	auto* Pawn = Cast<AActionRPGPawn>(Info->AvatarActor.Get());
	auto* Axe = Pawn ? Pawn->Axe.Get() : nullptr;
	const bool bReady = IsValid(Axe) && (Axe->State == EAxeState::Flying || Axe->State == EAxeState::Embedded)
		&& CommitAbility(Handle, Info, Activation);
	if (bReady) Axe->Recall();
	EndAbility(Handle, Info, Activation, false, !bReady);
}

void ALeviathanAxeActor::RequestThrow(bool bHeavyThrow)
{
	Hero->AbilitySystem->TryActivateAbility(bHeavyThrow ? HeavyHandle : LightHandle);
}

void ALeviathanAxeActor::RequestRecall()
{
	Hero->AbilitySystem->TryActivateAbility(RecallHandle);
}

bool ALeviathanAxeActor::CanThrow() const
{
	return State == EAxeState::Aiming && !Hero->Combat->LocksMovement() &&
		Hero->Evade == EActionEvade::None && !Hero->bBlockHeld && Hero->TurnStart < 0;
}

void ALeviathanAxeActor::SetAim(bool bAim)
{
	if (State != EAxeState::InHand && State != EAxeState::Aiming) return;
	State = bAim && Hero->bAxeEquipped ? EAxeState::Aiming : EAxeState::InHand;
	if (State == EAxeState::InHand) Windup = 0;
}

FTransform ALeviathanAxeActor::HandTransform() const
{
	FTransform Hand = Hero->Hero->GetSocketTransform(Socket);
	Hand.SetLocation(Hand.TransformPosition(GripOffset));
	if (Socket == "hand_r")
		Hand.SetRotation(FRotator(-20, Hero->GetActorRotation().Yaw + 50, 0).Quaternion());
	return Hand;
}

void ALeviathanAxeActor::Grip()
{
	AttachToComponent(Hero->Hero, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	SetActorRelativeLocation(GripOffset);
	RootComponent->SetUsingAbsoluteRotation(Socket == "hand_r");
	SetActorRotation(HandTransform().GetRotation());
	State = EAxeState::InHand;
	SetAim(Hero->bAimHeld);
}

void ALeviathanAxeActor::Release()
{
	FVector Eye;
	FRotator View;
	Hero->GetController()->GetPlayerViewPoint(Eye, View);
	const FVector Far = Eye + View.Vector() * 6000;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(AxeAim), false, Hero);
	Query.AddIgnoredActor(this);
	FHitResult Impact;
	// Training capsules block Pawn but deliberately ignore Visibility.
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Impact, Eye, Far, ECC_Pawn, Query);
	const FVector To = (bHit ? Impact.ImpactPoint : Far) - GetActorLocation();
	const float Speed = bHeavy ? 2300.f : 3100.f;
	const double Flight = FMath::Clamp(To.Size() / Speed, .02, 1.2);
	Velocity = To.GetSafeNormal() * Speed;
	if (bHit) Velocity.Z -= .5 * GetWorld()->GetGravityZ() * Flight;

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	RootComponent->SetUsingAbsoluteRotation(false);
	State = EAxeState::Flying;
	Elapsed = 0;
	Hero->SetThrown(true);
	Hero->PulseAttackFOV(bHeavy ? 3.f : 1.5f, .22f);
	FrostTrail->Activate(true);
}

void ALeviathanAxeActor::Embed(const FHitResult& Hit)
{
	State = EAxeState::Embedded;
	FrostTrail->Deactivate();
	const FVector Normal = Hit.ImpactNormal.GetSafeNormal();
	const FQuat Rotation = FRotationMatrix::MakeFromX(-Normal).ToQuat();
	// Seat the cutting edge inside the hit surface, leaving the grip exposed.
	SetActorLocationAndRotation(Hit.ImpactPoint - Rotation.RotateVector({12,0,29}), Rotation);
	if (auto* Component = Hit.GetComponent())
		AttachToComponent(Component, FAttachmentTransformRules::KeepWorldTransform, Hit.BoneName);
	if (auto* Target = Cast<AActionTrainingTarget>(Hit.GetActor()))
	{
		Target->React(Velocity.GetSafeNormal2D(), bHeavy ? 0 : 18, bHeavy ? 10 : 22, bHeavy);
		if (bHeavy)
		{
			FrozenTarget = Target;
			Target->SetFrozen(true);
		}
		Hero->NotifyCameraHit(nullptr, bHeavy ? .65f : .32f, 0);
	}
}

void ALeviathanAxeActor::Thaw()
{
	if (FrozenTarget.IsValid()) FrozenTarget->SetFrozen(false);
	FrozenTarget.Reset();
}

void ALeviathanAxeActor::Recall()
{
	const bool bRestartTrail = State == EAxeState::Embedded;
	Thaw();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	State = EAxeState::Recalling;
	ReturnStart = GetActorLocation();
	ReturnRotation = GetActorQuat();
	const FVector Hand = HandTransform().GetLocation();
	const double Range = FVector::Distance(ReturnStart, Hand);
	Duration = FMath::Clamp(Range / 2500., .35, 1.2);
	Elapsed = 0;
	ReturnControl = (ReturnStart + Hand) * .5 + Hero->GetActorRightVector() * FMath::Clamp(Range * .45, 100., 470.)
		+ FVector::UpVector * FMath::Clamp(Range * .28, 70., 240.);
	if (bRestartTrail || !FrostTrail->IsActive()) FrostTrail->Activate(true);
}

void ALeviathanAxeActor::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!IsValid(Hero)) { Destroy(); return; }
	CatchWeight = FMath::Max(0.f, CatchWeight - Dt / .235f);
	if (State == EAxeState::Aiming || State == EAxeState::InHand)
	{
		if (Socket == "hand_r") SetActorRotation(HandTransform().GetRotation());
		if (!CanThrow()) Windup = 0;
		if (Windup > 0)
		{
			Windup = FMath::Max(0.f, Windup - Dt);
			if (Windup == 0 && Hero->GetController()) Release();
		}
		return;
	}
	Elapsed += Dt;
	if (State == EAxeState::Flying)
	{
		const FVector Start = GetActorLocation();
		const FVector Gravity(0,0,GetWorld()->GetGravityZ());
		const FVector End = Start + (Velocity + Gravity * (.5 * Dt)) * Dt;
		Velocity += Gravity * Dt;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(AxeSweep), false, Hero);
		Query.AddIgnoredActor(this);
		FHitResult Hit;
		if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(9), Query))
			Embed(Hit);
		else
		{
			const FQuat Spin(bHeavy ? FVector::RightVector : FVector::UpVector, Elapsed * 29.);
			SetActorLocationAndRotation(End, Velocity.Rotation().Quaternion() * Spin);
			if (Elapsed >= 2.f) Recall();
		}
	}
	else if (State == EAxeState::Recalling)
	{
		const FTransform Hand = HandTransform();
		const double T = FMath::Min(1.f, Elapsed / Duration);
		const double U = 1 - T;
		const FVector Point = U*U*ReturnStart + 2*U*T*ReturnControl + T*T*Hand.GetLocation();
		const FQuat GripRotation = FQuat::Slerp(ReturnRotation, Hand.GetRotation(), FMath::SmoothStep(.3, .93, T));
		const FQuat Spin(FVector::RightVector, 4 * PI * FMath::SmoothStep(0., .95, T));
		SetActorLocationAndRotation(Point, GripRotation * Spin);
		if (T >= 1)
		{
			FrostTrail->Deactivate();
			Grip();
			Hero->SetThrown(false);
			CatchWeight = 1;
			Hero->NotifyCameraHit(nullptr, .68f, .625f);
		}
	}
}

void ALeviathanAxeActor::Pose(FVector& RightHand) const
{
	if (State == EAxeState::Recalling)
		RightHand = FVector(-38,54,11);
	else if (CanThrow())
	{
		const FVector Raised = bHeavy && Windup > 0 ? FVector(-26,-8,49) : FVector(-47,9,22);
		RightHand = FMath::Lerp(Raised, FVector(-22,62,14), Windup > 0 ? 1.f - FMath::SmoothStep(0.f,.12f,Windup) : 0.f);
	}
}
