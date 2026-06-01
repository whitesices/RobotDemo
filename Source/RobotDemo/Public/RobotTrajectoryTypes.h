// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "RobotTrajectoryTypes.generated.h"

USTRUCT(BlueprintType)
struct FTrajectoryFrame
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	double Timestamp = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	FVector WorldLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	FQuat WorldRotation = FQuat::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	FVector Velocity = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	float Speed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	FString MovementState = TEXT("Idle");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	bool bIsFalling = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	bool bLeftFootContact = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory")
	bool bRightFootContact = false;
};
