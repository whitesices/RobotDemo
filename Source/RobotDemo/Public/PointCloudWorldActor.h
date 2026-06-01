// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PointCloudTypes.h"
#include "PointCloudWorldActor.generated.h"

class UBoxComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class ROBOTDEMO_API APointCloudWorldActor : public AActor
{
	GENERATED_BODY()

public:
	APointCloudWorldActor();

	UFUNCTION(BlueprintCallable, Category = "Point Cloud")
	bool LoadPointCloudFromFile(const FString& FilePath);

	UFUNCTION(BlueprintCallable, Category = "Point Cloud")
	void ClearPointCloud();

	UFUNCTION(BlueprintCallable, Category = "Point Cloud")
	void SetChunkVisibilityByDistance(FVector CameraLocation, float MaxDistance);

	UFUNCTION(BlueprintCallable, Category = "Point Cloud")
	void SetAllChunksVisible();

	UFUNCTION(BlueprintCallable, Category = "Point Cloud|Collision")
	void SetCollisionMode(EPointCloudCollisionMode NewMode);

	UFUNCTION(BlueprintPure, Category = "Point Cloud|Collision")
	EPointCloudCollisionMode GetCollisionMode() const { return CollisionMode; }

	UFUNCTION(BlueprintPure, Category = "Point Cloud|Debug")
	bool IsDistanceClippingActive() const { return bDistanceClippingActive; }

	UFUNCTION(BlueprintPure, Category = "Point Cloud|Debug")
	float GetDistanceClipMaxDistanceCm() const { return DistanceClipMaxDistanceCm; }

	UFUNCTION(BlueprintPure, Category = "Point Cloud|Debug")
	FPointCloudRuntimeStats GetRuntimeStats() const;

	UFUNCTION(BlueprintPure, Category = "Point Cloud|Color")
	bool IsUsingPointColors() const { return bUsePointColors; }

	UFUNCTION(BlueprintPure, Category = "Point Cloud|Color")
	float GetPointColorIntensity() const { return PointColorIntensity; }

	static bool ParseAsciiPlyFile(const FString& FilePath, TArray<FPointCloudPoint>& OutPoints, FString& OutError);
	static void BuildChunksForPoints(const TArray<FPointCloudPoint>& Points, float InGridSize, TMap<FIntVector, FPointCloudChunk>& OutChunks);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Point Cloud")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Point Cloud")
	TObjectPtr<UStaticMeshComponent> EditorPreviewMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	FString PointCloudFilePath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud", meta = (ClampMin = "50.0"))
	float GridSize = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud", meta = (ClampMin = "1.0", ClampMax = "50.0"))
	float PointSizeCm = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud", meta = (ClampMin = "0.0"))
	float CollisionPaddingCm = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Point Cloud|Collision")
	EPointCloudCollisionMode CollisionMode = EPointCloudCollisionMode::Disabled;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	bool bAutoLoadOnBeginPlay = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	int32 MaxRecommendedPointCount = 20000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud")
	TObjectPtr<UStaticMesh> PointMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Color")
	bool bUsePointColors = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Color", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float PointColorIntensity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Point Cloud|Color")
	TSoftObjectPtr<UMaterialInterface> PointColorMaterial;

private:
	FString ResolvePointCloudPath(const FString& FilePath) const;
	void CreateRuntimeComponents();
	void ApplyCollisionModeToComponent(UBoxComponent* CollisionComponent, bool bVisible) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> ChunkMeshComponents;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBoxComponent>> ChunkCollisionComponents;

	TArray<bool> ChunkVisibilityStates;
	TMap<FIntVector, FPointCloudChunk> LoadedChunks;
	TMap<FIntVector, int32> ChunkComponentIndices;
	int32 LoadedPointCount = 0;
	int32 VisibleChunkCount = 0;
	bool bDistanceClippingActive = false;
	float DistanceClipMaxDistanceCm = 0.0f;
	float LastLoadTimeMs = 0.0f;
	float PointCloudFileSizeKB = 0.0f;
	float EstimatedPointMemoryKB = 0.0f;
	FString LastResolvedPointCloudPath;
};
