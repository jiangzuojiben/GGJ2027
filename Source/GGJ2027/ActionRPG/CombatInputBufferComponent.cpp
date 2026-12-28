#include "ActionRPG/CombatInputBufferComponent.h"
#include "Engine/World.h"

void UCombatInputBufferComponent::BufferInput(FGameplayTag InputTag)
{
	if (InputTag.IsValid())
	{
		PendingInput = InputTag;
		ExpiresAt = GetWorld()->GetTimeSeconds() + WindowSeconds;
	}
}

FGameplayTag UCombatInputBufferComponent::PeekInput() const
{
	return PendingInput.IsValid() && GetWorld()->GetTimeSeconds() < ExpiresAt
		? PendingInput : FGameplayTag();
}

bool UCombatInputBufferComponent::ConsumeInput(FGameplayTag ExpectedTag)
{
	if (!ExpectedTag.IsValid() || PeekInput() != ExpectedTag)
	{
		return false;
	}

	ClearInput();
	return true;
}

void UCombatInputBufferComponent::ClearInput()
{
	PendingInput = FGameplayTag();
}
