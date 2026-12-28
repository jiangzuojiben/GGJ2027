#include "ActionRPG/ActionRPGPawn.h"
#include "ActionRPG/ActionCombat.h"
#include "ActionRPG/LeviathanAxeActor.h"
#include "ActionRPG/CombatInputBufferComponent.h"
#include "AbilitySystemComponent.h"
#include "ActionRPG/ActionHitShake.h"
#include "Core/CameraAsset.h"
#include "GameFramework/GameplayCameraComponent.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Chooser.h"
#include "ChooserFunctionLibrary.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"
#include "Materials/MaterialInterface.h"
#include "MoverDataModelTypes.h"
#include "NativeGameplayTags.h"
#include "UObject/ConstructorHelpers.h"

namespace ActionRPGInput
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(AxeInHand, "State.Weapon.AxeInHand");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Holstered, "State.Weapon.AxeHolstered");
	UE_DEFINE_GAMEPLAY_TAG(Thrown, "State.Weapon.AxeThrown");
	UE_DEFINE_GAMEPLAY_TAG(Blocking, "State.Combat.Blocking");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Stepping, "State.Action.Evading.Step");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Rolling, "State.Action.Evading.Roll");
	UE_DEFINE_GAMEPLAY_TAG(LightAttack, "Input.Combat.LightAttack");
	UE_DEFINE_GAMEPLAY_TAG(HeavyAttack, "Input.Combat.HeavyAttack");
	UE_DEFINE_GAMEPLAY_TAG(Block, "Input.Combat.Block");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Aim, "Input.Combat.Aim");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(AxeRecall, "Input.Combat.AxeRecall");
	UE_DEFINE_GAMEPLAY_TAG(Evade, "Input.Movement.Evade");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(Sprint, "Input.Movement.Sprint");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(QuickTurn180, "Input.Movement.QuickTurn180");
	UE_DEFINE_GAMEPLAY_TAG_STATIC(ToggleWeapon, "Input.Combat.ToggleWeapon");
}

AActionRPGPawn::AActionRPGPawn()
{
	SetReplicatingMovement(false);

	auto* Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(40.f, 90.f);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	SetRootComponent(Capsule);

	Mover = CreateDefaultSubobject<UCharacterMoverComponent>(TEXT("Mover"));
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	CombatInputBuffer = CreateDefaultSubobject<UCombatInputBufferComponent>(TEXT("CombatInputBuffer"));

	Combat = CreateDefaultSubobject<UActionCombat>(TEXT("Combat"));
	const TCHAR* FramePath = TEXT("/Game/ActionRPG/Combat/DT_Melee");
	if (FPackageName::DoesPackageExist(FramePath)) Combat->Frames = LoadObject<UDataTable>(nullptr, FramePath);

	Hero = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Hero"));
	Hero->SetupAttachment(Capsule);
	Hero->SetEnableAnimation(false);
	Hero->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hero->SetRelativeLocationAndRotation(FVector(0, 0, -90), FRotator(0, -90, 0));
	const TCHAR* HeroPath = TEXT("/Game/ActionRPG/Assets/GoW/Hero/SK_Hero");
	const bool bImported = FPackageName::DoesPackageExist(HeroPath) && FPackageName::DoesPackageExist(TEXT("/Game/ActionRPG/Locomotion/Imported/CHT_Stance"));
	Hero->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, bImported ? HeroPath :
		TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP")));
	Shield = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Shield"));
	Shield->SetupAttachment(Hero, bImported ? TEXT("ShieldSocket") : TEXT("lowerarm_l"));
	Shield->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (bImported)
	{
		Shield->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ActionRPG/Assets/GoW/Shield/SK_Shield")));
	}
	else
	{
		// Training props use absolute rotation so that a reference-pose wrist cannot invert the grip.
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> Accent(TEXT("/Game/Core/Materials/MI_Grid_Accent_Interactive"));
		auto* Guard = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PracticeGuard"));
		Guard->SetupAttachment(Shield);
		Guard->SetStaticMesh(Cylinder.Object);
		Guard->SetMaterial(0, Accent.Object);
		Guard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Guard->SetRelativeScale3D(FVector(.68,.68,.04));
		Shield->SetUsingAbsoluteRotation(true);
	}

	PrimaryActorTick.bCanEverTick = true;
	HeroCamera = CreateDefaultSubobject<UGameplayCameraComponent>(TEXT("HeroCamera"));
	HeroCamera->SetupAttachment(Capsule);
	HeroCamera->SetRelativeLocation(FVector(0, 0, -Capsule->GetUnscaledCapsuleHalfHeight()));
	static ConstructorHelpers::FObjectFinder<UCameraAsset> Camera(TEXT("/Game/ActionRPG/Camera/CA_Hero"));
	HeroCamera->CameraReference.SetCameraAsset(Camera.Object);
	HitShake = UActionHitShake::StaticClass();

	static ConstructorHelpers::FObjectFinder<UInputMappingContext> Context(TEXT("/Game/ActionRPG/Input/IMC_Combat"));
	CombatContext = Context.Object;
	auto FindAction = [](const TCHAR* Name)
	{
		return ConstructorHelpers::FObjectFinder<UInputAction>(
			*FString::Printf(TEXT("/Game/ActionRPG/Input/IA_%s"), Name)).Object.Get();
	};
	MoveAction = FindAction(TEXT("Move"));
	MouseLook = FindAction(TEXT("Look"));
	StickLook = FindAction(TEXT("LookStick"));
	CombatActions.Add(FindAction(TEXT("LightAttack")), ActionRPGInput::LightAttack);
	CombatActions.Add(FindAction(TEXT("HeavyAttack")), ActionRPGInput::HeavyAttack);
	CombatActions.Add(FindAction(TEXT("Block")), ActionRPGInput::Block);
	CombatActions.Add(FindAction(TEXT("Aim")), ActionRPGInput::Aim);
	CombatActions.Add(FindAction(TEXT("AxeRecall")), ActionRPGInput::AxeRecall);
	CombatActions.Add(FindAction(TEXT("Evade")), ActionRPGInput::Evade);
	CombatActions.Add(FindAction(TEXT("Sprint")), ActionRPGInput::Sprint);
	CombatActions.Add(FindAction(TEXT("QuickTurn180")), ActionRPGInput::QuickTurn180);
	CombatActions.Add(FindAction(TEXT("ToggleWeapon")), ActionRPGInput::ToggleWeapon);
}

UAbilitySystemComponent* AActionRPGPawn::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void AActionRPGPawn::BeginPlay()
{
	AbilitySystem->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
	Mover->SetPrimaryVisualComponent(Hero);
	Combat->Initialize(this);
	const TCHAR* Table = Shield->GetSkeletalMeshAsset() ? TEXT("/Game/ActionRPG/Locomotion/Imported/CHT_Stance") :
		TEXT("/Game/ActionRPG/Locomotion/CHT_Stance");
	if (FPackageName::DoesPackageExist(Table)) StanceChooser = LoadObject<UChooserTable>(nullptr, Table);
	AbilitySystem->AddLooseGameplayTag(ActionRPGInput::AxeInHand);
	FActorSpawnParameters Params;
	Params.Owner = this;
	Axe = GetWorld()->SpawnActor<ALeviathanAxeActor>(GetActorLocation(), GetActorRotation(), Params);
	UpdateStance();
	StartAnimation();
}

void AActionRPGPawn::NotifyControllerChanged()
{
	AbilitySystem->RefreshAbilityActorInfo();
	Super::NotifyControllerChanged();
}

void AActionRPGPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	auto* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	auto* PC = CastChecked<APlayerController>(GetController());
	ActiveInput = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (ActiveInput.IsValid())
	{
		ActiveInput->AddMappingContext(CombatContext, 0);
	}

	PlayerInputComponent->BindKey(EKeys::Gamepad_RightThumbstick, IE_Pressed, this, &ThisClass::ToggleSoftLock);
	PlayerInputComponent->BindKey(EKeys::MiddleMouseButton, IE_Pressed, this, &ThisClass::ToggleSoftLock);
	Input->BindActionValue(MoveAction);
	Input->BindAction(MouseLook, ETriggerEvent::Triggered, this, &ThisClass::Look, false);
	Input->BindAction(StickLook, ETriggerEvent::Triggered, this, &ThisClass::Look, true);
	for (const auto& Pair : CombatActions)
	{
		Input->BindAction(Pair.Key, ETriggerEvent::Started, this, &ThisClass::CameraInput, Pair.Value, true);
		Input->BindAction(Pair.Key, ETriggerEvent::Completed, this, &ThisClass::CameraInput, Pair.Value, false);
		Input->BindAction(Pair.Key, ETriggerEvent::Canceled, this, &ThisClass::CameraInput, Pair.Value, false);
	}
}

void AActionRPGPawn::DestroyPlayerInputComponent()
{
	if (ActiveInput.IsValid())
	{
		ActiveInput->RemoveMappingContext(CombatContext);
		ActiveInput.Reset();
	}
	Combat->ResetCombat();
	bAimHeld = bBlockHeld = bSprintHeld = false;
	if (IsValid(Axe)) Axe->SetAim(false);
	FinishEvade();
	bFinishTurn = false;
	EndQuickTurn();
	CombatInputBuffer->ClearInput();
	Super::DestroyPlayerInputComponent();
}

void AActionRPGPawn::Look(const FInputActionValue& Value, bool bStick)
{
	const FVector2D Delta = Value.Get<FVector2D>() * (bStick ? 150.f * GetWorld()->GetDeltaSeconds() : 0.2f);
	if (TurnStart >= 0 || Delta.IsNearlyZero()) return;
	RecenterUntil = 0;
	AssistAfter = GetWorld()->GetTimeSeconds() + .35;
	AddControllerYawInput(Delta.X);
	AddControllerPitchInput(Delta.Y);
}

void AActionRPGPawn::CameraInput(FGameplayTag Tag, bool bPressed)
{
	if (Tag == ActionRPGInput::Aim)
	{
		bAimHeld = bPressed;
		if (Axe) Axe->SetAim(bPressed);
	}
	if (Axe && bPressed && Tag == ActionRPGInput::AxeRecall)
	{
		Axe->RequestRecall();
		return;
	}
	if (Axe && bAimHeld && bPressed && (Tag == ActionRPGInput::LightAttack || Tag == ActionRPGInput::HeavyAttack))
	{
		Axe->RequestThrow(Tag == ActionRPGInput::HeavyAttack);
		return;
	}
	// Route before buffering so a cancelled throw cannot leak into a melee attack.
	if (bPressed) CombatInputBuffer->BufferInput(Tag);
	if (Tag == ActionRPGInput::Sprint) bSprintHeld = bPressed;
	Combat->Input(Tag, bPressed);
	if (!bPressed || Combat->LocksMovement()) return;
	if (Tag == ActionRPGInput::ToggleWeapon && !AbilitySystem->HasMatchingGameplayTag(ActionRPGInput::Thrown))
	{
		SetAxeInHand(!bAxeEquipped);
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Tag == ActionRPGInput::QuickTurn180 && TurnStart < 0 && Evade == EActionEvade::None)
	{
		TurnStart = Now;
		TurnYaw = GetControlRotation().Yaw;
		TurnActorYaw = GetActorRotation().Yaw;
		SoftLockTarget.Reset();
		RecenterUntil = 0;
		AssistAfter = Now + .5;
	}
}

void AActionRPGPawn::EndQuickTurn()
{
	TurnStart = -1;
}

void AActionRPGPawn::SetAxeInHand(bool bEquipped)
{
	using namespace ActionRPGInput;
	if (bEquipped == bAxeEquipped || AbilitySystem->HasMatchingGameplayTag(Thrown)) return;
	AbilitySystem->RemoveLooseGameplayTag(bAxeEquipped ? AxeInHand : Holstered);
	bAxeEquipped = bEquipped;
	if (Axe) Axe->SetAim(bAimHeld);
	AbilitySystem->AddLooseGameplayTag(bAxeEquipped ? AxeInHand : Holstered);
	UpdateStance();
}

void AActionRPGPawn::SetThrown(bool bThrown)
{
	using namespace ActionRPGInput;
	AbilitySystem->RemoveLooseGameplayTag(bThrown ? AxeInHand : Thrown);
	AbilitySystem->AddLooseGameplayTag(bThrown ? Thrown : AxeInHand);
	UpdateStance();
}

void AActionRPGPawn::UpdateStance()
{
	using namespace ActionRPGInput;
	const bool bArmed = AbilitySystem->HasMatchingGameplayTag(AxeInHand) &&
		!AbilitySystem->HasMatchingGameplayTag(Thrown) && !AbilitySystem->HasMatchingGameplayTag(Holstered);
	const bool bGuard = (Combat->ShowsShield() || AbilitySystem->HasMatchingGameplayTag(Blocking)) && Evade == EActionEvade::None;
	const FGameplayTag Selected = bGuard ? Blocking : bArmed ? AxeInHand : Holstered;
	if (!Shield->GetSkeletalMeshAsset())
	{
		Shield->SetWorldRotation(FRotator(90, GetActorRotation().Yaw, 0));
	}
	if (Axe) Axe->SetActorHiddenInGame(!bAxeEquipped);
	Shield->SetVisibility(bGuard, true);
	if (StanceTags.HasTagExact(Selected)) return;
	StanceTags = FGameplayTagContainer(Selected);
	Profile = StanceChooser ? Cast<UActionPoseProfile>(UChooserFunctionLibrary::EvaluateChooser(this, StanceChooser, UActionPoseProfile::StaticClass())) : nullptr;
	Stance = Profile ? Profile->Stance : bGuard ? EActionStance::Shield : bArmed ? EActionStance::Axe : EActionStance::Bare;
}

FVector AActionRPGPawn::ReadIntent() const
{
	const auto* Input = Cast<UEnhancedInputComponent>(InputComponent);
	const FVector2D Axis = Input ? Input->GetBoundActionValue(MoveAction).Get<FVector2D>() : FVector2D::ZeroVector;
	if (Axis.SizeSquared() < .15 * .15) return FVector::ZeroVector;
	return FRotator(0, GetControlRotation().Yaw, 0).RotateVector(FVector(Axis.Y, Axis.X, 0)).GetClampedToMaxSize(1.);
}

void AActionRPGPawn::StartEvade(EActionEvade Stage, FVector Direction)
{
	if (Direction.IsNearlyZero())
	{
		Direction = Stage == EActionEvade::Roll ? EvadeDirection : -FRotator(0, GetControlRotation().Yaw, 0).Vector();
	}
	const bool bStep = Stage == EActionEvade::Step;
	AbilitySystem->AddLooseGameplayTag(bStep ? ActionRPGInput::Stepping : ActionRPGInput::Rolling);
	if (!bStep) AbilitySystem->RemoveLooseGameplayTag(ActionRPGInput::Stepping);
	Evade = Stage;
	EvadeDirection = Direction.GetSafeNormal2D();
	EvadeTime = 0;
	bRollQueued = false;
}

void AActionRPGPawn::FinishEvade()
{
	if (Evade != EActionEvade::None)
	{
		AbilitySystem->RemoveLooseGameplayTag(Evade == EActionEvade::Step ? ActionRPGInput::Stepping : ActionRPGInput::Rolling);
	}
	Evade = EActionEvade::None;
	bRollQueued = false;
	EvadeTime = 0;
}

void AActionRPGPawn::ProduceInput_Implementation(int32 DeltaMs, FMoverInputCmdContext& InputCmdResult)
{
	auto& Cmd = InputCmdResult.InputCollection.FindOrAddMutableDataByType<FCharacterDefaultInputs>();
	Cmd.ControlRotation = GetControlRotation();
	const FVector Forward = FRotator(0, Cmd.ControlRotation.Yaw, 0).Vector();
	const FVector Intent = ReadIntent();
	auto* Settings = Mover->FindSharedSettings_Mutable<UCommonLegacyMovementSettings>();
	if (!Settings) return;
	if (Combat->LocksMovement())
	{
		Settings->bUseAccelerationForVelocityMove = false;
		Cmd.SetMoveInput(EMoveInputType::Velocity, FVector::ZeroVector);
		Cmd.OrientationIntent = Combat->Facing;
		return;
	}

	if (Evade != EActionEvade::None)
	{
		if (!CastChecked<UCharacterMoverComponent>(Mover)->IsOnGround()) FinishEvade();
		else if (bRollQueued && EvadeTime >= .15) StartEvade(EActionEvade::Roll, RollDirection);
		else if (EvadeTime >= (Evade == EActionEvade::Step ? .32 : .70)) FinishEvade();
	}
	if (Evade != EActionEvade::None)
	{
		// Integrate the curve over the actual simulation interval. Walking still sweeps, slides and checks floors.
		const bool bStep = Evade == EActionEvade::Step;
		const double Duration = bStep ? .25 : .54;
		const double Dt = FMath::Max(DeltaMs * .001, .001);
		const double Fraction = FMath::SmoothStep(0., Duration, EvadeTime + Dt) - FMath::SmoothStep(0., Duration, EvadeTime);
		Settings->MaxSpeed = 1400;
		Settings->bUseAccelerationForVelocityMove = false;
		Cmd.SetMoveInput(EMoveInputType::Velocity, EvadeDirection * ((bStep ? 220. : 360.) * Fraction / Dt));
		Cmd.OrientationIntent = FVector::ZeroVector;
		EvadeTime += Dt;
		return;
	}

	const bool bAim = bAimHeld || CameraState == EActionCameraState::AimAxe;
	const bool bGuard = Stance == EActionStance::Shield;
	const bool bStrafe = bAim || bGuard || CameraState == EActionCameraState::Combat || SoftLockTarget.IsValid();
	const bool bTurning = TurnStart >= 0 || bFinishTurn;
	const bool bSprint = bSprintHeld && !bStrafe;
	const bool bWalk = !Intent.IsNearlyZero() && Intent.Size() < .45;
	const bool bRun = !bStrafe && Intent.Size() >= .95;
	const bool bBack = bStrafe && Intent.Dot(Forward) < -.25;
	struct FGait { float Speed, Accel, Brake, YawRate; };
	const FGait Gait = bGuard ? FGait{175,950,1500,540} : bAim ? FGait{160,900,1400,720} :
		bSprint ? FGait{700,1900,2200,260} : bWalk ? FGait{195,850,1200,360} :
		bRun ? FGait{540,1600,2000,420} : FGait{bBack ? 340.f : 440.f,1400,1800,480};
	Settings->MaxSpeed = Gait.Speed;
	Settings->Acceleration = Gait.Accel;
	Settings->Deceleration = Gait.Brake;
	Settings->TurningBoost = 1;
	Settings->GroundFriction = bSprint ? 2 : 4;
	Settings->BrakingFrictionFactor = 0;
	Settings->TurningRate = bTurning ? -1 : Gait.YawRate;
	const FVector Direction = Intent.GetSafeNormal();
	const bool bPlant = Mover->GetVelocity().GetSafeNormal2D().Dot(Direction) < -.75 && Mover->GetVelocity().Size2D() > 65;
	Cmd.SetMoveInput(EMoveInputType::DirectionalIntent, (bTurning || bPlant) ? FVector::ZeroVector : Direction);
	Cmd.OrientationIntent = bStrafe ? Forward : Direction;
	if (bTurning)
	{
		const double Alpha = bFinishTurn ? 1. : FMath::SmoothStep(0., .30, GetWorld()->GetTimeSeconds() - TurnStart);
		Cmd.OrientationIntent = FRotator(0, TurnActorYaw + 180. * Alpha, 0).Vector();
		bFinishTurn = false;
	}
}
