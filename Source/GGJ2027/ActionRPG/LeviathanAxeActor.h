#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameFramework/Actor.h"
#include "LeviathanAxeActor.generated.h"

class AActionRPGPawn;
class AActionTrainingTarget;
class UNiagaraComponent;

UENUM(BlueprintType)
enum class EAxeState : uint8 { InHand, Aiming, Flying, Embedded, Recalling };

UCLASS()
class GGJ2027_API ALeviathanAxeActor : public AActor
{
	GENERATED_BODY()
public:
	ALeviathanAxeActor();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(BlueprintReadOnly, Category="Axe") EAxeState State = EAxeState::InHand;
	UPROPERTY(BlueprintReadOnly, Category="Axe") bool bHeavy = false;
	UPROPERTY(BlueprintReadOnly, Category="Axe") float Windup = 0;
	UPROPERTY(BlueprintReadOnly, Category="Axe") float CatchWeight = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Axe") TObjectPtr<UNiagaraComponent> FrostTrail;

	void SetAim(bool bAim);
	void RequestThrow(bool bHeavyThrow);
	void RequestRecall();
	void Pose(FVector& RightHand) const;

private:
	friend class UAxeThrowAbility;
	friend class UAxeRecallAbility;
	bool CanThrow() const;
	void Release();
	void Embed(const FHitResult& Hit);
	void Recall();
	void Thaw();
	void Grip();
	FTransform HandTransform() const;

	UPROPERTY() TObjectPtr<AActionRPGPawn> Hero;
	TWeakObjectPtr<AActionTrainingTarget> FrozenTarget;
	FGameplayAbilitySpecHandle LightHandle, HeavyHandle, RecallHandle;
	FName Socket;
	FVector GripOffset = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FVector ReturnStart, ReturnControl;
	FQuat ReturnRotation;
	float Elapsed = 0;
	float Duration = 0;
};

UCLASS()
class UAxeThrowAbility : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UAxeThrowAbility();
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
};

UCLASS()
class UAxeRecallAbility : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UAxeRecallAbility();
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
};
