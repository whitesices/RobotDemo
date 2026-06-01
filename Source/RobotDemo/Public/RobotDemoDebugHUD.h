// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RobotDemoDebugHUD.generated.h"

class APointCloudWorldActor;
class ASimpleMotionCharacter;

UCLASS()
class ROBOTDEMO_API ARobotDemoDebugHUD : public AHUD
{
	GENERATED_BODY()

public:
	ARobotDemoDebugHUD();

	virtual void DrawHUD() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RobotDemo|Debug HUD")
	bool bShowPointCloudDebugHud = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RobotDemo|Debug HUD", meta = (ClampMin = "0.5", ClampMax = "2.0"))
	float TextScale = 1.0f;

private:
	APointCloudWorldActor* FindPointCloudActor() const;
	ASimpleMotionCharacter* FindMotionCharacter() const;
	void DrawHudLine(const FString& Text, float X, float& Y, float LineHeight, const FLinearColor& Color);
	static FString FormatKilobytes(float Kilobytes);
};
