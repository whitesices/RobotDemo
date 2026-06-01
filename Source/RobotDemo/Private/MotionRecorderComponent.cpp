// Copyright Epic Games, Inc. All Rights Reserved.

#include "MotionRecorderComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogRobotMotionRecorder, Log, All);

UMotionRecorderComponent::UMotionRecorderComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UMotionRecorderComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsRecording)
	{
		return;
	}

	const double SafeDeltaTime = FMath::Max(0.0f, DeltaTime);
	const double SampleInterval = 1.0 / FMath::Max(1.0f, SampleRateHz);
	ElapsedRecordingSeconds += SafeDeltaTime;
	AccumulatedSampleSeconds += SafeDeltaTime;

	if (AccumulatedSampleSeconds >= SampleInterval)
	{
		SampleFrame(ElapsedRecordingSeconds);
		AccumulatedSampleSeconds = FMath::Fmod(AccumulatedSampleSeconds, SampleInterval);
	}
}

void UMotionRecorderComponent::StartRecord()
{
	if (bIsRecording)
	{
		UE_LOG(LogRobotMotionRecorder, Warning, TEXT("StartRecord called while already recording."));
		return;
	}

	bIsRecording = true;
	ElapsedRecordingSeconds = 0.0;
	AccumulatedSampleSeconds = 1.0 / FMath::Max(1.0f, SampleRateHz);
	UE_LOG(LogRobotMotionRecorder, Log, TEXT("Motion recording started. Existing frames=%d SampleRateHz=%.2f"), RecordedFrames.Num(), SampleRateHz);
}

void UMotionRecorderComponent::StopRecord()
{
	if (!bIsRecording)
	{
		UE_LOG(LogRobotMotionRecorder, Warning, TEXT("StopRecord called while recorder is not active."));
		return;
	}

	bIsRecording = false;
	UE_LOG(LogRobotMotionRecorder, Log, TEXT("Motion recording stopped. Frames=%d Duration=%.3f seconds"), RecordedFrames.Num(), ElapsedRecordingSeconds);
}

void UMotionRecorderComponent::ClearRecord()
{
	RecordedFrames.Reset();
	ElapsedRecordingSeconds = 0.0;
	AccumulatedSampleSeconds = 0.0;
	UE_LOG(LogRobotMotionRecorder, Log, TEXT("Motion recording buffer cleared."));
}

bool UMotionRecorderComponent::CaptureSample()
{
	return SampleFrame(ElapsedRecordingSeconds);
}

bool UMotionRecorderComponent::ExportJsonl(const FString& FilePath)
{
	const FString ResolvedPath = ResolveExportPath(FilePath, TEXT("jsonl"));
	if (RecordedFrames.Num() == 0)
	{
		UE_LOG(LogRobotMotionRecorder, Warning, TEXT("ExportJsonl skipped because there are no recorded frames. Path=%s"), *ResolvedPath);
		return false;
	}

	FString Output;
	Output.Reserve(RecordedFrames.Num() * 320);

	for (const FTrajectoryFrame& Frame : RecordedFrames)
	{
		Output += FString::Printf(
			TEXT("{\"timestamp\":%.6f,\"world_location\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f},\"world_rotation\":{\"x\":%.9f,\"y\":%.9f,\"z\":%.9f,\"w\":%.9f},\"velocity\":{\"x\":%.6f,\"y\":%.6f,\"z\":%.6f},\"speed\":%.6f,\"movement_state\":\"%s\",\"is_falling\":%s,\"left_foot_contact\":%s,\"right_foot_contact\":%s}\n"),
			Frame.Timestamp,
			Frame.WorldLocation.X,
			Frame.WorldLocation.Y,
			Frame.WorldLocation.Z,
			Frame.WorldRotation.X,
			Frame.WorldRotation.Y,
			Frame.WorldRotation.Z,
			Frame.WorldRotation.W,
			Frame.Velocity.X,
			Frame.Velocity.Y,
			Frame.Velocity.Z,
			Frame.Speed,
			*EscapeJsonString(Frame.MovementState),
			*FormatBool(Frame.bIsFalling),
			*FormatBool(Frame.bLeftFootContact),
			*FormatBool(Frame.bRightFootContact));
	}

	return WriteTextFile(ResolvedPath, Output, TEXT("JSONL"));
}

bool UMotionRecorderComponent::ExportCsv(const FString& FilePath)
{
	const FString ResolvedPath = ResolveExportPath(FilePath, TEXT("csv"));
	if (RecordedFrames.Num() == 0)
	{
		UE_LOG(LogRobotMotionRecorder, Warning, TEXT("ExportCsv skipped because there are no recorded frames. Path=%s"), *ResolvedPath);
		return false;
	}

	FString Output = TEXT("timestamp,location_x,location_y,location_z,rotation_x,rotation_y,rotation_z,rotation_w,velocity_x,velocity_y,velocity_z,speed,movement_state,is_falling,left_foot_contact,right_foot_contact\n");
	Output.Reserve(RecordedFrames.Num() * 220);

	for (const FTrajectoryFrame& Frame : RecordedFrames)
	{
		Output += FString::Printf(
			TEXT("%.6f,%.6f,%.6f,%.6f,%.9f,%.9f,%.9f,%.9f,%.6f,%.6f,%.6f,%.6f,%s,%s,%s,%s\n"),
			Frame.Timestamp,
			Frame.WorldLocation.X,
			Frame.WorldLocation.Y,
			Frame.WorldLocation.Z,
			Frame.WorldRotation.X,
			Frame.WorldRotation.Y,
			Frame.WorldRotation.Z,
			Frame.WorldRotation.W,
			Frame.Velocity.X,
			Frame.Velocity.Y,
			Frame.Velocity.Z,
			Frame.Speed,
			*Frame.MovementState.Replace(TEXT(","), TEXT("_")),
			*FormatBool(Frame.bIsFalling),
			*FormatBool(Frame.bLeftFootContact),
			*FormatBool(Frame.bRightFootContact));
	}

	return WriteTextFile(ResolvedPath, Output, TEXT("CSV"));
}

bool UMotionRecorderComponent::SampleFrame(double Timestamp)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		UE_LOG(LogRobotMotionRecorder, Warning, TEXT("SampleFrame skipped because component has no owner."));
		return false;
	}

	const ACharacter* CharacterOwner = Cast<ACharacter>(Owner);
	const UCharacterMovementComponent* MovementComponent = CharacterOwner ? CharacterOwner->GetCharacterMovement() : nullptr;
	const FVector Velocity = MovementComponent ? MovementComponent->Velocity : Owner->GetVelocity();
	const bool bIsFalling = MovementComponent ? MovementComponent->IsFalling() : false;

	FTrajectoryFrame Frame;
	Frame.Timestamp = Timestamp;
	Frame.WorldLocation = Owner->GetActorLocation();
	Frame.WorldRotation = Owner->GetActorQuat();
	Frame.Velocity = Velocity;
	Frame.Speed = Velocity.Size();
	Frame.bIsFalling = bIsFalling;
	Frame.MovementState = ClassifyMovementState(Velocity, bIsFalling);
	Frame.bLeftFootContact = QueryFootContact(true);
	Frame.bRightFootContact = QueryFootContact(false);
	RecordedFrames.Add(Frame);
	return true;
}

FString UMotionRecorderComponent::ClassifyMovementState(const FVector& Velocity, bool bIsFalling) const
{
	if (bIsFalling)
	{
		return Velocity.Z > 30.0f ? TEXT("Jump") : TEXT("Falling");
	}

	const float HorizontalSpeed = FVector(Velocity.X, Velocity.Y, 0.0f).Size();
	if (HorizontalSpeed < 5.0f)
	{
		return TEXT("Idle");
	}

	return HorizontalSpeed < 300.0f ? TEXT("Walk") : TEXT("Run");
}

bool UMotionRecorderComponent::QueryFootContact(bool bLeftFoot) const
{
	const AActor* Owner = GetOwner();
	const UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return false;
	}

	FVector FootLocation = GetApproxFootLocation(bLeftFoot);

	if (const ACharacter* CharacterOwner = Cast<ACharacter>(Owner))
	{
		const USkeletalMeshComponent* SkeletalMesh = CharacterOwner->GetMesh();
		const FName SocketName = bLeftFoot ? TEXT("foot_l") : TEXT("foot_r");
		if (SkeletalMesh && SkeletalMesh->DoesSocketExist(SocketName))
		{
			FootLocation = SkeletalMesh->GetSocketLocation(SocketName);
		}
	}

	const FVector TraceStart = FootLocation + FVector(0.0f, 0.0f, 8.0f);
	const FVector TraceEnd = FootLocation - FVector(0.0f, 0.0f, 24.0f);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MotionRecorderFootContact), false, Owner);
	FHitResult Hit;
	return World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, QueryParams) && Hit.bBlockingHit;
}

FVector UMotionRecorderComponent::GetApproxFootLocation(bool bLeftFoot) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}

	float HalfHeight = 90.0f;
	float Radius = 34.0f;
	if (const ACharacter* CharacterOwner = Cast<ACharacter>(Owner))
	{
		if (const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent())
		{
			HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
			Radius = Capsule->GetScaledCapsuleRadius();
		}
	}

	const FVector SideOffset = Owner->GetActorRightVector() * (bLeftFoot ? -Radius * 0.45f : Radius * 0.45f);
	return Owner->GetActorLocation() + SideOffset - FVector(0.0f, 0.0f, HalfHeight);
}

FString UMotionRecorderComponent::ResolveExportPath(const FString& FilePath, const FString& Extension) const
{
	FString ResolvedPath = FilePath;
	if (ResolvedPath.IsEmpty())
	{
		const FString Timestamp = FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
		ResolvedPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("MotionData"), FString::Printf(TEXT("motion_%s.%s"), *Timestamp, *Extension));
	}
	else if (FPaths::IsRelative(ResolvedPath))
	{
		ResolvedPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("MotionData"), ResolvedPath);
	}

	if (FPaths::GetExtension(ResolvedPath).IsEmpty())
	{
		ResolvedPath += FString::Printf(TEXT(".%s"), *Extension);
	}

	return FPaths::ConvertRelativePathToFull(ResolvedPath);
}

bool UMotionRecorderComponent::WriteTextFile(const FString& FilePath, const FString& Text, const TCHAR* ExportType) const
{
	const FString Directory = FPaths::GetPath(FilePath);
	if (!IFileManager::Get().MakeDirectory(*Directory, true))
	{
		UE_LOG(LogRobotMotionRecorder, Error, TEXT("Failed to create export directory for %s: %s"), ExportType, *Directory);
		return false;
	}

	if (!FFileHelper::SaveStringToFile(Text, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogRobotMotionRecorder, Error, TEXT("Failed to export %s motion data to %s"), ExportType, *FilePath);
		return false;
	}

	UE_LOG(LogRobotMotionRecorder, Log, TEXT("Exported %d motion frames to %s (%s)."), RecordedFrames.Num(), *FilePath, ExportType);
	return true;
}

FString UMotionRecorderComponent::EscapeJsonString(const FString& Value)
{
	FString Escaped = Value.Replace(TEXT("\\"), TEXT("\\\\"));
	Escaped = Escaped.Replace(TEXT("\""), TEXT("\\\""));
	Escaped = Escaped.Replace(TEXT("\r"), TEXT("\\r"));
	Escaped = Escaped.Replace(TEXT("\n"), TEXT("\\n"));
	Escaped = Escaped.Replace(TEXT("\t"), TEXT("\\t"));
	return Escaped;
}

FString UMotionRecorderComponent::FormatBool(bool bValue)
{
	return bValue ? TEXT("true") : TEXT("false");
}
