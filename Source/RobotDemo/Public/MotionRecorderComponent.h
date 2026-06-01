// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RobotTrajectoryTypes.h"
#include "MotionRecorderComponent.generated.h"

UCLASS(ClassGroup = (RobotDemo), meta = (BlueprintSpawnableComponent))
class ROBOTDEMO_API UMotionRecorderComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMotionRecorderComponent();

	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Motion Recorder")
	void StartRecord();

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Motion Recorder")
	void StopRecord();

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Motion Recorder")
	void ClearRecord();

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Motion Recorder")
	bool CaptureSample();

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Motion Recorder")
	bool ExportJsonl(const FString& FilePath);

	UFUNCTION(BlueprintCallable, Category = "RobotDemo|Motion Recorder")
	bool ExportCsv(const FString& FilePath);

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Motion Recorder")
	bool IsRecording() const { return bIsRecording; }

	UFUNCTION(BlueprintPure, Category = "RobotDemo|Motion Recorder")
	int32 GetRecordedFrameCount() const { return RecordedFrames.Num(); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RobotDemo|Motion Recorder", meta = (ClampMin = "1.0", ClampMax = "240.0"))
	float SampleRateHz = 30.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RobotDemo|Motion Recorder")
	TArray<FTrajectoryFrame> RecordedFrames;

private:
	bool SampleFrame(double Timestamp);
	FString ClassifyMovementState(const FVector& Velocity, bool bIsFalling) const;
	bool QueryFootContact(bool bLeftFoot) const;
	FVector GetApproxFootLocation(bool bLeftFoot) const;
	FString ResolveExportPath(const FString& FilePath, const FString& Extension) const;
	bool WriteTextFile(const FString& FilePath, const FString& Text, const TCHAR* ExportType) const;
	static FString EscapeJsonString(const FString& Value);
	static FString FormatBool(bool bValue);

	bool bIsRecording = false;
	double ElapsedRecordingSeconds = 0.0;
	double AccumulatedSampleSeconds = 0.0;
};
