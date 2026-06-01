// Copyright Epic Games, Inc. All Rights Reserved.

#include "TrajectoryReplayActor.h"

#include "Components/SceneComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogRobotTrajectoryReplay, Log, All);

ATrajectoryReplayActor::ATrajectoryReplayActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	GhostMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GhostMesh"));
	GhostMesh->SetupAttachment(SceneRoot);
	GhostMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GhostMesh->SetRelativeScale3D(FVector(0.5f));

	TrajectorySpline = CreateDefaultSubobject<USplineComponent>(TEXT("TrajectorySpline"));
	TrajectorySpline->SetupAttachment(SceneRoot);
	TrajectorySpline->SetClosedLoop(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMeshFinder.Succeeded())
	{
		GhostStaticMesh = SphereMeshFinder.Object;
		GhostMesh->SetStaticMesh(GhostStaticMesh);
	}
	else
	{
		UE_LOG(LogRobotTrajectoryReplay, Warning, TEXT("Could not load /Engine/BasicShapes/Sphere.Sphere for trajectory ghost."));
	}
}

void ATrajectoryReplayActor::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogRobotTrajectoryReplay, Log, TEXT("TrajectoryReplayActor ready. Frames=%d"), LoadedFrames.Num());
}

void ATrajectoryReplayActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	AdvanceReplay(DeltaTime);

	if (GetWorld() && LoadedFrames.Num() > 1)
	{
		for (int32 Index = 1; Index < LoadedFrames.Num(); ++Index)
		{
			DrawDebugLine(
				GetWorld(),
				GetActorTransform().TransformPosition(LoadedFrames[Index - 1].WorldLocation),
				GetActorTransform().TransformPosition(LoadedFrames[Index].WorldLocation),
				FColor::Cyan,
				false,
				0.0f,
				0,
				2.0f);
		}
	}
}

bool ATrajectoryReplayActor::LoadJsonlTrajectory(const FString& FilePath)
{
	const FString ResolvedPath = FPaths::IsRelative(FilePath)
		? FPaths::ConvertRelativePathToFull(FilePath)
		: FPaths::ConvertRelativePathToFull(FilePath);

	if (!FPaths::FileExists(ResolvedPath))
	{
		UE_LOG(LogRobotTrajectoryReplay, Error, TEXT("Trajectory JSONL does not exist: %s"), *ResolvedPath);
		return false;
	}

	FString FileContents;
	if (!FFileHelper::LoadFileToString(FileContents, *ResolvedPath))
	{
		UE_LOG(LogRobotTrajectoryReplay, Error, TEXT("Failed to read trajectory JSONL: %s"), *ResolvedPath);
		return false;
	}

	TArray<FString> Lines;
	FileContents.ParseIntoArrayLines(Lines, true);

	TArray<FTrajectoryFrame> ParsedFrames;
	int32 SkippedLineCount = 0;
	for (int32 LineIndex = 0; LineIndex < Lines.Num(); ++LineIndex)
	{
		const FString Line = Lines[LineIndex].TrimStartAndEnd();
		if (Line.IsEmpty())
		{
			continue;
		}

		FTrajectoryFrame Frame;
		if (ParseJsonLine(Line, LineIndex + 1, Frame))
		{
			ParsedFrames.Add(Frame);
		}
		else
		{
			++SkippedLineCount;
		}
	}

	if (ParsedFrames.Num() == 0)
	{
		UE_LOG(LogRobotTrajectoryReplay, Error, TEXT("No valid trajectory frames parsed from %s"), *ResolvedPath);
		return false;
	}

	ParsedFrames.Sort(
		[](const FTrajectoryFrame& Left, const FTrajectoryFrame& Right)
		{
			return Left.Timestamp < Right.Timestamp;
		});

	LoadedFrames = MoveTemp(ParsedFrames);
	CurrentReplayTime = 0.0f;
	ReplayDuration = LoadedFrames.Num() > 0 ? static_cast<float>(LoadedFrames.Last().Timestamp - LoadedFrames[0].Timestamp) : 0.0f;
	RebuildTrajectorySpline();
	ApplyReplayPose(0.0f);

	UE_LOG(
		LogRobotTrajectoryReplay,
		Log,
		TEXT("Loaded trajectory '%s': frames=%d skipped=%d duration=%.3f seconds."),
		*ResolvedPath,
		LoadedFrames.Num(),
		SkippedLineCount,
		ReplayDuration);
	return true;
}

void ATrajectoryReplayActor::Replay()
{
	if (LoadedFrames.Num() == 0)
	{
		UE_LOG(LogRobotTrajectoryReplay, Warning, TEXT("Replay requested with no loaded trajectory frames."));
		return;
	}

	bIsReplaying = true;
	CurrentReplayTime = 0.0f;
	ApplyReplayPose(CurrentReplayTime);
	UE_LOG(LogRobotTrajectoryReplay, Log, TEXT("Trajectory replay started. Frames=%d Duration=%.3f PlayRate=%.2f"), LoadedFrames.Num(), ReplayDuration, PlayRate);
}

void ATrajectoryReplayActor::StopReplay()
{
	if (bIsReplaying)
	{
		UE_LOG(LogRobotTrajectoryReplay, Log, TEXT("Trajectory replay stopped at %.3f / %.3f seconds."), CurrentReplayTime, ReplayDuration);
	}
	bIsReplaying = false;
}

void ATrajectoryReplayActor::ClearReplay()
{
	StopReplay();
	LoadedFrames.Reset();
	CurrentReplayTime = 0.0f;
	ReplayDuration = 0.0f;
	if (TrajectorySpline)
	{
		TrajectorySpline->ClearSplinePoints(false);
	}
	if (GhostMesh)
	{
		GhostMesh->SetRelativeLocation(FVector::ZeroVector);
		GhostMesh->SetRelativeRotation(FQuat::Identity);
	}
	UE_LOG(LogRobotTrajectoryReplay, Log, TEXT("Trajectory replay data cleared."));
}

bool ATrajectoryReplayActor::EvaluateTrajectoryAtTime(float TimeSeconds, FVector& OutLocation, FQuat& OutRotation) const
{
	if (LoadedFrames.Num() == 0)
	{
		return false;
	}

	if (LoadedFrames.Num() == 1 || TimeSeconds <= 0.0f)
	{
		OutLocation = LoadedFrames[0].WorldLocation;
		OutRotation = LoadedFrames[0].WorldRotation;
		return true;
	}

	if (TimeSeconds >= ReplayDuration)
	{
		OutLocation = LoadedFrames.Last().WorldLocation;
		OutRotation = LoadedFrames.Last().WorldRotation;
		return true;
	}

	const double AbsoluteTime = LoadedFrames[0].Timestamp + TimeSeconds;
	for (int32 Index = 1; Index < LoadedFrames.Num(); ++Index)
	{
		const FTrajectoryFrame& Prev = LoadedFrames[Index - 1];
		const FTrajectoryFrame& Next = LoadedFrames[Index];
		if (AbsoluteTime <= Next.Timestamp)
		{
			const double SegmentDuration = FMath::Max(KINDA_SMALL_NUMBER, Next.Timestamp - Prev.Timestamp);
			const float Alpha = static_cast<float>((AbsoluteTime - Prev.Timestamp) / SegmentDuration);
			OutLocation = FMath::Lerp(Prev.WorldLocation, Next.WorldLocation, Alpha);
			OutRotation = FQuat::Slerp(Prev.WorldRotation, Next.WorldRotation, Alpha).GetNormalized();
			return true;
		}
	}

	OutLocation = LoadedFrames.Last().WorldLocation;
	OutRotation = LoadedFrames.Last().WorldRotation;
	return true;
}

void ATrajectoryReplayActor::AdvanceReplayForTest(float DeltaTime)
{
	AdvanceReplay(DeltaTime);
}

bool ATrajectoryReplayActor::ParseJsonLine(const FString& Line, int32 LineNumber, FTrajectoryFrame& OutFrame) const
{
	TSharedPtr<FJsonObject> RootObject;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Line);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
	{
		UE_LOG(LogRobotTrajectoryReplay, Warning, TEXT("Skipping malformed JSONL line %d."), LineNumber);
		return false;
	}

	if (!RootObject->TryGetNumberField(TEXT("timestamp"), OutFrame.Timestamp))
	{
		UE_LOG(LogRobotTrajectoryReplay, Warning, TEXT("Skipping trajectory line %d because timestamp is missing."), LineNumber);
		return false;
	}

	if (!ReadVectorObject(RootObject, TEXT("world_location"), OutFrame.WorldLocation) ||
		!ReadQuatObject(RootObject, TEXT("world_rotation"), OutFrame.WorldRotation))
	{
		UE_LOG(LogRobotTrajectoryReplay, Warning, TEXT("Skipping trajectory line %d because transform fields are invalid."), LineNumber);
		return false;
	}

	ReadVectorObject(RootObject, TEXT("velocity"), OutFrame.Velocity);
	double Speed = 0.0;
	if (RootObject->TryGetNumberField(TEXT("speed"), Speed))
	{
		OutFrame.Speed = static_cast<float>(Speed);
	}
	RootObject->TryGetStringField(TEXT("movement_state"), OutFrame.MovementState);
	RootObject->TryGetBoolField(TEXT("is_falling"), OutFrame.bIsFalling);
	RootObject->TryGetBoolField(TEXT("left_foot_contact"), OutFrame.bLeftFootContact);
	RootObject->TryGetBoolField(TEXT("right_foot_contact"), OutFrame.bRightFootContact);
	return true;
}

bool ATrajectoryReplayActor::ReadVectorObject(const TSharedPtr<FJsonObject>& Object, const FString& FieldName, FVector& OutVector) const
{
	if (!Object.IsValid())
	{
		return false;
	}

	const TSharedPtr<FJsonObject>* VectorObject = nullptr;
	if (!Object->TryGetObjectField(FieldName, VectorObject) || !VectorObject || !VectorObject->IsValid())
	{
		return false;
	}

	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	if (!(*VectorObject)->TryGetNumberField(TEXT("x"), X) ||
		!(*VectorObject)->TryGetNumberField(TEXT("y"), Y) ||
		!(*VectorObject)->TryGetNumberField(TEXT("z"), Z))
	{
		return false;
	}

	OutVector = FVector(X, Y, Z);
	return true;
}

bool ATrajectoryReplayActor::ReadQuatObject(const TSharedPtr<FJsonObject>& Object, const FString& FieldName, FQuat& OutQuat) const
{
	if (!Object.IsValid())
	{
		return false;
	}

	const TSharedPtr<FJsonObject>* QuatObject = nullptr;
	if (!Object->TryGetObjectField(FieldName, QuatObject) || !QuatObject || !QuatObject->IsValid())
	{
		return false;
	}

	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	double W = 1.0;
	if (!(*QuatObject)->TryGetNumberField(TEXT("x"), X) ||
		!(*QuatObject)->TryGetNumberField(TEXT("y"), Y) ||
		!(*QuatObject)->TryGetNumberField(TEXT("z"), Z) ||
		!(*QuatObject)->TryGetNumberField(TEXT("w"), W))
	{
		return false;
	}

	OutQuat = FQuat(X, Y, Z, W).GetNormalized();
	return true;
}

void ATrajectoryReplayActor::RebuildTrajectorySpline()
{
	if (!TrajectorySpline)
	{
		return;
	}

	TrajectorySpline->ClearSplinePoints(false);
	for (int32 Index = 0; Index < LoadedFrames.Num(); ++Index)
	{
		TrajectorySpline->AddSplinePoint(LoadedFrames[Index].WorldLocation, ESplineCoordinateSpace::Local, false);
	}
	TrajectorySpline->UpdateSpline();
}

void ATrajectoryReplayActor::ApplyReplayPose(float TimeSeconds)
{
	FVector Location = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	if (!EvaluateTrajectoryAtTime(TimeSeconds, Location, Rotation))
	{
		return;
	}

	if (GhostMesh)
	{
		GhostMesh->SetRelativeLocation(Location);
		GhostMesh->SetRelativeRotation(Rotation);
	}
}

void ATrajectoryReplayActor::AdvanceReplay(float DeltaTime)
{
	if (!bIsReplaying || LoadedFrames.Num() == 0)
	{
		return;
	}

	CurrentReplayTime += FMath::Max(0.0f, DeltaTime) * FMath::Max(0.01f, PlayRate);
	if (CurrentReplayTime >= ReplayDuration)
	{
		CurrentReplayTime = ReplayDuration;
		ApplyReplayPose(CurrentReplayTime);
		StopReplay();
		return;
	}

	ApplyReplayPose(CurrentReplayTime);
	UE_LOG(LogRobotTrajectoryReplay, Verbose, TEXT("Trajectory replay time %.3f / %.3f seconds."), CurrentReplayTime, ReplayDuration);
}
