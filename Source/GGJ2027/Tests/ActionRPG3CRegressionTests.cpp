// Copyright Epic Games, Inc. All Rights Reserved.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "GameplayTagsManager.h"
#include "Core/CameraAsset.h"
#include "Core/CameraRigAsset.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "NiagaraSystem.h"
#include "Chooser.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "PoseSearch/PoseSearchSchema.h"
#include "ActionRPG/ActionCameraDirector.h"
#include "ActionRPG/ActionCombat.h"
#include "ActionRPG/ActionLocomotion.h"
#include "ActionRPG/ActionRPGGameMode.h"
#include "ActionRPG/ActionRPGPawn.h"
#include "ActionRPG/CombatInputBufferComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace ActionRPGTestHelpers
{
	static TArray<FString> ParseCsvLine(const FString& Line)
	{
		TArray<FString> Fields;
		FString Current;
		bool bInQuotes = false;
		for (int32 Index = 0; Index < Line.Len(); ++Index)
		{
			const TCHAR Ch = Line[Index];
			if (Ch == TEXT('"'))
			{
				if (bInQuotes && Index + 1 < Line.Len() && Line[Index + 1] == TEXT('"'))
				{
					Current.AppendChar(TEXT('"'));
					++Index;
				}
				else
				{
					bInQuotes = !bInQuotes;
				}
			}
			else if (Ch == TEXT(',') && !bInQuotes)
			{
				Fields.Add(Current);
				Current.Reset();
			}
			else if (Ch != TEXT('\r'))
			{
				Current.AppendChar(Ch);
			}
		}
		Fields.Add(Current);
		return Fields;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FActionRPGAssetsAndConfigIntegrityTest,
	"GGJ2027.ActionRPG.AssetsAndConfigIntegrity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FActionRPGAssetsAndConfigIntegrityTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("L_ActionRPG_Arena map package exists"),
		FPackageName::DoesPackageExist(TEXT("/Game/ActionRPG/Maps/L_ActionRPG_Arena")));

	UCameraAsset* CameraAsset = LoadObject<UCameraAsset>(nullptr, TEXT("/Game/ActionRPG/Camera/CA_Hero"));
	TestNotNull(TEXT("CA_Hero loaded"), CameraAsset);
	if (CameraAsset)
	{
		UActionCameraDirector* Director = Cast<UActionCameraDirector>(CameraAsset->GetCameraDirector());
		TestNotNull(TEXT("CA_Hero uses UActionCameraDirector"), Director);
		if (Director)
		{
			for (EActionCameraState State : {
				EActionCameraState::Explore,
				EActionCameraState::Sprint,
				EActionCameraState::Combat,
				EActionCameraState::SoftLock,
				EActionCameraState::AimAxe })
			{
				const UCameraRigAsset* Rig = Director->Rigs.FindRef(State);
				const FString StateName = StaticEnum<EActionCameraState>()->GetNameStringByValue(static_cast<int64>(State));
				TestNotNull(*FString::Printf(TEXT("Camera rig present for %s"), *StateName), Rig);
			}
		}
	}

	TestNotNull(TEXT("DT_Melee loaded"), LoadObject<UDataTable>(nullptr, TEXT("/Game/ActionRPG/Combat/DT_Melee")));
	TestNotNull(TEXT("NS_FrostTrail loaded"), LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/ActionRPG/Combat/NS_FrostTrail")));
	TestNotNull(TEXT("CHT_Stance loaded"), LoadObject<UChooserTable>(nullptr, TEXT("/Game/ActionRPG/Locomotion/CHT_Stance")));
	TestNotNull(TEXT("PSD_Ground loaded"), LoadObject<UPoseSearchDatabase>(nullptr, TEXT("/Game/ActionRPG/Locomotion/PSD_Ground")));
	TestNotNull(TEXT("PSS_Ground loaded"), LoadObject<UPoseSearchSchema>(nullptr, TEXT("/Game/ActionRPG/Locomotion/PSS_Ground")));
	TestNotNull(TEXT("Pose_Axe loaded"), LoadObject<UActionPoseProfile>(nullptr, TEXT("/Game/ActionRPG/Locomotion/Pose_Axe")));
	TestNotNull(TEXT("Pose_Bare loaded"), LoadObject<UActionPoseProfile>(nullptr, TEXT("/Game/ActionRPG/Locomotion/Pose_Bare")));
	TestNotNull(TEXT("Pose_Shield loaded"), LoadObject<UActionPoseProfile>(nullptr, TEXT("/Game/ActionRPG/Locomotion/Pose_Shield")));
	TestNotNull(TEXT("IMC_Combat loaded"), LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/ActionRPG/Input/IMC_Combat")));

	for (const TCHAR* ActionName : {
		TEXT("Move"), TEXT("Look"), TEXT("LookStick"),
		TEXT("LightAttack"), TEXT("HeavyAttack"), TEXT("Block"),
		TEXT("Aim"), TEXT("AxeRecall"), TEXT("Evade"),
		TEXT("Sprint"), TEXT("QuickTurn180"), TEXT("ToggleWeapon") })
	{
		const FString Path = FString::Printf(TEXT("/Game/ActionRPG/Input/IA_%s"), ActionName);
		TestNotNull(*FString::Printf(TEXT("InputAction IA_%s loaded"), ActionName),
			LoadObject<UInputAction>(nullptr, *Path));
	}

	const AActionRPGPawn* PawnCDO = GetDefault<AActionRPGPawn>();
	TestNotNull(TEXT("AActionRPGPawn CDO exists"), PawnCDO);
	if (PawnCDO)
	{
		TestNotNull(TEXT("Pawn CDO Mover"), PawnCDO->Mover.Get());
		TestNotNull(TEXT("Pawn CDO AbilitySystem"), PawnCDO->AbilitySystem.Get());
		TestNotNull(TEXT("Pawn CDO CombatInputBuffer"), PawnCDO->CombatInputBuffer.Get());
		TestNotNull(TEXT("Pawn CDO Combat"), PawnCDO->Combat.Get());
		TestNotNull(TEXT("Pawn CDO Hero mesh"), PawnCDO->Hero.Get());
		TestNotNull(TEXT("Pawn CDO HeroCamera"), PawnCDO->HeroCamera.Get());
		TestNotNull(TEXT("Pawn CDO HitShake class"), PawnCDO->HitShake.Get());
	}

	const AActionRPGGameMode* GameModeCDO = GetDefault<AActionRPGGameMode>();
	TestNotNull(TEXT("AActionRPGGameMode CDO exists"), GameModeCDO);
	if (GameModeCDO)
	{
		TestEqual(TEXT("GameMode DefaultPawnClass"), GameModeCDO->DefaultPawnClass.Get(), AActionRPGPawn::StaticClass());
		TestEqual(TEXT("GameMode HUDClass"), GameModeCDO->HUDClass.Get(), AActionAimHUD::StaticClass());
	}

	const FString LookPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Tools/AgentLook.json"));
	FString LookJson;
	TestTrue(TEXT("Tools/AgentLook.json readable"), FFileHelper::LoadFileToString(LookJson, *LookPath));
	TestTrue(TEXT("AgentLook uses engine capture"), LookJson.Contains(TEXT("\"capture\": \"engine\"")));
	TestTrue(TEXT("AgentLook disables exit"), LookJson.Contains(TEXT("\"exit\": false")));
	TestTrue(TEXT("AgentLook includes OTS view"), LookJson.Contains(TEXT("Arena_OTS_OverShoulder")));
	TestTrue(TEXT("AgentLook includes SideProfile view"), LookJson.Contains(TEXT("Arena_SideProfile")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FActionRPGFrameDataAlignmentTest,
	"GGJ2027.ActionRPG.FrameDataAlignment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FActionRPGFrameDataAlignmentTest::RunTest(const FString& Parameters)
{
	UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/ActionRPG/Combat/DT_Melee"));
	TestNotNull(TEXT("DT_Melee loaded"), Table);
	if (!Table)
	{
		return false;
	}

	const FString CsvPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Docs/Reference/GoW_3C/03_Combat_FrameData.csv"));
	TArray<FString> Lines;
	TestTrue(TEXT("03_Combat_FrameData.csv loaded"), FFileHelper::LoadFileToStringArray(Lines, *CsvPath));
	if (Lines.Num() < 2)
	{
		return false;
	}

	FString HeaderLine = Lines[0];
	if (HeaderLine.StartsWith(TEXT("\xFEFF")))
	{
		HeaderLine.RightChopInline(1);
	}
	const TArray<FString> Headers = ActionRPGTestHelpers::ParseCsvLine(HeaderLine);
	const int32 MoveIdx = Headers.Find(TEXT("MoveID"));
	const int32 StartupIdx = Headers.Find(TEXT("Startup_60f"));
	const int32 ActiveIdx = Headers.Find(TEXT("Active_60f"));
	const int32 HitstopIdx = Headers.Find(TEXT("Hitstop_60f"));
	const int32 CancelIdx = Headers.Find(TEXT("CancelWindow_Start_60f"));
	const int32 RecoveryIdx = Headers.Find(TEXT("Recovery_60f"));
	const int32 TotalIdx = Headers.Find(TEXT("Total_Actionable_60f"));
	TestTrue(TEXT("CSV columns resolved"),
		MoveIdx >= 0 && StartupIdx >= 0 && ActiveIdx >= 0 && HitstopIdx >= 0 &&
		CancelIdx >= 0 && RecoveryIdx >= 0 && TotalIdx >= 0);

	TMap<FName, TArray<int32>> ReferenceMoves;
	for (int32 LineIndex = 1; LineIndex < Lines.Num(); ++LineIndex)
	{
		if (Lines[LineIndex].TrimStartAndEnd().IsEmpty())
		{
			continue;
		}
		const TArray<FString> Cols = ActionRPGTestHelpers::ParseCsvLine(Lines[LineIndex]);
		if (Cols.Num() <= TotalIdx)
		{
			continue;
		}
		ReferenceMoves.Add(FName(*Cols[MoveIdx]), {
			FCString::Atoi(*Cols[StartupIdx]),
			FCString::Atoi(*Cols[ActiveIdx]),
			FCString::Atoi(*Cols[HitstopIdx]),
			FCString::Atoi(*Cols[CancelIdx]),
			FCString::Atoi(*Cols[RecoveryIdx]),
			FCString::Atoi(*Cols[TotalIdx])
		});
	}

	const TArray<FName> AlignedMoves = {
		TEXT("M01"), TEXT("M02"), TEXT("M03"), TEXT("M04"), TEXT("M05"), TEXT("M06"),
		TEXT("M13"), TEXT("M14"), TEXT("M15"), TEXT("M16"), TEXT("M17"), TEXT("M18"), TEXT("M19")
	};
	for (const FName MoveID : AlignedMoves)
	{
		const FActionCombatRow* Row = Table->FindRow<FActionCombatRow>(MoveID, TEXT("FrameDataAlignment"));
		const TArray<int32>* Ref = ReferenceMoves.Find(MoveID);
		TestNotNull(*FString::Printf(TEXT("DT_Melee has row %s"), *MoveID.ToString()), Row);
		TestNotNull(*FString::Printf(TEXT("Reference CSV has row %s"), *MoveID.ToString()), Ref);
		if (Row && Ref)
		{
			TestEqual(*FString::Printf(TEXT("%s Startup_60f"), *MoveID.ToString()), Row->Startup, (*Ref)[0]);
			TestEqual(*FString::Printf(TEXT("%s Active_60f"), *MoveID.ToString()), Row->Active, (*Ref)[1]);
			TestEqual(*FString::Printf(TEXT("%s Hitstop_60f"), *MoveID.ToString()), Row->Hitstop, (*Ref)[2]);
			TestEqual(*FString::Printf(TEXT("%s Cancel_60f"), *MoveID.ToString()), Row->Cancel, (*Ref)[3]);
			TestEqual(*FString::Printf(TEXT("%s Recovery_60f"), *MoveID.ToString()), Row->Recovery, (*Ref)[4]);
			TestEqual(*FString::Printf(TEXT("%s Total_60f"), *MoveID.ToString()), Row->Total, (*Ref)[5]);
			TestTrue(*FString::Printf(TEXT("%s Cancel < Total"), *MoveID.ToString()), Row->Cancel < Row->Total);
		}
	}

	for (const FName SubMove : { TEXT("M17B"), TEXT("M17C"), TEXT("M17D"), TEXT("M19Strike"), TEXT("M19Back") })
	{
		const FActionCombatRow* Row = Table->FindRow<FActionCombatRow>(SubMove, TEXT("SubMoveCheck"));
		TestNotNull(*FString::Printf(TEXT("DT_Melee has submove %s"), *SubMove.ToString()), Row);
		if (Row)
		{
			TestTrue(*FString::Printf(TEXT("%s Cancel < Total"), *SubMove.ToString()), Row->Cancel < Row->Total);
			TestTrue(*FString::Printf(TEXT("%s Active > 0"), *SubMove.ToString()), Row->Active > 0);
		}
	}

	auto VerifyLink = [&](FName From, FName ExpectedNext)
	{
		const FActionCombatRow* Row = Table->FindRow<FActionCombatRow>(From, TEXT("ComboLinkCheck"));
		TestNotNull(*FString::Printf(TEXT("Combo row %s exists"), *From.ToString()), Row);
		if (Row)
		{
			TestEqual(*FString::Printf(TEXT("%s NextLight"), *From.ToString()), Row->NextLight, ExpectedNext);
		}
	};
	VerifyLink(TEXT("M01"), TEXT("M02"));
	VerifyLink(TEXT("M02"), TEXT("M03"));
	VerifyLink(TEXT("M03"), TEXT("M04"));
	VerifyLink(TEXT("M04"), NAME_None);
	VerifyLink(TEXT("M06"), TEXT("M02"));
	VerifyLink(TEXT("M17"), TEXT("M17B"));
	VerifyLink(TEXT("M17B"), TEXT("M17C"));
	VerifyLink(TEXT("M17C"), TEXT("M17D"));
	VerifyLink(TEXT("M17D"), NAME_None);

	if (const FActionCombatRow* M06 = Table->FindRow<FActionCombatRow>(TEXT("M06"), TEXT("SecondActive")))
	{
		TestEqual(TEXT("M06 SecondActive frame"), M06->SecondActive, 50);
	}
	if (const FActionCombatRow* M18 = Table->FindRow<FActionCombatRow>(TEXT("M18"), TEXT("SecondActive")))
	{
		TestEqual(TEXT("M18 SecondActive frame"), M18->SecondActive, 105);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FActionRPGInputBufferAndStateTagsTest,
	"GGJ2027.ActionRPG.InputBufferAndStateTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FActionRPGInputBufferAndStateTagsTest::RunTest(const FString& Parameters)
{
	const UGameplayTagsManager& Tags = UGameplayTagsManager::Get();
	for (const TCHAR* TagName : {
		TEXT("Input.Combat.LightAttack"),
		TEXT("Input.Combat.HeavyAttack"),
		TEXT("Input.Combat.Block"),
		TEXT("Input.Combat.Aim"),
		TEXT("Input.Combat.AxeRecall"),
		TEXT("Input.Combat.ToggleWeapon"),
		TEXT("Input.Movement.Evade"),
		TEXT("Input.Movement.Sprint"),
		TEXT("Input.Movement.QuickTurn180"),
		TEXT("State.Weapon.AxeInHand"),
		TEXT("State.Weapon.AxeHolstered"),
		TEXT("State.Weapon.AxeThrown"),
		TEXT("State.Combat.Blocking"),
		TEXT("State.Combat.Attacking"),
		TEXT("State.Combat.GuardBroken"),
		TEXT("State.Action.Evading.Step"),
		TEXT("State.Action.Evading.Roll") })
	{
		const FGameplayTag Tag = Tags.RequestGameplayTag(FName(TagName), false);
		TestTrue(*FString::Printf(TEXT("Native GameplayTag registered: %s"), TagName), Tag.IsValid());
	}

	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::None, false);
	TestNotNull(TEXT("Transient test world created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	TestWorld->TimeSeconds = 10.0;
	AActor* Host = TestWorld->SpawnActor<AActor>();
	TestNotNull(TEXT("Transient host actor spawned"), Host);
	if (Host)
	{
		UCombatInputBufferComponent* Buffer = NewObject<UCombatInputBufferComponent>(Host);
		Buffer->RegisterComponent();

		const FGameplayTag LightTag = ActionRPGInput::LightAttack;
		const FGameplayTag HeavyTag = ActionRPGInput::HeavyAttack;
		const FGameplayTag EvadeTag = ActionRPGInput::Evade;

		TestFalse(TEXT("Buffer starts empty"), Buffer->PeekInput().IsValid());

		Buffer->BufferInput(LightTag);
		TestEqual(TEXT("Buffer stores LightAttack"), Buffer->PeekInput(), LightTag);

		// Single-slot buffer must overwrite previous input cleanly.
		Buffer->BufferInput(EvadeTag);
		TestEqual(TEXT("Single-slot overwrite keeps Evade"), Buffer->PeekInput(), EvadeTag);

		TestFalse(TEXT("ConsumeInput rejects mismatched tag"), Buffer->ConsumeInput(LightTag));
		TestEqual(TEXT("Buffer unchanged after failed consume"), Buffer->PeekInput(), EvadeTag);
		TestTrue(TEXT("ConsumeInput accepts matching tag"), Buffer->ConsumeInput(EvadeTag));
		TestFalse(TEXT("Buffer empty after consume"), Buffer->PeekInput().IsValid());

		// Verify 200ms expiry boundary.
		Buffer->BufferInput(HeavyTag);
		TestWorld->TimeSeconds = 10.19;
		TestEqual(TEXT("Buffer still valid at 190ms"), Buffer->PeekInput(), HeavyTag);
		TestWorld->TimeSeconds = 10.21;
		TestFalse(TEXT("Buffer expires after 200ms"), Buffer->PeekInput().IsValid());

		Buffer->UnregisterComponent();
	}

	TestWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
