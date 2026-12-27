// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "GameplayTagContainer.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "JamRootLayoutWidget.generated.h"

class UCommonActivatableWidget;

/**
 * Persistent 4-layer CommonUI container mounted once on the local player viewport.
 * Layers (bottom to top):
 *  - UI.Layer.Game      (Gameplay HUD)
 *  - UI.Layer.GameMenu  (Pause / Results)
 *  - UI.Layer.Menu      (Main Menu / Settings)
 *  - UI.Layer.Modal     (Loading Overlay / Confirm Dialogs)
 */
UCLASS(Abstract, Blueprintable)
class GGJ2027_API UJamRootLayoutWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "GameJam|UI")
	UCommonActivatableWidget* PushWidgetToLayer(FGameplayTag LayerTag, TSubclassOf<UCommonActivatableWidget> WidgetClass);

	template <typename WidgetT = UCommonActivatableWidget>
	WidgetT* PushWidgetToLayerTyped(FGameplayTag LayerTag, TSubclassOf<UCommonActivatableWidget> WidgetClass)
	{
		if (UCommonActivatableWidgetContainerBase* Layer = GetLayerStack(LayerTag))
		{
			return Layer->AddWidget<WidgetT>(WidgetClass);
		}
		return nullptr;
	}

	template <typename WidgetT = UCommonActivatableWidget>
	WidgetT* PushWidgetToLayerTyped(FGameplayTag LayerTag, TSubclassOf<UCommonActivatableWidget> WidgetClass, TFunctionRef<void(WidgetT&)> InitFunc)
	{
		if (UCommonActivatableWidgetContainerBase* Layer = GetLayerStack(LayerTag))
		{
			return Layer->AddWidget<WidgetT>(WidgetClass, InitFunc);
		}
		return nullptr;
	}

	UFUNCTION(BlueprintCallable, Category = "GameJam|UI")
	void RemoveWidgetFromLayer(FGameplayTag LayerTag, UCommonActivatableWidget* WidgetToRemove);

	UFUNCTION(BlueprintCallable, Category = "GameJam|UI")
	void ClearLayer(FGameplayTag LayerTag);

	UFUNCTION(BlueprintCallable, Category = "GameJam|UI")
	void ClearAllLayersExceptModal();

	UFUNCTION(BlueprintPure, Category = "GameJam|UI")
	UCommonActivatableWidgetContainerBase* GetLayerStack(FGameplayTag LayerTag) const;

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> Game_Stack;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> GameMenu_Stack;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> Menu_Stack;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> Modal_Stack;

private:
	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<UCommonActivatableWidgetContainerBase>> RegisteredLayers;
};
