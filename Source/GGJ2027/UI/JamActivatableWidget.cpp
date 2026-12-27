// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/JamActivatableWidget.h"
#include "CommonInputModeTypes.h"

UJamActivatableWidget::UJamActivatableWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

TOptional<FUIInputConfig> UJamActivatableWidget::GetDesiredInputConfig() const
{
	switch (InputConfig)
	{
	case EJamWidgetInputMode::GameAndMenu:
		return FUIInputConfig(ECommonInputMode::All, GameMouseCaptureMode, bHideCursorDuringCapture);
	case EJamWidgetInputMode::Game:
		return FUIInputConfig(ECommonInputMode::Game, GameMouseCaptureMode, bHideCursorDuringCapture);
	case EJamWidgetInputMode::Menu:
		return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, false);
	case EJamWidgetInputMode::Default:
	default:
		return TOptional<FUIInputConfig>();
	}
}
