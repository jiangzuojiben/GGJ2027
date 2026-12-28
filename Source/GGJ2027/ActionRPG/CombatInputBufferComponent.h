#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CombatInputBufferComponent.generated.h"

/** Single pending press. A new press replaces the previous one, even for a different action. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class GGJ2027_API UCombatInputBufferComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Combat|Input")
	void BufferInput(FGameplayTag InputTag);

	UFUNCTION(BlueprintPure, Category="Combat|Input")
	FGameplayTag PeekInput() const;

	UFUNCTION(BlueprintCallable, Category="Combat|Input")
	bool ConsumeInput(FGameplayTag ExpectedTag);

	UFUNCTION(BlueprintCallable, Category="Combat|Input")
	void ClearInput();

private:
	static constexpr double WindowSeconds = 0.200;
	FGameplayTag PendingInput;
	double ExpiresAt = 0.0;
};
