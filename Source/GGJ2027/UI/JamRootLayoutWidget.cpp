// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/JamRootLayoutWidget.h"
#include "Core/GameJamTypes.h"
#include "CommonActivatableWidget.h"

void UJamRootLayoutWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	RegisteredLayers.Reset();
	if (Game_Stack)
	{
		Game_Stack->SetTransitionDuration(0.15f);
		RegisteredLayers.Add(GameJamTags::TAG_UI_Layer_Game, Game_Stack);
	}
	if (GameMenu_Stack)
	{
		GameMenu_Stack->SetTransitionDuration(0.15f);
		RegisteredLayers.Add(GameJamTags::TAG_UI_Layer_GameMenu, GameMenu_Stack);
	}
	if (Menu_Stack)
	{
		Menu_Stack->SetTransitionDuration(0.2f);
		RegisteredLayers.Add(GameJamTags::TAG_UI_Layer_Menu, Menu_Stack);
	}
	if (Modal_Stack)
	{
		Modal_Stack->SetTransitionDuration(0.15f);
		RegisteredLayers.Add(GameJamTags::TAG_UI_Layer_Modal, Modal_Stack);
	}
}

UCommonActivatableWidgetContainerBase* UJamRootLayoutWidget::GetLayerStack(FGameplayTag LayerTag) const
{
	if (const TObjectPtr<UCommonActivatableWidgetContainerBase>* Found = RegisteredLayers.Find(LayerTag))
	{
		return Found->Get();
	}

	if (LayerTag == GameJamTags::TAG_UI_Layer_Game)
	{
		return Game_Stack;
	}
	if (LayerTag == GameJamTags::TAG_UI_Layer_GameMenu)
	{
		return GameMenu_Stack;
	}
	if (LayerTag == GameJamTags::TAG_UI_Layer_Menu)
	{
		return Menu_Stack;
	}
	if (LayerTag == GameJamTags::TAG_UI_Layer_Modal)
	{
		return Modal_Stack;
	}
	return nullptr;
}

UCommonActivatableWidget* UJamRootLayoutWidget::PushWidgetToLayer(FGameplayTag LayerTag, TSubclassOf<UCommonActivatableWidget> WidgetClass)
{
	if (!WidgetClass)
	{
		return nullptr;
	}

	if (UCommonActivatableWidgetContainerBase* Layer = GetLayerStack(LayerTag))
	{
		return Layer->AddWidget<UCommonActivatableWidget>(WidgetClass);
	}
	return nullptr;
}

void UJamRootLayoutWidget::RemoveWidgetFromLayer(FGameplayTag LayerTag, UCommonActivatableWidget* WidgetToRemove)
{
	if (!WidgetToRemove)
	{
		return;
	}

	if (UCommonActivatableWidgetContainerBase* Layer = GetLayerStack(LayerTag))
	{
		Layer->RemoveWidget(*WidgetToRemove);
	}
}

void UJamRootLayoutWidget::ClearLayer(FGameplayTag LayerTag)
{
	if (UCommonActivatableWidgetContainerBase* Layer = GetLayerStack(LayerTag))
	{
		Layer->ClearWidgets();
	}
}

void UJamRootLayoutWidget::ClearAllLayersExceptModal()
{
	ClearLayer(GameJamTags::TAG_UI_Layer_Game);
	ClearLayer(GameJamTags::TAG_UI_Layer_GameMenu);
	ClearLayer(GameJamTags::TAG_UI_Layer_Menu);
}
