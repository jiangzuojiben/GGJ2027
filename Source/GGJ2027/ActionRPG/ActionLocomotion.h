#pragma once

#include "CoreMinimal.h"
#include "Animation/TrajectoryTypes.h"
#include "Engine/DataAsset.h"
#include "Rigs/FKControlRig.h"
#include "Variables/UAFNativeInputVariables.h"
#include "ActionLocomotion.generated.h"

class UPoseSearchDatabase;

UENUM(BlueprintType)
enum class EActionStance : uint8 { Axe, Bare, Shield };

UENUM(BlueprintType)
enum class EActionEvade : uint8 { None, Step, Roll };

UCLASS()
class UActionPoseProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere)
	EActionStance Stance = EActionStance::Axe;

	UPROPERTY(EditAnywhere)
	TObjectPtr<UPoseSearchDatabase> Database;

	// Wrist targets relative to the upper spine in mesh space (Y forward).
	UPROPERTY(EditAnywhere)
	FVector LeftHand;

	UPROPERTY(EditAnywhere)
	FVector RightHand;
};

USTRUCT()
struct FActionAnimInputs : public FUAFNativeInputVariablesBase
{
	GENERATED_BODY()

	UPROPERTY()
	FTransformTrajectory Trajectory;

	UPROPERTY()
	FQuat Travel = FQuat::Identity;

	UPROPERTY()
	float WarpAlpha = 0;

	UPROPERTY()
	FTransform CombatRoot;
};

// Snapshot written before UAF PrePhysics. The worker never queries the world.
struct FActionRigFrame
{
	FVector LeftHand = FVector(28, 30, -28);
	FVector RightHand = FVector(-28, 35, -15);
	FVector FootOffset = FVector::ZeroVector;
	FTransform MeshToWorld;
	FVector RollAxis = FVector::ForwardVector;
	float Delta = 0;
	bool bTraining = false;
	float Pitch = 0;
	float CatchWeight = 0;
	float Tuck = 0;
	float Roll = 0;
};

UCLASS()
class UActionGroundRig : public UFKControlRig
{
	GENERATED_BODY()
public:
	virtual bool Execute_Internal(const FName& InEventName) override;

private:
	struct FFootPlant
	{
		FVector World = FVector::ZeroVector;
		float Weight = 0;
		bool bContact = false;
	};
	FFootPlant Feet[2];

	struct FCachedRigBones
	{
		const URigHierarchy* Hierarchy = nullptr;
		uint32 TopologyHash = 0;
		int32 Pelvis = INDEX_NONE;
		int32 Spine = INDEX_NONE;
		int32 Thigh[2] = {INDEX_NONE, INDEX_NONE};
		int32 Calf[2] = {INDEX_NONE, INDEX_NONE};
		int32 Foot[2] = {INDEX_NONE, INDEX_NONE};
		double FootSoleZ[2] = {0., 0.};
		int32 UpperArm[2] = {INDEX_NONE, INDEX_NONE};
		int32 LowerArm[2] = {INDEX_NONE, INDEX_NONE};
		int32 Hand[2] = {INDEX_NONE, INDEX_NONE};
		int32 FingerDigits[2][12];
		FTransform FingerClosedLocal[2][12];

		FCachedRigBones()
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				for (int32 Idx = 0; Idx < 12; ++Idx)
				{
					FingerDigits[Side][Idx] = INDEX_NONE;
				}
			}
		}
	};
	FCachedRigBones CachedBones;
};
