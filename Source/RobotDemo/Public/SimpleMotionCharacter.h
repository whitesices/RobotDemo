// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SimpleMotionCharacter.generated.h"

class UCameraComponent;
class UMotionRecorderComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class APointCloudWorldActor;

UCLASS(Blueprintable)
class ROBOTDEMO_API ASimpleMotionCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASimpleMotionCharacter();

	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Point Cloud")
	void CyclePointCloudClipDistance();

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Point Cloud")
	void SetTargetPointCloudActor(APointCloudWorldActor* InPointCloudActor);

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Point Cloud")
	APointCloudWorldActor* GetTargetPointCloudActor() const { return TargetPointCloudActor.Get(); }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Point Cloud")
	TArray<float> GetPointCloudClipDistancesCm() const { return PointCloudClipDistancesCm; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Point Cloud")
	bool IsPointCloudDistanceClippingActive() const { return PointCloudClipPresetIndex != INDEX_NONE; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Character")
	USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Character")
	UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Character")
	UStaticMeshComponent* GetVisualMesh() const { return VisualMesh; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Character")
	UMotionRecorderComponent* GetMotionRecorderComponent() const { return MotionRecorderComponent; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Motion")
	TObjectPtr<UMotionRecorderComponent> MotionRecorderComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RobotDemo|Point Cloud")
	TArray<float> PointCloudClipDistancesCm;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "RobotDemo|Point Cloud")
	TObjectPtr<APointCloudWorldActor> TargetPointCloudActor;

	int32 PointCloudClipPresetIndex = INDEX_NONE;
};
