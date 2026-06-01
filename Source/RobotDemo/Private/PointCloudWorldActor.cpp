// Copyright Epic Games, Inc. All Rights Reserved.

#include "PointCloudWorldActor.h"

#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogRobotPointCloud, Log, All);

namespace
{
constexpr int32 MinRequiredPlyPropertyCount = 6;

bool TryParseFloatToken(const TArray<FString>& Tokens, int32 Index, float& OutValue)
{
	return Tokens.IsValidIndex(Index) && LexTryParseString(OutValue, *Tokens[Index]);
}

bool TryParseColorToken(const TArray<FString>& Tokens, int32 Index, uint8& OutValue)
{
	int32 ParsedValue = 0;
	if (!Tokens.IsValidIndex(Index) || !LexTryParseString(ParsedValue, *Tokens[Index]))
	{
		return false;
	}

	if (ParsedValue < 0 || ParsedValue > 255)
	{
		return false;
	}

	OutValue = static_cast<uint8>(ParsedValue);
	return true;
}

int32 FindRequiredPropertyIndex(const TArray<FString>& Properties, const FString& Name)
{
	return Properties.IndexOfByPredicate(
		[&Name](const FString& PropertyName)
		{
			return PropertyName.Equals(Name, ESearchCase::IgnoreCase);
		});
}
}

APointCloudWorldActor::APointCloudWorldActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	EditorPreviewMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EditorPreviewMesh"));
	EditorPreviewMesh->SetupAttachment(SceneRoot);
	EditorPreviewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EditorPreviewMesh->SetGenerateOverlapEvents(false);
	EditorPreviewMesh->SetHiddenInGame(true);
	EditorPreviewMesh->SetRelativeScale3D(FVector(0.25f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMeshFinder.Succeeded())
	{
		PointMesh = CubeMeshFinder.Object;
		EditorPreviewMesh->SetStaticMesh(PointMesh);
	}
	else
	{
		UE_LOG(LogRobotPointCloud, Warning, TEXT("Could not load /Engine/BasicShapes/Cube.Cube for point cloud visualization."));
	}

	PointColorMaterial = TSoftObjectPtr<UMaterialInterface>(
		FSoftObjectPath(TEXT("/Game/PointCloudMotionLab/Materials/M_PointCloudInstanceColor.M_PointCloudInstanceColor")));
}

void APointCloudWorldActor::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoLoadOnBeginPlay && !PointCloudFilePath.IsEmpty())
	{
		LoadPointCloudFromFile(PointCloudFilePath);
	}
}

bool APointCloudWorldActor::LoadPointCloudFromFile(const FString& FilePath)
{
	const double StartTime = FPlatformTime::Seconds();
	const FString ResolvedPath = ResolvePointCloudPath(FilePath);

	TArray<FPointCloudPoint> Points;
	FString ParseMessage;
	if (!ParseAsciiPlyFile(ResolvedPath, Points, ParseMessage))
	{
		UE_LOG(LogRobotPointCloud, Error, TEXT("Failed to load point cloud '%s': %s"), *ResolvedPath, *ParseMessage);
		return false;
	}

	if (!ParseMessage.IsEmpty())
	{
		UE_LOG(LogRobotPointCloud, Warning, TEXT("Point cloud '%s' loaded with warning: %s"), *ResolvedPath, *ParseMessage);
	}

	if (Points.Num() > MaxRecommendedPointCount)
	{
		UE_LOG(
			LogRobotPointCloud,
			Warning,
			TEXT("Point cloud has %d points, above MVP recommended count %d."),
			Points.Num(),
			MaxRecommendedPointCount);
	}

	ClearPointCloud();
	BuildChunksForPoints(Points, GridSize, LoadedChunks);
	CreateRuntimeComponents();

	const double LoadTimeMs = (FPlatformTime::Seconds() - StartTime) * 1000.0;
	LoadedPointCount = Points.Num();
	VisibleChunkCount = LoadedChunks.Num();
	bDistanceClippingActive = false;
	DistanceClipMaxDistanceCm = 0.0f;
	LastLoadTimeMs = static_cast<float>(LoadTimeMs);
	LastResolvedPointCloudPath = ResolvedPath;

	const int64 FileSizeBytes = IFileManager::Get().FileSize(*ResolvedPath);
	PointCloudFileSizeKB = FileSizeBytes > 0 ? static_cast<float>(FileSizeBytes) / 1024.0f : 0.0f;
	EstimatedPointMemoryKB = static_cast<float>(LoadedPointCount * (sizeof(FVector) + sizeof(FColor))) / 1024.0f;

	UE_LOG(
		LogRobotPointCloud,
		Log,
		TEXT("Loaded point cloud '%s': %d points, %d chunks, %.2f ms."),
		*ResolvedPath,
		Points.Num(),
		LoadedChunks.Num(),
		LastLoadTimeMs);

	return true;
}

void APointCloudWorldActor::ClearPointCloud()
{
	for (UHierarchicalInstancedStaticMeshComponent* Component : ChunkMeshComponents)
	{
		if (IsValid(Component))
		{
			Component->DestroyComponent();
		}
	}

	for (UBoxComponent* Component : ChunkCollisionComponents)
	{
		if (IsValid(Component))
		{
			Component->DestroyComponent();
		}
	}

	ChunkMeshComponents.Reset();
	ChunkCollisionComponents.Reset();
	ChunkVisibilityStates.Reset();
	LoadedChunks.Reset();
	ChunkComponentIndices.Reset();
	LoadedPointCount = 0;
	VisibleChunkCount = 0;
	bDistanceClippingActive = false;
	DistanceClipMaxDistanceCm = 0.0f;
	LastLoadTimeMs = 0.0f;
	PointCloudFileSizeKB = 0.0f;
	EstimatedPointMemoryKB = 0.0f;
	LastResolvedPointCloudPath.Reset();

	UE_LOG(LogRobotPointCloud, Verbose, TEXT("Cleared point cloud runtime components."));
}

void APointCloudWorldActor::SetChunkVisibilityByDistance(FVector CameraLocation, float MaxDistance)
{
	const float ClampedMaxDistance = FMath::Max(0.0f, MaxDistance);
	const float MaxDistanceSq = FMath::Square(ClampedMaxDistance);
	int32 NewVisibleChunkCount = 0;

	for (const TPair<FIntVector, FPointCloudChunk>& Pair : LoadedChunks)
	{
		const int32* ComponentIndex = ChunkComponentIndices.Find(Pair.Key);
		if (!ComponentIndex || !ChunkMeshComponents.IsValidIndex(*ComponentIndex))
		{
			continue;
		}

		const FVector ChunkCenterWorld = GetActorTransform().TransformPosition(Pair.Value.Bounds.GetCenter());
		const bool bVisible = FVector::DistSquared(ChunkCenterWorld, CameraLocation) <= MaxDistanceSq;
		if (UHierarchicalInstancedStaticMeshComponent* MeshComponent = ChunkMeshComponents[*ComponentIndex])
		{
			MeshComponent->SetVisibility(bVisible, true);
			MeshComponent->SetComponentTickEnabled(false);
		}
		if (ChunkCollisionComponents.IsValidIndex(*ComponentIndex))
		{
			if (UBoxComponent* CollisionComponent = ChunkCollisionComponents[*ComponentIndex])
			{
				CollisionComponent->SetVisibility(bVisible, true);
				ApplyCollisionModeToComponent(CollisionComponent, bVisible);
			}
		}
		if (ChunkVisibilityStates.IsValidIndex(*ComponentIndex))
		{
			ChunkVisibilityStates[*ComponentIndex] = bVisible;
		}

		NewVisibleChunkCount += bVisible ? 1 : 0;
	}

	VisibleChunkCount = NewVisibleChunkCount;
	bDistanceClippingActive = true;
	DistanceClipMaxDistanceCm = ClampedMaxDistance;

	UE_LOG(
		LogRobotPointCloud,
		Log,
		TEXT("Point cloud visibility updated: %d / %d chunks visible within %.1f cm."),
		VisibleChunkCount,
		LoadedChunks.Num(),
		ClampedMaxDistance);
}

void APointCloudWorldActor::SetAllChunksVisible()
{
	int32 NewVisibleChunkCount = 0;

	for (const TPair<FIntVector, FPointCloudChunk>& Pair : LoadedChunks)
	{
		const int32* ComponentIndex = ChunkComponentIndices.Find(Pair.Key);
		if (!ComponentIndex || !ChunkMeshComponents.IsValidIndex(*ComponentIndex))
		{
			continue;
		}

		if (UHierarchicalInstancedStaticMeshComponent* MeshComponent = ChunkMeshComponents[*ComponentIndex])
		{
			MeshComponent->SetVisibility(true, true);
			MeshComponent->SetComponentTickEnabled(false);
		}

		if (ChunkCollisionComponents.IsValidIndex(*ComponentIndex))
		{
			if (UBoxComponent* CollisionComponent = ChunkCollisionComponents[*ComponentIndex])
			{
				CollisionComponent->SetVisibility(true, true);
				ApplyCollisionModeToComponent(CollisionComponent, true);
			}
		}

		if (ChunkVisibilityStates.IsValidIndex(*ComponentIndex))
		{
			ChunkVisibilityStates[*ComponentIndex] = true;
		}

		++NewVisibleChunkCount;
	}

	VisibleChunkCount = NewVisibleChunkCount;
	bDistanceClippingActive = false;
	DistanceClipMaxDistanceCm = 0.0f;

	UE_LOG(
		LogRobotPointCloud,
		Log,
		TEXT("Point cloud distance clipping disabled: %d / %d chunks visible."),
		VisibleChunkCount,
		LoadedChunks.Num());
}

FPointCloudRuntimeStats APointCloudWorldActor::GetRuntimeStats() const
{
	FPointCloudRuntimeStats Stats;
	Stats.LoadedPointCount = LoadedPointCount;
	Stats.LoadedChunkCount = LoadedChunks.Num();
	Stats.VisibleChunkCount = VisibleChunkCount;
	Stats.bDistanceClippingActive = bDistanceClippingActive;
	Stats.DistanceClipMaxDistanceCm = DistanceClipMaxDistanceCm;
	Stats.HismComponentCount = ChunkMeshComponents.Num();
	Stats.CollisionProxyCount = ChunkCollisionComponents.Num();
	Stats.GridSizeCm = GridSize;
	Stats.PointSizeCm = PointSizeCm;
	Stats.LastLoadTimeMs = LastLoadTimeMs;
	Stats.PointCloudFileSizeKB = PointCloudFileSizeKB;
	Stats.EstimatedPointMemoryKB = EstimatedPointMemoryKB;
	Stats.LastLoadedFilePath = LastResolvedPointCloudPath;
	return Stats;
}

void APointCloudWorldActor::SetCollisionMode(EPointCloudCollisionMode NewMode)
{
	CollisionMode = NewMode;

	for (int32 ComponentIndex = 0; ComponentIndex < ChunkCollisionComponents.Num(); ++ComponentIndex)
	{
		UBoxComponent* CollisionComponent = ChunkCollisionComponents[ComponentIndex];
		if (IsValid(CollisionComponent))
		{
			const bool bVisible = !ChunkVisibilityStates.IsValidIndex(ComponentIndex) || ChunkVisibilityStates[ComponentIndex];
			ApplyCollisionModeToComponent(CollisionComponent, bVisible);
		}
	}

	UE_LOG(
		LogRobotPointCloud,
		Log,
		TEXT("Point cloud collision mode set to %d for %d chunk proxies."),
		static_cast<int32>(CollisionMode),
		ChunkCollisionComponents.Num());
}

void APointCloudWorldActor::ApplyCollisionModeToComponent(UBoxComponent* CollisionComponent, bool bVisible) const
{
	if (!IsValid(CollisionComponent))
	{
		return;
	}

	if (!bVisible || CollisionMode == EPointCloudCollisionMode::Disabled)
	{
		CollisionComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}

	if (CollisionMode == EPointCloudCollisionMode::QueryOnly)
	{
		CollisionComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
		CollisionComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		CollisionComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		return;
	}

	CollisionComponent->SetCollisionResponseToAllChannels(ECR_Block);
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

bool APointCloudWorldActor::ParseAsciiPlyFile(const FString& FilePath, TArray<FPointCloudPoint>& OutPoints, FString& OutError)
{
	OutPoints.Reset();
	OutError.Reset();

	if (!FPaths::FileExists(FilePath))
	{
		OutError = FString::Printf(TEXT("file does not exist: %s"), *FilePath);
		return false;
	}

	FString FileContents;
	if (!FFileHelper::LoadFileToString(FileContents, *FilePath))
	{
		OutError = FString::Printf(TEXT("failed to read file: %s"), *FilePath);
		return false;
	}

	TArray<FString> Lines;
	FileContents.ParseIntoArrayLines(Lines, true);
	if (Lines.Num() == 0 || !Lines[0].TrimStartAndEnd().Equals(TEXT("ply"), ESearchCase::IgnoreCase))
	{
		OutError = TEXT("missing ply header");
		return false;
	}

	bool bIsAscii = false;
	bool bInVertexElement = false;
	int32 DeclaredVertexCount = INDEX_NONE;
	int32 DataStartLine = INDEX_NONE;
	TArray<FString> Properties;

	for (int32 LineIndex = 1; LineIndex < Lines.Num(); ++LineIndex)
	{
		const FString Line = Lines[LineIndex].TrimStartAndEnd();
		if (Line.Equals(TEXT("end_header"), ESearchCase::IgnoreCase))
		{
			DataStartLine = LineIndex + 1;
			break;
		}
		if (Line.Equals(TEXT("format ascii 1.0"), ESearchCase::IgnoreCase))
		{
			bIsAscii = true;
			continue;
		}
		if (Line.StartsWith(TEXT("comment "), ESearchCase::IgnoreCase))
		{
			continue;
		}
		if (Line.StartsWith(TEXT("element vertex "), ESearchCase::IgnoreCase))
		{
			TArray<FString> Tokens;
			Line.ParseIntoArrayWS(Tokens);
			if (Tokens.Num() != 3 || !LexTryParseString(DeclaredVertexCount, *Tokens[2]) || DeclaredVertexCount < 0)
			{
				OutError = TEXT("invalid element vertex count");
				return false;
			}
			bInVertexElement = true;
			continue;
		}
		if (Line.StartsWith(TEXT("element "), ESearchCase::IgnoreCase))
		{
			bInVertexElement = false;
			continue;
		}
		if (bInVertexElement && Line.StartsWith(TEXT("property "), ESearchCase::IgnoreCase))
		{
			TArray<FString> Tokens;
			Line.ParseIntoArrayWS(Tokens);
			if (Tokens.Num() >= 3)
			{
				Properties.Add(Tokens.Last());
			}
		}
	}

	if (!bIsAscii)
	{
		OutError = TEXT("only format ascii 1.0 is supported");
		return false;
	}
	if (DeclaredVertexCount == INDEX_NONE)
	{
		OutError = TEXT("missing element vertex declaration");
		return false;
	}
	if (DataStartLine == INDEX_NONE)
	{
		OutError = TEXT("missing end_header");
		return false;
	}
	if (Properties.Num() < MinRequiredPlyPropertyCount)
	{
		OutError = TEXT("not enough vertex properties");
		return false;
	}

	const int32 XIndex = FindRequiredPropertyIndex(Properties, TEXT("x"));
	const int32 YIndex = FindRequiredPropertyIndex(Properties, TEXT("y"));
	const int32 ZIndex = FindRequiredPropertyIndex(Properties, TEXT("z"));
	const int32 RedIndex = FindRequiredPropertyIndex(Properties, TEXT("red"));
	const int32 GreenIndex = FindRequiredPropertyIndex(Properties, TEXT("green"));
	const int32 BlueIndex = FindRequiredPropertyIndex(Properties, TEXT("blue"));

	if (XIndex == INDEX_NONE || YIndex == INDEX_NONE || ZIndex == INDEX_NONE ||
		RedIndex == INDEX_NONE || GreenIndex == INDEX_NONE || BlueIndex == INDEX_NONE)
	{
		OutError = TEXT("required x y z red green blue properties were not found");
		return false;
	}

	int32 SkippedLineCount = 0;
	OutPoints.Reserve(DeclaredVertexCount);

	for (int32 LineIndex = DataStartLine; LineIndex < Lines.Num() && OutPoints.Num() + SkippedLineCount < DeclaredVertexCount; ++LineIndex)
	{
		const FString Line = Lines[LineIndex].TrimStartAndEnd();
		if (Line.IsEmpty())
		{
			continue;
		}

		TArray<FString> Tokens;
		Line.ParseIntoArrayWS(Tokens);
		if (Tokens.Num() < Properties.Num())
		{
			++SkippedLineCount;
			continue;
		}

		float X = 0.0f;
		float Y = 0.0f;
		float Z = 0.0f;
		uint8 Red = 255;
		uint8 Green = 255;
		uint8 Blue = 255;

		if (!TryParseFloatToken(Tokens, XIndex, X) ||
			!TryParseFloatToken(Tokens, YIndex, Y) ||
			!TryParseFloatToken(Tokens, ZIndex, Z) ||
			!TryParseColorToken(Tokens, RedIndex, Red) ||
			!TryParseColorToken(Tokens, GreenIndex, Green) ||
			!TryParseColorToken(Tokens, BlueIndex, Blue))
		{
			++SkippedLineCount;
			continue;
		}

		FPointCloudPoint Point;
		Point.Position = FVector(X, Y, Z);
		Point.Color = FColor(Red, Green, Blue);
		OutPoints.Add(Point);
	}

	if (OutPoints.Num() == 0)
	{
		OutError = TEXT("no valid points were parsed");
		return false;
	}

	if (SkippedLineCount > 0 || OutPoints.Num() != DeclaredVertexCount)
	{
		OutError = FString::Printf(
			TEXT("declared %d vertices, parsed %d valid points, skipped %d lines"),
			DeclaredVertexCount,
			OutPoints.Num(),
			SkippedLineCount);
	}

	return true;
}

void APointCloudWorldActor::BuildChunksForPoints(const TArray<FPointCloudPoint>& Points, float InGridSize, TMap<FIntVector, FPointCloudChunk>& OutChunks)
{
	OutChunks.Reset();
	const float SafeGridSize = FMath::Max(1.0f, InGridSize);

	for (const FPointCloudPoint& Point : Points)
	{
		const FIntVector ChunkCoord(
			FMath::FloorToInt(Point.Position.X / SafeGridSize),
			FMath::FloorToInt(Point.Position.Y / SafeGridSize),
			FMath::FloorToInt(Point.Position.Z / SafeGridSize));

		FPointCloudChunk& Chunk = OutChunks.FindOrAdd(ChunkCoord);
		Chunk.ChunkCoord = ChunkCoord;
		Chunk.Points.Add(Point);
		Chunk.Bounds += Point.Position;
	}
}

FString APointCloudWorldActor::ResolvePointCloudPath(const FString& FilePath) const
{
	if (FPaths::IsRelative(FilePath))
	{
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir(), FilePath);
	}

	return FilePath;
}

void APointCloudWorldActor::CreateRuntimeComponents()
{
	if (!PointMesh)
	{
		UE_LOG(LogRobotPointCloud, Error, TEXT("PointMesh is null. Cannot create point cloud visualization."));
		return;
	}

	const FVector PointScale(PointSizeCm / 100.0f);
	const bool bShouldUsePointColors = bUsePointColors;
	const float SafeColorIntensity = FMath::Clamp(PointColorIntensity, 0.0f, 5.0f);
	UMaterialInterface* LoadedPointColorMaterial = nullptr;
	if (bShouldUsePointColors && !PointColorMaterial.IsNull())
	{
		LoadedPointColorMaterial = PointColorMaterial.LoadSynchronous();
		if (!LoadedPointColorMaterial)
		{
			UE_LOG(
				LogRobotPointCloud,
				Warning,
				TEXT("PointColorMaterial '%s' could not be loaded. RGB custom data will still be written, but the default mesh material will be used."),
				*PointColorMaterial.ToSoftObjectPath().ToString());
		}
	}

	for (const TPair<FIntVector, FPointCloudChunk>& Pair : LoadedChunks)
	{
		const FPointCloudChunk& Chunk = Pair.Value;

		UHierarchicalInstancedStaticMeshComponent* MeshComponent = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		MeshComponent->SetupAttachment(SceneRoot);
		MeshComponent->SetStaticMesh(PointMesh);
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComponent->SetGenerateOverlapEvents(false);
		MeshComponent->SetNumCustomDataFloats(bShouldUsePointColors ? 3 : 0);
		if (LoadedPointColorMaterial)
		{
			MeshComponent->SetMaterial(0, LoadedPointColorMaterial);
		}
		AddInstanceComponent(MeshComponent);
		MeshComponent->RegisterComponent();

		for (const FPointCloudPoint& Point : Chunk.Points)
		{
			FTransform InstanceTransform(FRotator::ZeroRotator, Point.Position, PointScale);
			const int32 InstanceIndex = MeshComponent->AddInstance(InstanceTransform);
			if (bShouldUsePointColors)
			{
				MeshComponent->SetCustomDataValue(InstanceIndex, 0, static_cast<float>(Point.Color.R) / 255.0f * SafeColorIntensity, false);
				MeshComponent->SetCustomDataValue(InstanceIndex, 1, static_cast<float>(Point.Color.G) / 255.0f * SafeColorIntensity, false);
				MeshComponent->SetCustomDataValue(InstanceIndex, 2, static_cast<float>(Point.Color.B) / 255.0f * SafeColorIntensity, false);
			}
		}

		if (bShouldUsePointColors)
		{
			MeshComponent->MarkRenderStateDirty();
		}

		UBoxComponent* CollisionComponent = NewObject<UBoxComponent>(this);
		CollisionComponent->SetupAttachment(SceneRoot);
		CollisionComponent->SetRelativeLocation(Chunk.Bounds.GetCenter());
		CollisionComponent->SetBoxExtent(Chunk.Bounds.GetExtent() + FVector(CollisionPaddingCm));
		CollisionComponent->SetCollisionObjectType(ECC_WorldStatic);
		ApplyCollisionModeToComponent(CollisionComponent, true);
		CollisionComponent->SetHiddenInGame(true);
		CollisionComponent->SetGenerateOverlapEvents(false);
		AddInstanceComponent(CollisionComponent);
		CollisionComponent->RegisterComponent();

		const int32 ComponentIndex = ChunkMeshComponents.Add(MeshComponent);
		ChunkCollisionComponents.Add(CollisionComponent);
		ChunkVisibilityStates.Add(true);
		ChunkComponentIndices.Add(Pair.Key, ComponentIndex);
	}
}
