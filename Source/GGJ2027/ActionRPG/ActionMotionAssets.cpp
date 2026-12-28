#include "ActionRPG/ActionRPGPawn.h"

#if WITH_EDITOR
#include "Algo/BinarySearch.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Chooser.h"
#include "Engine/SkeletalMesh.h"
#include "GameplayTagColumn.h"
#include "HAL/IConsoleManager.h"
#include "ObjectChooser_Asset.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "PoseSearch/PoseSearchFeatureChannel_Pose.h"
#include "PoseSearch/PoseSearchFeatureChannel_Trajectory.h"
#include "PoseSearch/PoseSearchSchema.h"
#include "TwoBoneIK.h"
#include "UObject/SavePackage.h"

namespace ActionMotionAssets
{
	const TCHAR* HeroPath = TEXT("/Game/ActionRPG/Assets/GoW/Hero/SK_Hero");

	template<class T>
	T* Create(FString Name, UClass* Type = T::StaticClass())
	{
		const FString Path = FString(TEXT("/Game/ActionRPG/Locomotion/")) +
			(FPackageName::DoesPackageExist(HeroPath) ? TEXT("Imported/") : TEXT("")) + Name;
		if (FPackageName::DoesPackageExist(Path) || FindPackage(nullptr, *Path)) return nullptr;
		return NewObject<T>(CreatePackage(*Path), Type, *Name, RF_Public | RF_Standalone);
	}

	bool Save(UObject* Object)
	{
		FAssetRegistryModule::AssetCreated(Object);
		Object->MarkPackageDirty();
		UPackage* Package = Object->GetPackage();
		const FString Path = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Object, *Path, Args);
	}

	// Original fixture for the tutorial skeleton. Each stride has one world-space stance
	// interval and one swing. Integrating the same profile for root and feet keeps contact.
	UAnimSequence* MakeStride(USkeletalMesh* Mesh, int32 Sector)
	{
		auto* Seq = Create<UAnimSequence>(FString::Printf(TEXT("A_Training_%03d"), Sector * 45));
		if (!Seq) return nullptr;
		Seq->SetSkeleton(Mesh->GetSkeleton());
		Seq->bEnableRootMotion = true;
		Seq->RootMotionRootLock = ERootMotionRootLock::AnimFirstFrame;
		const auto& Ref = Mesh->GetRefSkeleton();
		const FVector Direction = FVector::RightVector.RotateAngleAxis(45. * Sector, FVector::UpVector);
		constexpr int32 Frames = 300;
		constexpr double Rate = 30;
		TArray<double> Distance{0.}, Phase{0.};
		for (int32 I = 1; I <= Frames; ++I)
		{
			const double T = I / Rate;
			const double Speed = 175 * FMath::SmoothStep(.6, .85, T) + 265 * FMath::SmoothStep(2.3, 2.62, T)
				+ 235 * FMath::SmoothStep(4., 4.4, T) - 675 * FMath::SmoothStep(5.6, 6., T)
				- 370 * FMath::SmoothStep(6., 6.3, T) + 370 * FMath::SmoothStep(8.5, 8.77, T);
			Distance.Add(Distance.Last() + Speed / Rate);
			Phase.Add(Phase.Last() + (FMath::Abs(Speed) < 1 ? 0. : 1.1 + FMath::Abs(Speed) / 375.) / Rate);
		}
		const TArray<FName> Names = {"Root","pelvis","thigh_l","calf_l","foot_l","thigh_r","calf_r","foot_r"};
		TArray<TArray<FTransform>> Tracks;
		Tracks.SetNum(Names.Num());
		for (int32 I = 0; I <= Frames; ++I)
		{
			const double P = Phase[I];
			const double Speed = I ? FMath::Abs(Distance[I]-Distance[I-1])*Rate : 0.;
			const double Weight = FMath::Clamp(Speed / 160., 0., 1.);
			const double Drop = 7 + Weight * (5 + 3 * FMath::Cos(P * 4 * PI));
			FTransform Pelvis = Ref.GetRefBonePose()[Ref.FindBoneIndex("pelvis")];
			Pelvis.AddToTranslation(FVector(Weight * 2 * FMath::Sin(P * 2 * PI), 0, -Drop));
			Tracks[0].Add(FTransform(Direction * Distance[I]));
			Tracks[1].Add(Pelvis);
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const int32 Base = 2 + Side * 3;
				const double Offset = Side * .5;
				const double Cycle = P + Offset - FMath::FloorToDouble(P + Offset);
				auto Plant = [&](double Delta)
				{
					const int32 Index = FMath::Clamp(Algo::LowerBound(Phase, P + Delta), 0, Frames);
					return Distance[Index];
				};
				const double Swing = FMath::Clamp((Cycle - .42) / .58, 0., 1.);
				const double Anchor = FMath::Lerp(Plant(.21 - Cycle), Plant(1.21 - Cycle), FMath::SmoothStep(0., 1., Swing));
				auto Hip = Ref.GetRefBonePose()[Ref.FindBoneIndex(Names[Base])] * Pelvis;
				auto Knee = Ref.GetRefBonePose()[Ref.FindBoneIndex(Names[Base+1])] * Hip;
				auto Ankle = Ref.GetRefBonePose()[Ref.FindBoneIndex(Names[Base+2])] * Knee;
				FVector Target = Ankle.GetLocation() + Direction * FMath::Clamp(Anchor - Distance[I], -52., 52.) * Weight;
				Target.Z += Drop + Weight * (10 + Speed * .018) * FMath::Sin(Swing * PI);
				AnimationCore::SolveTwoBoneIK(Hip, Knee, Ankle, FVector(Side ? -16 : 16,120,45), Target, false,1.,1.);
				Tracks[Base].Add(Hip.GetRelativeTransform(Pelvis));
				Tracks[Base+1].Add(Knee.GetRelativeTransform(Hip));
				Tracks[Base+2].Add(Ankle.GetRelativeTransform(Knee));
			}
		}
		auto& Controller = Seq->GetController();
		Controller.InitializeModel();
		Controller.OpenBracket(FText::FromString(TEXT("Training locomotion")), false);
		Controller.SetFrameRate(FFrameRate(30,1), false);
		Controller.SetNumberOfFrames(FFrameNumber(Frames), false);
		for (int32 Track = 0; Track < Names.Num(); ++Track)
		{
			TArray<FVector> Positions, Scales;
			TArray<FQuat> Rotations;
			for (const FTransform& Key : Tracks[Track])
			{
				Positions.Add(Key.GetTranslation());
				Rotations.Add(Key.GetRotation());
				Scales.Add(Key.GetScale3D());
			}
			Controller.AddBoneCurve(Names[Track], false);
			Controller.SetBoneTrackKeys(Names[Track], Positions, Rotations, Scales, false);
		}
		Controller.NotifyPopulated();
		Controller.CloseBracket(false);
		return Save(Seq) ? Seq : nullptr;
	}

	void Generate()
	{
		for (const FWorldContext& World : GEngine->GetWorldContexts()) if (World.WorldType == EWorldType::PIE) return;
		const bool bImported = FPackageName::DoesPackageExist(HeroPath);
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, bImported ? HeroPath : TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP"));
		if (!Mesh) return;
		TArray<UAnimSequence*> Clips;
		if (bImported)
		{
			TArray<FAssetData> Assets;
			FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get().GetAssetsByPath(
				TEXT("/Game/ActionRPG/Assets/GoW/Animations/Locomotion"), Assets, true);
			for (const auto& Asset : Assets)
			{
				auto* Clip = Cast<UAnimSequence>(Asset.GetAsset());
				if (Clip && Clip->GetSkeleton() == Mesh->GetSkeleton() && Clip->bEnableRootMotion) Clips.Add(Clip);
			}
			if (!ensure(!Clips.IsEmpty())) return;
		}
		auto* Schema = Create<UPoseSearchSchema>("PSS_Ground");
		if (!Schema) return;
		Schema->AddSkeleton(Mesh->GetSkeleton());
		auto* Path = NewObject<UPoseSearchFeatureChannel_Trajectory>(Schema);
		Path->Samples.Reset();
		for (float Time : {-.2f, 0.f, .15f, .35f, .55f})
		{
			auto& Sample = Path->Samples.AddDefaulted_GetRef();
			Sample.Offset = Time;
			Sample.Flags = int32(EPoseSearchTrajectoryFlags::VelocityXY | EPoseSearchTrajectoryFlags::FacingDirectionXY);
			if (Time != 0) Sample.Flags |= EPoseSearchTrajectoryFlags::PositionXY;
		}
		Path->Weight = 3;
		Schema->AddChannel(Path);
		auto* Legs = NewObject<UPoseSearchFeatureChannel_Pose>(Schema);
		Legs->SampledBones.Reset();
		for (FName Name : {FName("foot_l"), FName("foot_r")})
		{
			if (Mesh->GetRefSkeleton().FindBoneIndex(Name) == INDEX_NONE) return;
			auto& Bone = Legs->SampledBones.AddDefaulted_GetRef();
			Bone.Reference.BoneName = Name;
			Bone.Flags = int32(EPoseSearchBoneFlags::Position | EPoseSearchBoneFlags::Velocity);
		}
		Schema->AddChannel(Legs);
		Schema->PostEditChange();
		if (!Save(Schema)) return;
		if (!bImported)
		{
			for (int32 Sector = 0; Sector < 8; ++Sector)
			{
				auto* Clip = MakeStride(Mesh, Sector);
				if (!Clip) return;
				Clips.Add(Clip);
			}
		}
		auto* DB = Create<UPoseSearchDatabase>("PSD_Ground");
		if (!DB) return;
		DB->Schema = Schema;
		for (auto* Clip : Clips)
		{
			FPoseSearchDatabaseAnimationAsset Entry;
			Entry.AnimAsset = Clip;
			DB->AddAnimationAsset(Entry);
		}
		if (!Save(DB)) return;
		auto* Table = Create<UChooserTable>("CHT_Stance", FindObjectChecked<UClass>(nullptr, TEXT("/Script/UAFChooser.UAFAnimChooserTable")));
		if (!Table) return;
		Table->OutputObjectType = UActionPoseProfile::StaticClass();
		Table->ContextData.Reset();
		Table->ContextData.AddDefaulted_GetRef().InitializeAs<FContextObjectTypeClass>().Class = AActionRPGPawn::StaticClass();
		auto& Column = Table->ColumnsStructs.AddDefaulted_GetRef().InitializeAs<FGameplayTagColumn>();
		Column.InputValue.InitializeAs<FGameplayTagContextProperty>().Binding.PropertyBindingChain = {TEXT("StanceTags")};
		auto Row = [&](FString Name, FName Tag, EActionStance Stance, FVector Left, FVector Right)
		{
			auto* Pose = Create<UActionPoseProfile>(Name);
			if (!Pose) return false;
			Pose->Stance = Stance;
			Pose->Database = DB;
			Pose->LeftHand = Left;
			Pose->RightHand = Right;
			if (!Save(Pose)) return false;
			Column.RowValues.Emplace(FGameplayTag::RequestGameplayTag(Tag));
			Table->ResultsStructs.AddDefaulted_GetRef().InitializeAs<FAssetChooser>().Asset = Pose;
			return true;
		};
		if (!Row("Pose_Axe","State.Weapon.AxeInHand",EActionStance::Axe,{26,18,-43},{-27,39,-24}) ||
			!Row("Pose_Bare","State.Weapon.AxeHolstered",EActionStance::Bare,{19,39,-6},{-17,35,1}) ||
			!Row("Pose_Shield","State.Combat.Blocking",EActionStance::Shield,{-1,43,13},{-24,26,-32})) return;
		Table->Compile(true);
		if (Save(Table)) UE_LOG(LogTemp, Display, TEXT("ActionRPG created %d motion clips and three stance rows"), Clips.Num());
	}

	FAutoConsoleCommand Build(TEXT("ActionRPG.CreateLocomotion"), TEXT("Create missing locomotion assets in an empty folder."), FConsoleCommandDelegate::CreateStatic(Generate));
}
#endif
