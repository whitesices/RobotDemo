// Copyright Epic Games, Inc. All Rights Reserved.

#include "RobotDemoGameMode.h"

#include "RobotDemoDebugHUD.h"
#include "SimpleMotionCharacter.h"

ARobotDemoGameMode::ARobotDemoGameMode()
{
	DefaultPawnClass = ASimpleMotionCharacter::StaticClass();
	HUDClass = ARobotDemoDebugHUD::StaticClass();
}
