#include "ActionRPG/ActionRPGPawn.h"
#include "ActionRPG/ActionCombat.h"
#include "ActionRPG/LeviathanAxeActor.h"
#include "ActionRPG/ActionHitShake.h"
#include "AbilitySystemComponent.h"
#include "DefaultMovementSet/LayeredMoves/BasicLayeredMoves.h"
#include "DefaultMovementSet/LayeredMoves/RootMotionAttributeLayeredMove.h"
#include "MoverComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "NativeGameplayTags.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"
#include "TimerManager.h"

namespace ActionCamera
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Aim, "State.Combat.Aiming");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Combat, "State.Combat.InCombat");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Sprint, "State.Movement.Sprinting");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Evade, "State.Action.Evading");
}

UActionHitShake::UActionHitShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	auto* Noise = CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(TEXT("Impact"));
	Noise->Duration = .42f;
	Noise->BlendInTime = 0.f;
	Noise->BlendOutTime = .32f;
	Noise->LocationAmplitudeMultiplier = 1.5f;
	Noise->LocationFrequencyMultiplier = 22.f;
	Noise->RotationAmplitudeMultiplier = 1.f;
	Noise->RotationFrequencyMultiplier = 18.f;
	Noise->Pitch.Amplitude = 1.8f;
	Noise->Yaw.Amplitude = .8f;
	Noise->Roll.Amplitude = .35f;
	Noise->FOV.Amplitude = 0.f;
	SetRootShakePattern(Noise);
}

void AActionRPGPawn::SetSoftLockTarget(AActor* Target)
{
	SoftLockTarget = Target != this && IsValid(Target) && Target->GetWorld() == GetWorld() ? Target : nullptr;
}

void AActionRPGPawn::ToggleSoftLock()
{
	if (SoftLockTarget.IsValid())
	{
		SoftLockTarget.Reset();
		return;
	}

	// Only search on request. Combat targeting can supply a specific actor directly.
	double BestScore = .5;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (*It == this || (!It->IsA<APawn>() && !It->ActorHasTag(TEXT("CameraTarget")))) continue;
		const FVector ToTarget = It->GetActorLocation() - GetActorLocation();
		if (ToTarget.SizeSquared() > FMath::Square(1800.)) continue;
		const double Score = GetControlRotation().Vector().Dot(ToTarget.GetSafeNormal());
		if (Score > BestScore && Controller->LineOfSightTo(*It))
		{
			BestScore = Score;
			SetSoftLockTarget(*It);
		}
	}
}

void AActionRPGPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float WorldDt = GetWorld()->GetDeltaSeconds();
	Combat->Advance(WorldDt);
	UpdateStance();
	if (!Combat->StopFrames) UpdateAnimation(DeltaSeconds);
	if (IsLocallyControlled() && IsPlayerControlled())
	{
		UpdateCameraControl(WorldDt);
	}
}

void AActionRPGPawn::UpdateCameraControl(float DeltaSeconds)
{
	using S = EActionCameraState;
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bEvading = AbilitySystem->HasMatchingGameplayTag(ActionCamera::Evade);
	const bool bAim = bAimHeld || AbilitySystem->HasMatchingGameplayTag(ActionCamera::Aim);
	const bool bCombat = bBlockHeld || Now < CombatUntil || AbilitySystem->HasMatchingGameplayTag(ActionCamera::Combat);
	const bool bSprint = bSprintHeld || AbilitySystem->HasMatchingGameplayTag(ActionCamera::Sprint);
	if (SoftLockTarget.IsValid() && GetSquaredDistanceTo(SoftLockTarget.Get()) > FMath::Square(2000.f))
	{
		SoftLockTarget.Reset();
	}
	if (bEvading) RecenterUntil = 0;
	if (TurnStart < 0)
	{
		CameraState = bAim ? S::AimAxe : SoftLockTarget.IsValid() ? S::SoftLock :
			bCombat ? S::Combat : bSprint ? S::Sprint : S::Explore;
	}

	FRotator View = GetControlRotation().GetNormalized();
	if (TurnStart >= 0)
	{
		const double Elapsed = Now - TurnStart;
		View.Yaw = TurnYaw + 180. * FMath::SmoothStep(0., .30, Elapsed);
		if (Elapsed >= .30)
		{
			bFinishTurn = true;
			EndQuickTurn();
		}
	}
	else if (!bEvading && Now >= AssistAfter)
	{
		if (CameraState == S::SoftLock)
		{
			const FVector Pivot = GetActorLocation() + FVector(0, 0, 75);
			const FRotator Aim = (SoftLockTarget->GetTargetLocation(this) - Pivot).Rotation();
			const double Error = FRotator::NormalizeAxis(Aim.Yaw - View.Yaw);
			const double Alpha = 1. - FMath::Exp(-5. * DeltaSeconds);
			View.Yaw += FMath::Clamp(Error - FMath::Clamp(Error, -4., 4.), -35., 35.) * Alpha;
			View.Pitch += (Aim.Pitch - View.Pitch) * Alpha;
		}
		else if (CameraState == S::Combat && Now < RecenterUntil)
		{
			const double Error = FRotator::NormalizeAxis(GetActorRotation().Yaw - View.Yaw);
			if (FMath::Abs(Error) > 35.)
			{
				View.Yaw += (Error - FMath::Sign(Error) * 30.) * (1. - FMath::Exp(-3. * DeltaSeconds));
			}
		}
	}
	const double MaxPitch = CameraState == S::Sprint ? 40. : bCombat && !bAim ? 45. : 50.;
	View.Pitch = FMath::Clamp(View.Pitch, -MaxPitch - 5., MaxPitch);
	Controller->SetControlRotation(View.GetNormalized());
}

void AActionRPGPawn::PulseAttackFOV(float Degrees, float Duration)
{
	PulseStart = GetWorld()->GetTimeSeconds();
	CombatUntil = PulseStart + 2.;
	RecenterUntil = PulseStart + 1.2;
	PulseFrom = AttackFOV;
	PulseDegrees = Degrees;
	PulseDuration = Duration;
}

void AActionRPGPawn::NotifyCameraHit(AActor* Victim, float ShakeScale, float HitstopScale)
{
	CombatUntil = GetWorld()->GetTimeSeconds() + 2.;
	const float Duration = FMath::Max(0.f, HitstopSeconds) * HitstopScale;
	if (Duration > 0.f)
	{
		for (AActor* Actor : {static_cast<AActor*>(this), Victim})
		{
			if (!IsValid(Actor) || Actor->GetWorld() != GetWorld()) continue;

			const bool bAlreadyFrozen = FrozenActors.Contains(Actor);
			// Mover advances on its own simulation clock, independent of actor dilation.
			// Cancel active root-motion override first and avoid stacking duplicate OverrideAll moves.
			if (auto* Movement = Actor->FindComponentByClass<UMoverComponent>())
			{
				Movement->CancelFeaturesWithTag(Mover_AnimRootMotion_MeshAttribute);
				if (!bAlreadyFrozen)
				{
					auto Stop = MakeShared<FLayeredMove_LinearVelocity>();
					Stop->MixMode = EMoveMixMode::OverrideAll;
					Stop->Priority = MAX_uint8;
					Stop->DurationMs = Duration * 1000.f;
					Movement->QueueLayeredMove(FQueueLayeredMoveParams(Stop));
				}
			}
			if (!bAlreadyFrozen)
			{
				FrozenActors.Add(Actor, Actor->CustomTimeDilation);
				Actor->CustomTimeDilation = 0.f;
			}
		}
		GetWorldTimerManager().SetTimer(HitstopTimer, this, &ThisClass::RestoreHitstop, Duration);
	}

	auto* PC = Cast<APlayerController>(GetController());
	if (PC && PC->IsLocalController() && HitShake && ShakeStrength > 0.f && ShakeScale > 0.f)
	{
		if (ActiveShake) ActiveShake->TeardownShake();
		ActiveShake = NewObject<UCameraShakeBase>(this, HitShake);
		ActiveShake->StartShake(PC->PlayerCameraManager, ShakeStrength * ShakeScale, ECameraShakePlaySpace::CameraLocal);
		LastShakeTime = GetWorld()->GetRealTimeSeconds();
	}
}

void AActionRPGPawn::RestoreHitstop()
{
	for (const auto& Pair : FrozenActors)
	{
		if (Pair.Key.IsValid() && Pair.Key->CustomTimeDilation == 0.f)
		{
			Pair.Key->CustomTimeDilation = Pair.Value;
		}
	}
	FrozenActors.Reset();
}

void AActionRPGPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Axe)) Axe->Destroy();
	Combat->ResetCombat();
	GetWorldTimerManager().ClearTimer(HitstopTimer);
	RestoreHitstop();
	EndQuickTurn();
	if (ActiveShake) ActiveShake->TeardownShake();
	Super::EndPlay(EndPlayReason);
}

void AActionRPGPawn::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	// GameplayCameras has already blended the rigs into its output camera.
	Super::CalcCamera(DeltaTime, OutResult);
	const float T = PulseDuration > 0.f ? (GetWorld()->GetTimeSeconds() - PulseStart) / PulseDuration : 1.f;
	AttackFOV = T < .3f ? FMath::Lerp(PulseFrom, PulseDegrees, FMath::SmoothStep(0.f, .3f, T))
		: PulseDegrees * (1.f - FMath::SmoothStep(.3f, 1.f, T));
	OutResult.FOV = FMath::Clamp(OutResult.FOV + AttackFOV, 5.f, 160.f);
	const FVector Right = OutResult.Rotation.RotateVector(FVector::RightVector);
	if (ActiveShake)
	{
		const double Now = GetWorld()->GetRealTimeSeconds();
		ActiveShake->UpdateAndApplyCameraShake(Now - LastShakeTime, 1.f, OutResult);
		LastShakeTime = Now;
		if (ActiveShake->IsFinished())
		{
			ActiveShake->TeardownShake();
			ActiveShake = nullptr;
		}
	}

	// Sweep the final blended and shaken ray, so a crossfade cannot pass through a corner.
	const FVector Pivot = GetActorLocation() + FVector(0, 0, 68);
	FHitResult Hit;
	const bool bBlocked = GetWorld()->SweepSingleByChannel(Hit, Pivot, OutResult.Location, FQuat::Identity,
		ECC_Camera, FCollisionShape::MakeSphere(15.f), FCollisionQueryParams(SCENE_QUERY_STAT(HeroCamera), false, this));
	const float Limit = bBlocked ? Hit.Time : 1.f;
	CameraClearance = FMath::Min(Limit, FMath::FInterpTo(CameraClearance, Limit, DeltaTime, 6.f));
	OutResult.Location = FMath::Lerp(Pivot, OutResult.Location, CameraClearance);
	CameraFOV = OutResult.FOV;
	ShoulderOffset = (OutResult.Location - Pivot).Dot(Right);
}
