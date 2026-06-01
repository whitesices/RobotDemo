// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RobotDemoEditorAutomationLibrary.generated.h"

UCLASS()
class ROBOTDEMO_API URobotDemoEditorAutomationLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Editor Automation")
	static bool CreatePointCloudMotionLabMap();
};
