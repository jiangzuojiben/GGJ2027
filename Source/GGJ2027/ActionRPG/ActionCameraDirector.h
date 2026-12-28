#pragma once

#include "Core/CameraDirector.h"
#include "ActionCameraDirector.generated.h"

UENUM(BlueprintType)
enum class EActionCameraState : uint8
{
	Explore,
	Sprint,
	Combat,
	SoftLock,
	AimAxe
};

UCLASS(EditInlineNew)
class GGJ2027_API UActionCameraDirector : public UCameraDirector
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Camera")
	TMap<EActionCameraState, TObjectPtr<UCameraRigAsset>> Rigs;

protected:
	virtual FCameraDirectorEvaluatorPtr OnBuildEvaluator(FCameraDirectorEvaluatorBuilder& Builder) const override;
	virtual void OnGatherRigUsageInfo(FCameraDirectorRigUsageInfo& UsageInfo) const override;
};
