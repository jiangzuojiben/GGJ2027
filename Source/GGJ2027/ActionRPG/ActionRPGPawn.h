#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "ActionRPG/ActionCameraDirector.h"
#include "ActionRPG/ActionLocomotion.h"
#include "GameFramework/Pawn.h"
#include "GameplayTagContainer.h"
#include "MoverInputCmdContext.h"
#include "NativeGameplayTags.h"
#include "ActionRPGPawn.generated.h"

namespace ActionRPGInput
{
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(LightAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(HeavyAttack);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Evade);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Block);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Blocking);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Thrown);
}

class UCameraShakeBase;
class UGameplayCameraComponent;
class UCombatInputBufferComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;
class UMoverComponent;
struct FInputActionValue;

UCLASS()
class GGJ2027_API AActionRPGPawn : public APawn, public IMoverInputProducerInterface, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AActionRPGPawn();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void ProduceInput_Implementation(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Movement")
	TObjectPtr<UMoverComponent> Mover;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat")
	TObjectPtr<UCombatInputBufferComponent> CombatInputBuffer;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat")
	TObjectPtr<class UActionCombat> Combat;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Camera")
	EActionCameraState CameraState = EActionCameraState::Explore;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Camera")
	TObjectPtr<UGameplayCameraComponent> HeroCamera;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Camera")
	float CameraFOV = 76.f;

	/** Actual lateral displacement in cm, after obstruction correction. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Camera")
	float ShoulderOffset = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Camera")
	float CameraClearance = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Camera|Impact", meta=(ClampMin="0"))
	float ShakeStrength = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Camera|Impact", meta=(ClampMin="0"))
	float HitstopSeconds = .08f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Camera|Impact")
	TSubclassOf<UCameraShakeBase> HitShake;

	UFUNCTION(BlueprintCallable, Category="Camera")
	void SetSoftLockTarget(AActor* Target);

	UFUNCTION(BlueprintCallable, Category="Camera")
	void PulseAttackFOV(float Degrees, float Duration);

	/** Call from confirmed hit events only. Scale 0 disables either effect independently. */
	UFUNCTION(BlueprintCallable, Category="Camera")
	void NotifyCameraHit(AActor* Victim, float ShakeScale = 1.f, float HitstopScale = 1.f);

	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Animation")
	TObjectPtr<USkeletalMeshComponent> Hero;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Animation")
	FGameplayTagContainer StanceTags;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Animation")
	EActionStance Stance = EActionStance::Axe;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Movement")
	EActionEvade Evade = EActionEvade::None;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Animation")
	float AimPitch = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Animation")
	FVector PredictedTravel;

	UFUNCTION(BlueprintCallable, Category="Combat")
	void SetAxeInHand(bool bEquipped);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Combat")
	TObjectPtr<class ALeviathanAxeActor> Axe;

	FActionRigFrame RigFrame;

protected:
	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void DestroyPlayerInputComponent() override;

private:
	friend class UActionCombat;
	friend class ALeviathanAxeActor;
	void SetThrown(bool bThrown);
	void CameraInput(FGameplayTag Tag, bool bPressed);
	void UpdateCameraControl(float DeltaSeconds);
	void ToggleSoftLock();
	void EndQuickTurn();
	void RestoreHitstop();

	TWeakObjectPtr<AActor> SoftLockTarget;
	TMap<TWeakObjectPtr<AActor>, float> FrozenActors;
	FTimerHandle HitstopTimer;

	UPROPERTY(Transient)
	TObjectPtr<UCameraShakeBase> ActiveShake;

	double LastShakeTime = 0;
	double TurnStart = -1;
	double TurnYaw = 0;
	double TurnActorYaw = 0;
	void UpdateStance();
	void StartEvade(EActionEvade Stage, FVector Direction);
	void FinishEvade();
	FVector ReadIntent() const;
	void StartAnimation();
	void UpdateAnimation(float Dt);

	UPROPERTY()
	TObjectPtr<class UChooserTable> StanceChooser;

	UPROPERTY(Transient)
	TObjectPtr<UActionPoseProfile> Profile;

	UPROPERTY(Transient)
	TObjectPtr<class UUAFComponent> AnimationSystem;

	UPROPERTY(Transient)
	FInstancedStruct TrajectoryUnit;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Shield;

	bool bAxeEquipped = true;
	bool bRollQueued = false;
	bool bFinishTurn = false;
	double EvadeTime = 0;
	FVector EvadeDirection;
	FVector RollDirection;
	double CombatUntil = 0;
	double RecenterUntil = 0;
	double AssistAfter = 0;
	double PulseStart = 0;
	float PulseDegrees = 0.f;
	float PulseDuration = 0.f;
	float PulseFrom = 0.f;
	float AttackFOV = 0.f;
	bool bAimHeld = false;
	bool bSprintHeld = false;
	bool bBlockHeld = false;

	void Look(const FInputActionValue& Value, bool bStick);

	UPROPERTY()
	TObjectPtr<UInputMappingContext> CombatContext;

	UPROPERTY()
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY()
	TObjectPtr<UInputAction> MouseLook;

	UPROPERTY()
	TObjectPtr<UInputAction> StickLook;

	UPROPERTY()
	TMap<TObjectPtr<UInputAction>, FGameplayTag> CombatActions;

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> ActiveInput;
};
