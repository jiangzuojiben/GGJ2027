#include "ActionRPG/ActionCameraDirector.h"
#include "ActionRPG/ActionRPGPawn.h"
#include "Core/CameraEvaluationContext.h"
#include "Core/CameraRigAsset.h"
#include "GameFramework/GameplayCameraComponent.h"

namespace UE::Cameras
{
class FActionCameraDirectorEvaluator : public FCameraDirectorEvaluator
{
	UE_DECLARE_CAMERA_DIRECTOR_EVALUATOR(, FActionCameraDirectorEvaluator)

	virtual void OnRun(const FCameraDirectorEvaluationParams& Params, FCameraDirectorEvaluationResult& OutResult) override
	{
		const auto Context = GetEvaluationContext();
		const auto* Component = Cast<UGameplayCameraComponent>(Context->GetOwner());
		const auto* Hero = Component ? Cast<AActionRPGPawn>(Component->GetOwner()) : nullptr;
		const auto& Rigs = GetCameraDirectorAs<UActionCameraDirector>()->Rigs;
		const auto State = Hero ? Hero->CameraState : EActionCameraState::Explore;
		if (const UCameraRigAsset* Rig = Rigs.FindRef(State))
		{
			OutResult.Add(Context, Rig);
		}
	}
};

UE_DEFINE_CAMERA_DIRECTOR_EVALUATOR(FActionCameraDirectorEvaluator)
}

FCameraDirectorEvaluatorPtr UActionCameraDirector::OnBuildEvaluator(FCameraDirectorEvaluatorBuilder& Builder) const
{
	return Builder.BuildEvaluator<UE::Cameras::FActionCameraDirectorEvaluator>();
}

void UActionCameraDirector::OnGatherRigUsageInfo(FCameraDirectorRigUsageInfo& UsageInfo) const
{
	for (const auto& Pair : Rigs)
	{
		if (Pair.Value)
		{
			UsageInfo.CameraRigs.AddUnique(Pair.Value);
		}
	}
}
