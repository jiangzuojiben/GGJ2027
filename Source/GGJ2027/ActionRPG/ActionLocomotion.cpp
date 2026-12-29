#include "ActionRPG/ActionLocomotion.h"
#include "ActionRPG/ActionRPGPawn.h"
#include "ActionRPG/ActionCombat.h"
#include "ActionRPG/LeviathanAxeActor.h"
#include "Component/AnimNextComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "IControlRigObjectBinding.h"
#include "MoverComponent.h"
#include "PoseSearch/PoseSearchDatabase.h"
#if WITH_EDITOR
#include "PoseSearch/PoseSearchDerivedData.h"
#include "TimerManager.h"
#endif
#include "PoseSearch/PoseSearchSchema.h"
#include "RigVMCore/RigVMStruct.h"
#include "TwoBoneIK.h"
#include "ControlRigAssetReference.h"
#include "UAF/AbstractSkeleton/AbstractSkeletonLabelBinding.h"
#include "UAF/AbstractSkeleton/LabelBinding.h"
#include "Units/Execution/RigUnit_BeginExecution.h"
#include "BindableValue/UAFBindableTypes.h"
#include "Engine/SkeletalMesh.h"
#include "UAF/UAFAssetData.h"
#include "UAF/AnimNodeCore/UAFAnimNodeDescEx.h"

namespace
{
	// These 5.9 node types are registered USTRUCTs but their C++ headers are private to the plugins.
	template<class T, class Container>
	T& Field(Container& Value, FName Name)
	{
		const FProperty* Prop = Value.GetScriptStruct()->FindPropertyByName(Name);
		checkf(Prop && Prop->GetSize() == sizeof(T), TEXT("Unexpected UAF property %s"), *Name.ToString());
		return *Prop->ContainerPtrToValuePtr<T>(Value.GetMutableMemory());
	}

	FUAFInputVariableReference Variable(FName Name)
	{
		const auto* Type = FActionAnimInputs::StaticStruct();
		return FUAFInputVariableReference(FAnimNextVariableReference::FromProperty(Type->FindPropertyByName(Name), Type));
	}

	FUAFPropertyBinding Bind(FName Name)
	{
		FUAFPropertyBinding Binding;
		Binding.SourceVariable = Variable(Name);
		return Binding;
	}

	struct FCachedAnimVars
	{
		FUAFInputVariableReference CombatRoot = Variable("CombatRoot");
		FUAFInputVariableReference Trajectory = Variable("Trajectory");
		FUAFInputVariableReference Travel = Variable("Travel");
		FUAFInputVariableReference WarpAlpha = Variable("WarpAlpha");
	};

	const FCachedAnimVars& CachedAnimVars()
	{
		static const FCachedAnimVars Vars;
		return Vars;
	}

	struct FCachedTrajectoryProps
	{
		const FProperty* DeltaTime = nullptr;
		const FProperty* InOutTrajectory = nullptr;

		explicit FCachedTrajectoryProps(const UScriptStruct* Struct)
		{
			if (Struct)
			{
				DeltaTime = Struct->FindPropertyByName("DeltaTime");
				InOutTrajectory = Struct->FindPropertyByName("InOutTrajectory");
			}
		}
	};

	const FCachedTrajectoryProps& CachedTrajectoryProps(const UScriptStruct* Struct)
	{
		static const FCachedTrajectoryProps Props(Struct);
		return Props;
	}
}

void AActionRPGPawn::StartAnimation()
{
	using namespace UE::UAF;
	if (!Profile || !Profile->Database || !Profile->Database->Schema ||
		Profile->Database->Schema->GetSkeleton(UE::PoseSearch::DefaultRole) != Hero->GetSkeletalMeshAsset()->GetSkeleton())
	{
		UE_LOG(LogTemp, Warning, TEXT("ActionRPG requires a locomotion database built for this hero."));
		return;
	}
#if WITH_EDITOR
	// Create the editor index manager on the game thread, including on first use after generating the database.
	using namespace UE::PoseSearch;
	// A freshly loaded database may still be waiting for sequence dependencies. Never block that load.
	const auto Status = FAsyncPoseSearchDatabasesManagement::RequestAsyncBuildIndex(Profile->Database, ERequestAsyncBuildFlag::ContinueRequest);
	if (Status == EAsyncBuildIndexResult::InProgress)
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::StartAnimation);
		return;
	}
	if (Status == EAsyncBuildIndexResult::Failed)
	{
		UE_LOG(LogTemp, Error, TEXT("Unable to index %s"), *Profile->Database->GetPathName());
		return;
	}
#endif
	RigFrame.bTraining = Hero->GetSkeletalMeshAsset()->GetFName() == TEXT("TutorialTPP");
	TrajectoryUnit.InitializeAs(FindObjectChecked<UScriptStruct>(nullptr, TEXT("/Script/MoverAnimNext.RigUnit_GenerateMoverTrajectory")));
	Field<TObjectPtr<UMoverComponent>>(TrajectoryUnit, "MoverComponent") = Mover;
	Field<int32>(TrajectoryUnit, "NumHistorySamples") = 6;
	Field<float>(TrajectoryUnit, "HistorySamplingInterval") = .05f;
	Field<int32>(TrajectoryUnit, "NumPredictionSamples") = 6;

	TInstancedStruct<FUAFAnimNodeDesc> Search;
	Search.InitializeAsScriptStruct(FindObjectChecked<UScriptStruct>(nullptr, TEXT("/Script/UAFPoseSearch.MotionMatchingNodeDesc")));
	Field<FBindableContainer>(Search, "Databases").SetConstantValue(TArray<TObjectPtr<UObject>>{Profile->Database.Get()});
	Field<FBindableFloat>(Search, "SearchThrottleTime").SetConstantValue(.033f);
	Field<FBindableStruct>(Search, "PlayRate").SetConstantValue(FInstancedStruct::Make<FFloatInterval>(.85f, 1.18f));
	Field<FFloatInterval>(Search, "PoseJumpThresholdTime") = FFloatInterval(-.18f, .18f);

	TArray<TInstancedStruct<FUAFModifierAnimNodeDesc>> Mods;
	auto& Warp = Mods.AddDefaulted_GetRef();
	Warp.InitializeAsScriptStruct(FindObjectChecked<UScriptStruct>(nullptr, TEXT("/Script/UAFWarping.UAFStrafeWarpingNodeDesc")));
	Field<FBindableQuat>(Warp, "TargetOrientation").SetBinding(Bind("Travel"));
	Field<FBindableFloat>(Warp, "Alpha").SetBinding(Bind("WarpAlpha"));
	Field<TArray<FName>>(Warp, "SpineBones") = {"spine_01", "spine_02", "spine_03"};

	auto& AttackWarp = Mods.AddDefaulted_GetRef();
	AttackWarp.InitializeAsScriptStruct(FindObjectChecked<UScriptStruct>(nullptr, TEXT("/Script/UAFWarping.UAFWarpToTargetNodeDesc")));
	Field<FBindableTransform>(AttackWarp, "TargetRootBoneTransform").SetBinding(Bind("CombatRoot"));

	auto& History = Mods.AddDefaulted_GetRef();
	History.InitializeAsScriptStruct(FindObjectChecked<UScriptStruct>(nullptr, TEXT("/Script/UAFPoseSearch.UAFPoseHistoryNodeDesc")));
	Field<FBindableStruct>(History, "Trajectory").SetBinding(Bind("Trajectory"));
	Field<int32>(History, "PoseCount") = 8;
	auto* Labels = NewObject<UAbstractSkeletonLabelCollection>(this, NAME_None, RF_Transient);
	auto* Binding = NewObject<UAbstractSkeletonLabelBinding>(this, NAME_None, RF_Transient);
	Binding->SetSkeleton(Hero->GetSkeletalMeshAsset()->GetSkeleton());
	TArray<FUAFBoneTransformLabelBinding> Feet;
	for (FName Name : {FName("foot_l"), FName("foot_r")})
	{
		auto& Foot = Feet.AddDefaulted_GetRef();
		Labels->AddLabel(Name, FBoneTransformAnimationAttribute::StaticStruct());
		Foot.LabelReference = FUAFLabelReference(Labels, Labels->GetLabels().Last().Guid);
		Binding->BindAttribute(Foot.LabelReference, Name);
	}
	Field<FBindableContainer>(History, "CollectedBones").SetConstantValue(Feet);

	auto& Rig = Mods.AddDefaulted_GetRef();
	Rig.InitializeAsScriptStruct(FindObjectChecked<UScriptStruct>(nullptr, TEXT("/Script/UAFControlRig.UAFControlRigModifierDesc")));
	Field<FControlRigAssetStrongReference>(Rig, "ControlRigReference") = FControlRigAssetStrongReference(TSubclassOf<UControlRig>(UActionGroundRig::StaticClass()));

	TInstancedStruct<FUAFSystemFactoryAsset> System;
	System.InitializeAsScriptStruct(FindObjectChecked<UScriptStruct>(nullptr, TEXT("/Script/UAFAnimNode.UAFSystemFactoryAsset_AnimNode")));
	Field<FUAFAnimNodeDescEx>(System, "Node").Build(Search, Mods);
	AnimationSystem = NewObject<UUAFComponent>(this, TEXT("Locomotion"));
	auto* LabelProperty = FindFProperty<FObjectProperty>(UUAFComponent::StaticClass(), TEXT("LabelBinding"));
	check(LabelProperty);
	LabelProperty->SetObjectPropertyValue_InContainer(AnimationSystem, Binding);
	AnimationSystem->SetAsset(MoveTemp(System));
	AnimationSystem->RegisterComponent();
	AnimationSystem->AddPrerequisite(this, PrimaryActorTick, "PrePhysics");
	// The first PrePhysics can precede the pawn's first movement sample.
	FTransformTrajectory Idle;
	for (int32 Index = -3; Index <= 6; ++Index)
	{
		auto& Sample = Idle.Samples.AddDefaulted_GetRef();
		Sample.Position = Hero->GetComponentLocation();
		Sample.Facing = Hero->GetComponentQuat();
		Sample.TimeInSeconds = .1f * Index;
	}
	AnimationSystem->SetVariable(Variable("Trajectory"), Idle);
	AnimationSystem->SetVariable(Variable("CombatRoot"), Hero->GetComponentTransform());
}

void AActionRPGPawn::UpdateAnimation(float Dt)
{
	if (!AnimationSystem || Dt <= 0) return;
	const auto& TrajProps = CachedTrajectoryProps(TrajectoryUnit.GetScriptStruct());
	check(TrajProps.DeltaTime && TrajProps.InOutTrajectory);
	*TrajProps.DeltaTime->ContainerPtrToValuePtr<float>(TrajectoryUnit.GetMutableMemory()) = Dt;
	TrajectoryUnit.GetMutable<FRigVMStruct>().Execute();
	const auto& Trajectory = *TrajProps.InOutTrajectory->ContainerPtrToValuePtr<FTransformTrajectory>(TrajectoryUnit.GetMutableMemory());
	if (Trajectory.Samples.IsEmpty()) return;
	PredictedTravel = Trajectory.Samples.Last().Position - Hero->GetComponentLocation();
	const FVector Motion = Combat->LocksMovement() ? Combat->Facing : Mover->GetVelocity().GetSafeNormal2D();
	const auto& Vars = CachedAnimVars();
	ensure(AnimationSystem->SetVariable(Vars.CombatRoot, Combat->WarpTarget(Dt)));
	ensure(AnimationSystem->SetVariable(Vars.Trajectory, Trajectory));
	ensure(AnimationSystem->SetVariable(Vars.Travel, Motion.ToOrientationQuat()));
	ensure(AnimationSystem->SetVariable(Vars.WarpAlpha, Motion.IsNearlyZero() || Evade != EActionEvade::None ? 0.f : .85f));

	const bool bAiming = bAimHeld || CameraState == EActionCameraState::AimAxe;
	AimPitch = FMath::FInterpTo(AimPitch, bAiming ? FMath::Clamp(float(GetControlRotation().GetNormalized().Pitch), -30.f, 30.f) : 0.f, Dt, 15.f);
	RigFrame.Pitch = AimPitch;
	RigFrame.CatchWeight = Axe ? Axe->CatchWeight : 0;
	RigFrame.MeshToWorld = Hero->GetComponentTransform();
	RigFrame.Delta = Dt;
	RigFrame.RollAxis = RigFrame.MeshToWorld.InverseTransformVectorNoScale(EvadeDirection).Cross(FVector::UpVector).GetSafeNormal();
	if (Profile)
	{
		FVector Left = Profile->LeftHand, Right = Profile->RightHand;
		Combat->Pose(Left, Right);
		if (Axe) Axe->Pose(Right);
		RigFrame.LeftHand = FMath::VInterpTo(RigFrame.LeftHand, Left, Dt, 17.f);
		RigFrame.RightHand = FMath::VInterpTo(RigFrame.RightHand, Right, Dt, 17.f);
	}
	const bool bRoll = Evade == EActionEvade::Roll;
	RigFrame.Roll = bRoll ? FMath::SmoothStep(0., .54, EvadeTime) : 0;
	RigFrame.Tuck = bRoll ? FMath::Sin(PI * RigFrame.Roll) :
		Evade == EActionEvade::Step ? .28f * FMath::Sin(PI * EvadeTime / .32) : 0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FVector P = Hero->GetSocketLocation(Side ? TEXT("foot_r") : TEXT("foot_l"));
		P.Z = Hero->GetComponentLocation().Z;
		FHitResult Hit;
		const bool bHit = !bRoll && GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0,0,35), P - FVector(0,0,35),
			ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(GroundIK), false, this));
		RigFrame.FootOffset[Side] = FMath::FInterpTo(RigFrame.FootOffset[Side],
			bHit ? FMath::Clamp(Hit.ImpactPoint.Z - P.Z, -24., 24.) : 0., Dt, 19.f);
	}
}

bool UActionGroundRig::Execute_Internal(const FName& InEventName)
{
	if (InEventName != FRigUnit_BeginExecution::EventName) return Super::Execute_Internal(InEventName);
	const auto Binding = GetObjectBinding();
	const auto* Mesh = Binding ? Cast<USkeletalMeshComponent>(Binding->GetBoundObject()) : nullptr;
	const auto* Pawn = Mesh ? Cast<AActionRPGPawn>(Mesh->GetOwner()) : nullptr;
	URigHierarchy* H = GetHierarchy();
	if (!Pawn || !H) return true;
	const auto& Pose = Pawn->RigFrame;

	// Cache bone indices and static initial transforms once per hierarchy topology.
	const uint32 Hash = H->GetTopologyHash();
	if (CachedBones.Hierarchy != H || CachedBones.TopologyHash != Hash)
	{
		auto Lookup = [H](FName Name) { return H->GetIndex(FRigElementKey(Name, ERigElementType::Bone)); };
		CachedBones = FCachedRigBones();
		CachedBones.Hierarchy = H;
		CachedBones.TopologyHash = Hash;
		CachedBones.Pelvis = Lookup("pelvis");
		CachedBones.Spine = Lookup("spine_03");
		static const FName ThighNames[2] = {"thigh_l", "thigh_r"};
		static const FName CalfNames[2] = {"calf_l", "calf_r"};
		static const FName FootNames[2] = {"foot_l", "foot_r"};
		static const FName UpperArmNames[2] = {"upperarm_l", "upperarm_r"};
		static const FName LowerArmNames[2] = {"lowerarm_l", "lowerarm_r"};
		static const FName HandNames[2] = {"hand_l", "hand_r"};
		const FQuat FingerCurl(FVector::UpVector, -1.05);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			CachedBones.Thigh[Side] = Lookup(ThighNames[Side]);
			CachedBones.Calf[Side] = Lookup(CalfNames[Side]);
			CachedBones.Foot[Side] = Lookup(FootNames[Side]);
			if (CachedBones.Foot[Side] >= 0)
			{
				CachedBones.FootSoleZ[Side] = H->GetInitialGlobalTransform(CachedBones.Foot[Side]).GetTranslation().Z;
			}
			CachedBones.UpperArm[Side] = Lookup(UpperArmNames[Side]);
			CachedBones.LowerArm[Side] = Lookup(LowerArmNames[Side]);
			CachedBones.Hand[Side] = Lookup(HandNames[Side]);
			int32 FingerIdx = 0;
			for (const TCHAR* Finger : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
			{
				for (int32 Joint = 1; Joint <= 3; ++Joint)
				{
					const int32 Digit = Lookup(*FString::Printf(TEXT("%s_0%d_%s"), Finger, Joint, Side ? TEXT("r") : TEXT("l")));
					CachedBones.FingerDigits[Side][FingerIdx] = Digit;
					if (Digit >= 0)
					{
						FTransform Local = H->GetInitialLocalTransform(Digit);
						Local.SetRotation(Local.GetRotation() * FingerCurl);
						CachedBones.FingerClosedLocal[Side][FingerIdx] = Local;
					}
					++FingerIdx;
				}
			}
		}
	}

	auto SolveIdx = [H](int32 I, int32 J, int32 K, const FVector& Pole, const FVector& Target)
	{
		if (I < 0 || J < 0 || K < 0) return;
		auto Root = H->GetGlobalTransform(I), Joint = H->GetGlobalTransform(J), End = H->GetGlobalTransform(K);
		AnimationCore::SolveTwoBoneIK(Root, Joint, End, Pole, Target, false, 1., 1.);
		H->SetGlobalTransform(I, Root);
		H->SetGlobalTransform(J, Joint);
		H->SetGlobalTransform(K, End);
	};
	const int32 Pelvis = CachedBones.Pelvis, Spine = CachedBones.Spine;
	if (Pelvis < 0 || Spine < 0) return true;
	auto Hips = H->GetGlobalTransform(Pelvis);
	const double Lower = FMath::Min3(Pose.FootOffset.X, Pose.FootOffset.Y, 0.) - 38 * Pose.Tuck;
	Hips.AddToTranslation(FVector(0,0,Lower));
	H->SetGlobalTransform(Pelvis, Hips);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 Foot = CachedBones.Foot[Side];
		if (Foot < 0) continue;
		FVector Target = H->GetGlobalTransform(Foot).GetTranslation();
		const double Height = Target.Z - Lower;
		// Retain the contact point in world space. Release on lift or before the leg overextends.
		FFootPlant& Plant = Feet[Side];
		const double Sole = CachedBones.FootSoleZ[Side];
		const FVector Actual = Pose.MeshToWorld.TransformPosition(Target);
		const bool bLow = Height < Sole + 2.5 && Pose.Tuck < .01;
		if (bLow && Plant.Weight <= 0)
		{
			Plant.World = Actual;
			Plant.Weight = 1;
			Plant.bContact = true;
		}
		const FVector Locked = Pose.MeshToWorld.InverseTransformPosition(Plant.World);
		// Allow the leading foot to lift first during double support, including turns in place.
		const double Reach = Side ? 29. : 15.;
		const bool bCrossed = Side ? Locked.X > -2 : Locked.X < 2;
		if (!bLow || FVector::DistSquared2D(Locked, Target) > Reach * Reach || bCrossed)
		{
			Plant.bContact = false;
		}
		if (!Plant.bContact)
		{
			Plant.Weight = FMath::Max(0.f, Plant.Weight - Pose.Delta * (bLow ? 9.f : 22.f));
		}
		const float Blend = FMath::SmoothStep(0.f, 1.f, Plant.Weight);
		Target.X = FMath::Lerp(Target.X, Locked.X, Blend);
		Target.Y = FMath::Lerp(Target.Y, Locked.Y, Blend);
		const double Lift = bLow && Pose.bTraining ? 10 * FMath::Sin(PI * Plant.Weight) : 0.;
		Target.Z = FMath::Max(Sole, Height) + Lift + Pose.FootOffset[Side] + Pose.Tuck * 23;
		Target.Y += Pose.Tuck * 30;
		SolveIdx(CachedBones.Thigh[Side], CachedBones.Calf[Side], Foot,
			FVector(Side ? -20 : 20, 110, 55), Target);
	}
	const FQuat Tilt(FVector::ForwardVector, FMath::DegreesToRadians(Pose.Pitch - Pose.Tuck * 45));
	auto Chest = H->GetGlobalTransform(Spine);
	// Add the catch recoil above the locomotion pose. With mesh Y forward, +Y lowers the left shoulder.
	const double Recoil = Pose.CatchWeight * Pose.CatchWeight;
	const FQuat Shoulder(FVector::RightVector, FMath::DegreesToRadians(-10. * Recoil));
	Chest.SetRotation(Shoulder * Tilt * Chest.GetRotation());
	Chest.AddToTranslation(FVector(0,-2,-3) * Recoil);
	H->SetGlobalTransform(Spine, Chest);
	const FVector Center = Chest.GetLocation();
	SolveIdx(CachedBones.UpperArm[0], CachedBones.LowerArm[0], CachedBones.Hand[0], Center + FVector(65,-15,-55), Center + Tilt.RotateVector(Pose.LeftHand));
	SolveIdx(CachedBones.UpperArm[1], CachedBones.LowerArm[1], CachedBones.Hand[1], Center + FVector(-65,-15,-55), Center + Shoulder.RotateVector(Tilt.RotateVector(Pose.RightHand)));
	if (Pose.bTraining)
	{
		// The test clips contain no hand keys. Orient each wrist down its own forearm and close the grip.
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 Wrist = CachedBones.Hand[Side];
			const int32 Forearm = CachedBones.LowerArm[Side];
			if (Wrist >= 0 && Forearm >= 0)
			{
				auto Hand = H->GetGlobalTransform(Wrist);
				const FVector Arm = Hand.GetLocation() - H->GetGlobalTransform(Forearm).GetLocation();
				Hand.SetRotation(FRotationMatrix::MakeFromXZ(Side ? -Arm : Arm, FVector::UpVector).ToQuat());
				H->SetGlobalTransform(Wrist, Hand);
			}
			for (int32 Idx = 0; Idx < 12; ++Idx)
			{
				const int32 Digit = CachedBones.FingerDigits[Side][Idx];
				if (Digit >= 0)
				{
					H->SetLocalTransform(Digit, CachedBones.FingerClosedLocal[Side][Idx]);
				}
			}
		}
	}
	if (Pose.Roll > 0)
	{
		Hips.SetRotation(FQuat(Pose.RollAxis, -2 * PI * Pose.Roll) * Hips.GetRotation());
		H->SetGlobalTransform(Pelvis, Hips);
	}
	return true;
}
