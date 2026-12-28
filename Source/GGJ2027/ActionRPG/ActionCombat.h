#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "ActionCombat.generated.h"

class AActionRPGPawn;
class AActionTrainingTarget;

USTRUCT(BlueprintType)
struct FActionCombatRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 Startup = 0;
	UPROPERTY(EditAnywhere) int32 Active = 0;
	UPROPERTY(EditAnywhere) int32 Hitstop = 0;
	UPROPERTY(EditAnywhere) int32 Cancel = 0;
	UPROPERTY(EditAnywhere) int32 Recovery = 0;
	UPROPERTY(EditAnywhere) int32 Total = 0;
	UPROPERTY(EditAnywhere) int32 EarlyDefense = 0;
	UPROPERTY(EditAnywhere) int32 SecondActive = 0;
	UPROPERTY(EditAnywhere) FName NextLight;
	UPROPERTY(EditAnywhere) float Advance = 0;
	UPROPERTY(EditAnywhere) float Reach = 0;
	UPROPERTY(EditAnywhere) float HalfAngle = 60;
	UPROPERTY(EditAnywhere) float Push = 0;
	UPROPERTY(EditAnywhere) int32 Stun = 0;
	UPROPERTY(EditAnywhere) float Shake = 1;
	UPROPERTY(EditAnywhere) bool bShield = false;
};

UENUM(BlueprintType)
enum class ECombatPhase : uint8 { Idle, Startup, Active, Hitstop, Recovery, Guard, Stagger, GuardBreak, Parry };

UCLASS()
class UActionMeleeAbility : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UActionMeleeAbility();
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		const FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
		const FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled) override;
	void Finish();
};

UCLASS()
class UActionCombat : public UActorComponent
{
	GENERATED_BODY()
public:
	UPROPERTY(EditDefaultsOnly, Category="Combat") TObjectPtr<UDataTable> Frames;
	UPROPERTY(BlueprintReadOnly, Category="Combat") FName Move;
	UPROPERTY(BlueprintReadOnly, Category="Combat") ECombatPhase Phase = ECombatPhase::Idle;
	UPROPERTY(BlueprintReadOnly, Category="Combat") int32 Frame = 0;
	UPROPERTY(BlueprintReadOnly, Category="Combat") bool bCancelOpen = false;
	UPROPERTY(BlueprintReadOnly, Category="Combat") int32 ConfirmedHits = 0;
	UPROPERTY(BlueprintReadOnly, Category="Combat") int32 ParryFrames = 0;
	UPROPERTY(BlueprintReadOnly, Category="Combat") int32 StopFrames = 0;
	UPROPERTY(BlueprintReadOnly, Category="Combat") FName LastDefense;

	void Initialize(AActionRPGPawn* InPawn);
	void ResetCombat();
	void Input(FGameplayTag Tag, bool bPressed);
	void Advance(float Dt);
	void ReceiveStrike(AActionTrainingTarget* Source, bool bUnblockable);
	bool LocksMovement() const;
	bool ShowsShield() const;
	FTransform WarpTarget(float Dt) const;
	void Pose(FVector& Left, FVector& Right) const;
	FVector Facing;

private:
	friend class UActionMeleeAbility;
	void Step();
	void ResolveInput();
	void Start(FName ID);
	void Stop();
	void BeginMove(UActionMeleeAbility* Ability);
	void EndMove();
	void Strike();
	void SetGuard(bool bEnabled);
	void Impact(AActionTrainingTarget* Target, int32 FramesToStop, float Strength);
	const FActionCombatRow* Row(FName ID) const;

	UPROPERTY(Transient) TObjectPtr<AActionRPGPawn> Pawn;
	UPROPERTY(Transient) TObjectPtr<UActionMeleeAbility> Running;
	FGameplayAbilitySpecHandle AbilityHandle;
	FName Requested;
	FActionCombatRow Data;
	TSet<TWeakObjectPtr<AActionTrainingTarget>> Victims;
	TWeakObjectPtr<AActionTrainingTarget> Focus;
	FVector Origin;
	double Remainder = 0;
	double LastGuardPress = -10;
	double HeavyStart = -1;
	int32 Stagger = 0;
	bool bDoubleTap = false;
	bool bGuarding = false;
	bool bBroken = false;
	bool bDelayed = false;
	bool bCounterHeavy = false;
	bool bHeavyHeld = false;
};

UCLASS()
class AActionTrainingTarget : public AActor
{
	GENERATED_BODY()
public:
	AActionTrainingTarget();
	virtual void Tick(float Dt) override;
	void SetFrozen(bool bFreeze);
	UPROPERTY(BlueprintReadOnly, Category="Combat") bool bFrozen = false;
	void React(FVector Direction, float Push, int32 StunFrames, bool bBreak);
	UPROPERTY(BlueprintReadOnly, Category="Combat") float StunTime = 0;
	UPROPERTY(BlueprintReadOnly, Category="Combat") float Windup = 0;
	UPROPERTY(BlueprintReadOnly, Category="Combat") bool bRed = false;
	UPROPERTY(BlueprintReadOnly, Category="Combat") bool bGuard = false;
	UPROPERTY(BlueprintReadOnly, Category="Combat") int32 Breaks = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat") bool bAutoAttack = true;
private:
	UPROPERTY() TObjectPtr<class UMaterialInterface> FrostMaterial;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<class UTextRenderComponent> Signal;
	FVector Knockback;
	float Cooldown = 1.5f;
	int32 Attacks = 0;
};
