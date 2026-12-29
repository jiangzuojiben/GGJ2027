#include "ActionRPG/ActionCombat.h"
#include "ActionRPG/ActionRPGPawn.h"
#include "ActionRPG/CombatInputBufferComponent.h"
#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "DefaultMovementSet/LayeredMoves/RootMotionAttributeLayeredMove.h"
#include "EngineUtils.h"

namespace
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Attacking, "State.Combat.Attacking");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(DefenseBroken, "State.Combat.GuardBroken");

	bool InReach(const AActor* From, const AActor* To, FVector Forward, float Distance, float Angle)
	{
		const FVector Delta = To->GetActorLocation() - From->GetActorLocation();
		return FMath::Abs(Delta.Z) < 100 && Delta.Size2D() <= Distance &&
			Forward.Dot(Delta.GetSafeNormal2D()) >= FMath::Cos(FMath::DegreesToRadians(Angle)) &&
			!From->GetWorld()->LineTraceTestByChannel(From->GetActorLocation(), To->GetActorLocation(),
				ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(MeleeSight), false, From));
	}
}

UActionMeleeAbility::UActionMeleeAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ActivationOwnedTags.AddTag(Attacking);
}

void UActionMeleeAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* Info, const FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
	auto* Hero = Cast<AActionRPGPawn>(Info->AvatarActor.Get());
	if (!Hero || !Hero->Combat->Row(Hero->Combat->Requested) || !CommitAbility(Handle, Info, Activation))
	{
		EndAbility(Handle, Info, Activation, false, true);
		return;
	}
	Hero->Combat->BeginMove(this);
}

void UActionMeleeAbility::Finish()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
}

void UActionMeleeAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* Info, const FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled)
{
	if (auto* Hero = Cast<AActionRPGPawn>(Info->AvatarActor.Get()))
	{
		if (Hero->Combat->Running == this) Hero->Combat->EndMove();
	}
	Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled);
}

const FActionCombatRow* UActionCombat::Row(FName ID) const
{
	return Frames && !ID.IsNone() ? Frames->FindRow<FActionCombatRow>(ID, TEXT("Melee")) : nullptr;
}

void UActionCombat::Initialize(AActionRPGPawn* InPawn)
{
	Pawn = InPawn;
	// The editor may have created the table after the pawn CDO was constructed.
	if (!Frames) Frames = LoadObject<UDataTable>(nullptr, TEXT("/Game/ActionRPG/Combat/DT_Melee"));
	if (Pawn->HasAuthority())
		AbilityHandle = Pawn->AbilitySystem->GiveAbility(FGameplayAbilitySpec(UActionMeleeAbility::StaticClass()));
}

void UActionCombat::ResetCombat()
{
	if (!Pawn) return;
	Stop();
	SetGuard(false);
	if (bBroken) Pawn->AbilitySystem->RemoveLooseGameplayTag(DefenseBroken);
	bBroken = bHeavyHeld = bDoubleTap = bCounterHeavy = false;
	StopFrames = ParryFrames = Stagger = 0;
	LastGuardPress = -10;
	HeavyStart = -1;
	Phase = ECombatPhase::Idle;
}

bool UActionCombat::LocksMovement() const
{
	return Stagger || StopFrames || (Running && Move != "M13");
}

bool UActionCombat::ShowsShield() const
{
	return (Running && Data.bShield) || ParryFrames > 0;
}

void UActionCombat::SetGuard(bool bEnabled)
{
	if (bGuarding == bEnabled) return;
	bGuarding = bEnabled;
	if (bEnabled) Pawn->AbilitySystem->AddLooseGameplayTag(ActionRPGInput::Blocking);
	else Pawn->AbilitySystem->RemoveLooseGameplayTag(ActionRPGInput::Blocking);
}

void UActionCombat::Input(FGameplayTag Tag, bool bPressed)
{
	using namespace ActionRPGInput;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Tag == Block)
	{
		Pawn->bBlockHeld = bPressed;
		if (bPressed)
		{
			bDoubleTap = Now - LastGuardPress <= .25;
			LastGuardPress = bDoubleTap ? -10 : Now;
		}
		else
		{
			if (Move == "M13") Stop();
			if (!bDoubleTap) Pawn->CombatInputBuffer->ConsumeInput(Block);
		}
	}
	if (Tag == HeavyAttack)
	{
		bHeavyHeld = bPressed;
		if (bPressed)
		{
			HeavyStart = Now;
			bCounterHeavy = ParryFrames > 0;
		}
		else if (Now - HeavyStart < .220 && !bCounterHeavy)
		{
			// A tap releases the charge before commitment.
			if ((Move == "M05" || Move == "M18") && Frame < 14) Stop();
			Pawn->CombatInputBuffer->ConsumeInput(HeavyAttack);
		}
	}
	if (!bPressed) return;
	if (Tag == LightAttack)
	{
		// A queued light before the link is always the normal follow-up.
		bDelayed = bCancelOpen && (Move == "M01" || Move == "M02") && Frame >= 33 && Frame <= 45;
	}
	if (Tag == Evade || Tag == Block || Tag == HeavyAttack || Tag == LightAttack) ResolveInput();
}

void UActionCombat::ResolveInput()
{
	using namespace ActionRPGInput;
	if (!Frames || Stagger || StopFrames || Pawn->TurnStart >= 0) return;
	auto* Buffer = Pawn->CombatInputBuffer.Get();
	FGameplayTag Tag = Buffer->PeekInput();
	if (!Tag.IsValid() && bHeavyHeld && HeavyStart >= 0 && !Pawn->bAimHeld)
		Tag = HeavyAttack;
	const bool bGuard = Move == "M13";
	const bool bFree = !Running || bGuard;
	const bool bDefend = bFree || bCancelOpen || Frame < Data.EarlyDefense ||
		(Move == "M03" && !Victims.IsEmpty() && Frame >= Data.Startup + Data.Active - 1);
	const bool bStep = Pawn->Evade == EActionEvade::Step;
	const bool bChain = bStep && Pawn->EvadeTime >= .15 && Pawn->EvadeTime <= .33334;
	if (Pawn->Evade != EActionEvade::None)
	{
		if (bStep && Pawn->EvadeTime <= .32 && Tag == Evade)
		{
			Buffer->ConsumeInput(Tag);
			Pawn->bRollQueued = true;
			Pawn->RollDirection = Pawn->ReadIntent();
			return;
		}
		if (bChain && Tag == LightAttack)
		{
			const bool bBack = Pawn->EvadeDirection.Dot(Pawn->GetControlRotation().Vector()) < -.5;
			Buffer->ConsumeInput(Tag);
			Pawn->FinishEvade();
			Start(bBack ? "M19Back" : "M19Strike");
			return;
		}
		if (!bStep || Pawn->EvadeTime < .30 || Tag != Block) return;
		Pawn->FinishEvade();
	}
	if (Tag == Evade && bDefend && CastChecked<UCharacterMoverComponent>(Pawn->Mover)->IsOnGround())
	{
		Buffer->ConsumeInput(Tag);
		Stop();
		Pawn->StartEvade(EActionEvade::Step, Pawn->ReadIntent());
		Pawn->RecenterUntil = 0;
		Pawn->AssistAfter = GetWorld()->GetTimeSeconds() + .5;
		return;
	}
	if (Tag == Block && bDefend && !(Move == "M14" && !bCancelOpen))
	{
		Buffer->ConsumeInput(Tag);
		Start(bDoubleTap ? "M14" : "M13");
		bDoubleTap = false;
		return;
	}
	if ((Tag == LightAttack || Tag == HeavyAttack) && (bFree || bCancelOpen) && !Pawn->bAimHeld)
	{
		const bool bLight = Tag == LightAttack;
		const bool bAxe = Pawn->bAxeEquipped && !Pawn->AbilitySystem->HasMatchingGameplayTag(Thrown);
		if (Move == "M04") return;
		FName Next;
		if (ParryFrames) Next = bLight ? "M15" : "M16";
		else if (!bLight) Next = bAxe ? "M05" : "M18";
		else if (bDelayed && !bFree) Next = "M06";
		else if (!bFree && !Data.NextLight.IsNone()) Next = Data.NextLight;
		else Next = bAxe ? "M01" : "M17";
		Buffer->ConsumeInput(Tag);
		if (!bLight) bHeavyHeld = false;
		Start(Next);
		return;
	}
	if (Pawn->bBlockHeld && !bGuard && bDefend && !(Move == "M14" && !bCancelOpen))
		Start("M13");
}

void UActionCombat::Start(FName ID)
{
	if (!Row(ID)) return;
	Stop();
	Requested = ID;
	Pawn->AbilitySystem->TryActivateAbility(AbilityHandle);
	Requested = NAME_None;
}

void UActionCombat::Stop()
{
	if (Running) Running->Finish();
}

void UActionCombat::BeginMove(UActionMeleeAbility* Ability)
{
	Running = Ability;
	Move = Requested;
	Data = *Row(Move);
	Phase = ECombatPhase::Startup;
	Frame = 0;
	bCancelOpen = false;
	if (Move == "M13") return;

	LastGuardPress = -10;
	ParryFrames = 0;
	Origin = Pawn->GetActorLocation();
	Facing = FRotator(0, Pawn->GetControlRotation().Yaw, 0).Vector();
	float Best = 351;
	for (TActorIterator<AActionTrainingTarget> It(GetWorld()); It; ++It)
	{
		const float D = Pawn->GetDistanceTo(*It);
		if (D < Best && InReach(Pawn, *It, Facing, 350, 35))
		{
			Focus = *It;
			Best = D;
			if (Pawn->SoftLockTarget == *It) break;
		}
	}
	Pawn->PulseAttackFOV(Data.Shake * 3, .4f);
	Pawn->Mover->CancelFeaturesWithTag(Mover_AnimRootMotion_MeshAttribute);
	auto Root = MakeShared<FLayeredMove_RootMotionAttribute>();
	Root->Priority = 100;
	Pawn->Mover->QueueLayeredMove(FQueueLayeredMoveParams(Root));
}

void UActionCombat::EndMove()
{
	if (Move != "M13" && Frame < Data.Startup) Pawn->Mover->CancelFeaturesWithTag(Mover_AnimRootMotion_MeshAttribute);
	SetGuard(false);
	Victims.Reset();
	Focus.Reset();
	Move = NAME_None;
	Running = nullptr;
	Frame = 0;
	Data = {};
	Facing = FVector::ZeroVector;
	Phase = ECombatPhase::Idle;
	bCancelOpen = false;
}

FTransform UActionCombat::WarpTarget(float Dt) const
{
	FTransform Next = Pawn->Hero->GetComponentTransform();
	if (!Running || Move == "M13" || StopFrames || Frame >= Data.Startup) return Next;

	// Give UAF a world-space root for just this sample. Never chase a blocked path with a teleport.
	const FVector Here = Pawn->GetActorLocation();
	const float Remaining = FMath::Max(1, Data.Startup - Frame);
	const float Alpha = FMath::Min(1.f, 60 * Dt / Remaining);
	FVector Goal = Origin + Facing * Data.Advance;
	if (Focus.IsValid())
	{
		const FVector Target = Focus->GetActorLocation();
		const double Gap = FMath::Clamp(Data.Reach * .68, 98., 145.);
		Goal = Here + Facing * FMath::Max(0., FVector::Dist2D(Target, Here) - Gap);
	}
	const FVector Delta = (Goal - Here).GetSafeNormal2D() * FVector::Dist2D(Here, Goal);
	Next.AddToTranslation((Delta * Alpha).GetClampedToMaxSize(1150 * Dt));
	const float Yaw = FRotator::NormalizeAxis(Facing.Rotation().Yaw - Pawn->GetActorRotation().Yaw);
	Next.SetRotation(FRotator(0, FMath::Clamp(Yaw, -900.f * Dt, 900.f * Dt), 0).Quaternion() * Next.GetRotation());
	return Next;
}

void UActionCombat::Advance(float Dt)
{
	// Cap catch-up window to prevent a fixed-step spiral after any editor/OS frame hitch.
	Remainder += FMath::Min(Dt, 0.1f) * 60.;
	while (Remainder >= 1.)
	{
		Remainder -= 1.;
		Step();
	}
}

void UActionCombat::Step()
{
	if (ParryFrames) --ParryFrames;
	if (Running) ++Frame;
	if (StopFrames && --StopFrames)
	{
		Phase = ECombatPhase::Hitstop;
		return;
	}
	if (Stagger)
	{
		Phase = bBroken ? ECombatPhase::GuardBreak : ECombatPhase::Stagger;
		if (--Stagger) return;
		if (bBroken) Pawn->AbilitySystem->RemoveLooseGameplayTag(DefenseBroken);
		bBroken = false;
	}
	if (Move == "M13")
	{
		SetGuard(Frame >= Data.Startup);
		Phase = bGuarding ? ECombatPhase::Guard : ECombatPhase::Startup;
		bCancelOpen = Frame >= Data.Cancel;
	}
	else if (Running)
	{
		if (Frame < Data.Startup && Focus.IsValid())
		{
			const FVector To = Focus->GetActorLocation() - Pawn->GetActorLocation();
			if (To.Size2D() <= 350 && Facing.Dot(To.GetSafeNormal2D()) > .8)
				Facing = To.GetSafeNormal2D();
			else Focus.Reset();
		}
		if (Frame == Data.Startup) Pawn->Mover->CancelFeaturesWithTag(Mover_AnimRootMotion_MeshAttribute);
		// A second contact inside the first window resets per-target hits without extending it.
		const int32 FirstEnd = Data.Startup + Data.Active;
		const bool bSeparate = Data.SecondActive >= FirstEnd;
		const int32 EndFrame = bSeparate ? Data.SecondActive + Data.Active : FirstEnd;
		const bool bActive = (Frame >= Data.Startup && Frame < FirstEnd) ||
			(bSeparate && Frame >= Data.SecondActive && Frame < EndFrame);
		bCancelOpen = Frame >= Data.Cancel;
		Phase = bActive ? ECombatPhase::Active : Frame < Data.Startup ? ECombatPhase::Startup : ECombatPhase::Recovery;
		if (bActive)
		{
			if (Frame == Data.Startup || Frame == Data.SecondActive) Victims.Reset();
			Strike();
		}
		if (Frame >= FMath::Max(Data.Total, EndFrame + Data.Recovery) ||
			(Move == "M04" && bCancelOpen && !Pawn->ReadIntent().IsNearlyZero())) Stop();
	}
	else Phase = ParryFrames ? ECombatPhase::Parry : ECombatPhase::Idle;
	ResolveInput();
}

void UActionCombat::Impact(AActionTrainingTarget* Target, int32 FramesToStop, float Strength)
{
	StopFrames = FramesToStop;
	if (StopFrames) Phase = ECombatPhase::Hitstop;
	Pawn->NotifyCameraHit(Target, Strength, Pawn->HitstopSeconds > 0 ? FramesToStop / (60.f * Pawn->HitstopSeconds) : 0);
}

void UActionCombat::Strike()
{
	bool bFirst = true;
	for (TActorIterator<AActionTrainingTarget> It(GetWorld()); It; ++It)
	{
		auto* Target = *It;
		if (Victims.Contains(Target) || !InReach(Pawn, Target, Facing, Data.Reach, Data.HalfAngle)) continue;
		Victims.Add(Target);
		const bool bBreak = Move == "M14" || Move == "M18" || Move == "M05";
		const bool bBlocked = Target->bGuard && !bBreak;
		const FVector Away = (Target->GetActorLocation() - Pawn->GetActorLocation()).GetSafeNormal2D();
		Target->React(Away, Data.Push, Data.Stun, bBreak);
		if (!bBlocked) ++ConfirmedHits;
		Impact(Target, Data.Hitstop, bFirst ? Data.Shake * (bBlocked ? .3f : 1.f) : 0);
		bFirst = false;
	}
}

void UActionCombat::ReceiveStrike(AActionTrainingTarget* Source, bool bUnblockable)
{
	if (StopFrames || Stagger || ParryFrames || Move == "M15" || Move == "M16") return;
	const int32 EvadeFrame = FMath::RoundToInt(Pawn->EvadeTime * 60);
	const FActionCombatRow* StepData = Row("M19");
	if ((Pawn->Evade == EActionEvade::Step && StepData && EvadeFrame >= StepData->Startup && EvadeFrame < StepData->Active) ||
		(Pawn->Evade == EActionEvade::Roll && EvadeFrame >= 3 && EvadeFrame <= 21))
	{
		LastDefense = "Evade";
		return;
	}
	const FActionCombatRow* Shield = Row("M13");
	if (!Shield) return;
	const FVector To = (Source->GetActorLocation() - Pawn->GetActorLocation()).GetSafeNormal2D();
	const bool bFront = Pawn->GetActorForwardVector().Dot(To) > 0;
	// Releasing a tap drops sustained guard but preserves its precision window.
	const bool bCanParry = Move == "M13" || (!Running && Pawn->Evade == EActionEvade::None);
	if (bFront && !bUnblockable && bCanParry && GetWorld()->GetTimeSeconds() - LastGuardPress <= .18)
	{
		Stop();
		LastDefense = "Parry";
		ParryFrames = 38;
		Source->React(To, 22, 55, true);
		Pawn->PulseAttackFOV(-4.f, .625f);
		Impact(Source, Shield->Hitstop, 1.3f);
		return;
	}
	const bool bBlocked = bFront && bGuarding && !bUnblockable;
	bBroken = bFront && bGuarding && bUnblockable;
	LastDefense = bBroken ? "Break" : bBlocked ? "Block" : "Hit";
	if (bBroken) Pawn->AbilitySystem->AddLooseGameplayTag(DefenseBroken);
	if (!bBlocked)
	{
		Stop();
		Pawn->FinishEvade();
	}
	Stagger = Shield->Recovery * (bBroken ? 2 : 1);
	Impact(Source, Shield->Hitstop, bBlocked ? .45f : 1.1f);
}

void UActionCombat::Pose(FVector& Left, FVector& Right) const
{
	if (Stagger)
	{
		Left.Y -= 16;
		Right.Y -= 18;
		Right.Z -= 15;
	}
	if (!Running || Move == "M13") return;
	const int32 StartFrame = Data.SecondActive && Frame >= Data.SecondActive - 10 ? Data.SecondActive : Data.Startup;
	const float Swing = FMath::SmoothStep(-8.f, 6.f, float(Frame - StartFrame));
	const float Weight = FMath::SmoothStep(0.f, 6.f, float(Frame)) *
		(1 - FMath::SmoothStep(6.f, 24.f, float(Frame - StartFrame)));
	const bool bLeft = Data.bShield || Move == "M17B";
	FVector& Hand = bLeft ? Left : Right;
	const float Side = bLeft || Move == "M02" ? 1.f : -1.f;
	const bool bSlam = Move == "M04" || Move == "M05" || Move == "M16";
	const float Arc = FMath::Sin(Swing * PI);
	const FVector Target(Side * (1 - 2 * Swing) * (bSlam ? 16 : 47), 12 + 61 * Arc,
		bSlam ? 60 - 105 * Swing : 16 - 22 * Swing);
	Hand = FMath::Lerp(Hand, Target, Weight);
}
