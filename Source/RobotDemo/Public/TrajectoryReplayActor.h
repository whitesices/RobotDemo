// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RobotTrajectoryTypes.h"
#include "TrajectoryReplayActor.generated.h"

class USceneComponent;
class USplineComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class ROBOTDEMO_API ATrajectoryReplayActor : public AActor
{
	GENERATED_BODY()

public:
	ATrajectoryReplayActor();

	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Trajectory Replay")
	bool LoadJsonlTrajectory(const FString& FilePath);

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Trajectory Replay")
	void Replay();

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Trajectory Replay")
	void StopReplay();

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Trajectory Replay")
	void ClearReplay();

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Trajectory Replay")
	int32 GetLoadedFrameCount() const { return LoadedFrames.Num(); }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Trajectory Replay")
	float GetReplayDuration() const { return ReplayDuration; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Trajectory Replay")
	float GetCurrentReplayTime() const { return CurrentReplayTime; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Trajectory Replay")
	bool IsReplaying() const { return bIsReplaying; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Trajectory Replay")
	UStaticMeshComponent* GetGhostMeshComponent() const { return GhostMesh; }

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Trajectory Replay")
	bool EvaluateTrajectoryAtTime(float TimeSeconds, FVector& OutLocation, FQuat& OutRotation) const;

	void AdvanceReplayForTest(float DeltaTime);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RobotDemo|Trajectory Replay", meta = (ClampMin = "0.01", ClampMax = "10.0"))
	float PlayRate = 1.0f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Trajectory Replay")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Trajectory Replay")
	TObjectPtr<UStaticMeshComponent> GhostMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Trajectory Replay")
	TObjectPtr<USplineComponent> TrajectorySpline;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trajectory Replay")
	TObjectPtr<UStaticMesh> GhostStaticMesh;

private:
	bool ParseJsonLine(const FString& Line, int32 LineNumber, FTrajectoryFrame& OutFrame) const;
	bool ReadVectorObject(const TSharedPtr<class FJsonObject>& Object, const FString& FieldName, FVector& OutVector) const;
	bool ReadQuatObject(const TSharedPtr<class FJsonObject>& Object, const FString& FieldName, FQuat& OutQuat) const;
	void RebuildTrajectorySpline();
	void ApplyReplayPose(float TimeSeconds);
	void AdvanceReplay(float DeltaTime);

	UPROPERTY(Transient)
	TArray<FTrajectoryFrame> LoadedFrames;

	bool bIsReplaying = false;
	float CurrentReplayTime = 0.0f;
	float ReplayDuration = 0.0f;
};
