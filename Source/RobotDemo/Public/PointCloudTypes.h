// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PointCloudTypes.generated.h"

USTRUCT(BlueprintType)
struct FPointCloudPoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	FVector Position = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	FColor Color = FColor::White;
};

USTRUCT(BlueprintType)
struct FPointCloudChunk
{
	GENERATED_BODY()

	FPointCloudChunk()
		: ChunkCoord(FIntVector::ZeroValue)
		, Bounds(EForceInit::ForceInit)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	FIntVector ChunkCoord;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	FBox Bounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	TArray<FPointCloudPoint> Points;
};

UENUM(BlueprintType)
enum class EPointCloudCollisionMode : uint8
{
	Disabled UMETA(DisplayName = "Disabled"),
	QueryOnly UMETA(DisplayName = "Query Only"),
	BlockAll UMETA(DisplayName = "Block All")
};

USTRUCT(BlueprintType)
struct FPointCloudRuntimeStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	int32 LoadedPointCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	int32 LoadedChunkCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	int32 VisibleChunkCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	bool bDistanceClippingActive = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	float DistanceClipMaxDistanceCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	int32 HismComponentCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	int32 CollisionProxyCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	float GridSizeCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	float PointSizeCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	float LastLoadTimeMs = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	float PointCloudFileSizeKB = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	float EstimatedPointMemoryKB = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Debug")
	FString LastLoadedFilePath;
};
