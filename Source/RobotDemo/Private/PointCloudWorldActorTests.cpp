#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PointCloudWorldActor.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "HAL/FileManager.h"
#include "Engine/World.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPointCloudWorldActorParserTest,
	"RobotDemo.PointCloudWorldActor.ParseAndChunkAsciiPly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPointCloudWorldActorParserTest::RunTest(const FString& Parameters)
{
	const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("PointCloud"));
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString PlyPath = FPaths::Combine(TempDir, TEXT("test_scene.ply"));
	const FString PlyText =
		TEXT("ply\n")
		TEXT("format ascii 1.0\n")
		TEXT("element vertex 4\n")
		TEXT("property float x\n")
		TEXT("property float y\n")
		TEXT("property float z\n")
		TEXT("property uchar red\n")
		TEXT("property uchar green\n")
		TEXT("property uchar blue\n")
		TEXT("end_header\n")
		TEXT("0 0 0 255 0 0\n")
		TEXT("99 1 0 0 255 0\n")
		TEXT("101 0 0 0 0 255\n")
		TEXT("-101 0 5 255 255 255\n");

	TestTrue(TEXT("Test PLY file can be written"), FFileHelper::SaveStringToFile(PlyText, *PlyPath));

	TArray<FPointCloudPoint> Points;
	FString Error;
	TestTrue(TEXT("ASCII PLY parses"), APointCloudWorldActor::ParseAsciiPlyFile(PlyPath, Points, Error));
	TestEqual(TEXT("Parsed point count"), Points.Num(), 4);
	TestEqual(TEXT("First point color"), Points[0].Color, FColor::Red);

	TMap<FIntVector, FPointCloudChunk> Chunks;
	APointCloudWorldActor::BuildChunksForPoints(Points, 100.0f, Chunks);
	TestEqual(TEXT("Chunk count"), Chunks.Num(), 3);
	TestTrue(TEXT("Origin chunk exists"), Chunks.Contains(FIntVector(0, 0, 0)));
	TestTrue(TEXT("Positive X chunk exists"), Chunks.Contains(FIntVector(1, 0, 0)));
	TestTrue(TEXT("Negative X chunk exists"), Chunks.Contains(FIntVector(-2, 0, 0)));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPointCloudWorldActorRuntimeStatsTest,
	"RobotDemo.PointCloudWorldActor.RuntimeStats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPointCloudWorldActorRuntimeStatsTest::RunTest(const FString& Parameters)
{
#if WITH_EDITOR
	const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("PointCloudStats"));
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString PlyPath = FPaths::Combine(TempDir, TEXT("runtime_stats_scene.ply"));
	const FString FullPlyPath = FPaths::ConvertRelativePathToFull(PlyPath);
	const FString PlyText =
		TEXT("ply\n")
		TEXT("format ascii 1.0\n")
		TEXT("element vertex 3\n")
		TEXT("property float x\n")
		TEXT("property float y\n")
		TEXT("property float z\n")
		TEXT("property uchar red\n")
		TEXT("property uchar green\n")
		TEXT("property uchar blue\n")
		TEXT("end_header\n")
		TEXT("0 0 0 255 0 0\n")
		TEXT("400 0 0 0 255 0\n")
		TEXT("800 0 0 0 0 255\n");

	TestTrue(TEXT("Runtime stats PLY file can be written"), FFileHelper::SaveStringToFile(PlyText, *PlyPath));

	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Runtime stats test world is available"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Name = MakeUniqueObjectName(TestWorld->PersistentLevel, APointCloudWorldActor::StaticClass(), TEXT("RuntimeStatsPointCloudActor"));
	SpawnParameters.ObjectFlags |= RF_Transient;

	APointCloudWorldActor* PointCloudActor = TestWorld->SpawnActor<APointCloudWorldActor>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParameters);
	TestNotNull(TEXT("Point cloud actor can be spawned"), PointCloudActor);
	if (!PointCloudActor)
	{
		return false;
	}

	TestTrue(TEXT("Point cloud actor loads PLY for runtime stats"), PointCloudActor->LoadPointCloudFromFile(FullPlyPath));

	FPointCloudRuntimeStats Stats = PointCloudActor->GetRuntimeStats();
	TestEqual(TEXT("Loaded point count is tracked"), Stats.LoadedPointCount, 3);
	TestEqual(TEXT("Loaded chunk count is tracked"), Stats.LoadedChunkCount, 3);
	TestEqual(TEXT("Visible chunk count defaults to all chunks"), Stats.VisibleChunkCount, 3);
	TestEqual(TEXT("HISM component count matches chunks"), Stats.HismComponentCount, 3);
	TestEqual(TEXT("Collision proxy count matches chunks"), Stats.CollisionProxyCount, 3);
	TestTrue(TEXT("Point cloud file size is tracked"), Stats.PointCloudFileSizeKB > 0.0f);
	TestTrue(TEXT("Estimated point memory is tracked"), Stats.EstimatedPointMemoryKB > 0.0f);
	TestEqual(TEXT("Last loaded path is tracked"), Stats.LastLoadedFilePath, FullPlyPath);

	PointCloudActor->SetChunkVisibilityByDistance(FVector::ZeroVector, 150.0f);
	Stats = PointCloudActor->GetRuntimeStats();
	TestTrue(TEXT("Visible chunk count updates after distance filter"), Stats.VisibleChunkCount < Stats.LoadedChunkCount);

	PointCloudActor->ClearPointCloud();
	Stats = PointCloudActor->GetRuntimeStats();
	TestEqual(TEXT("Loaded point count resets"), Stats.LoadedPointCount, 0);
	TestEqual(TEXT("Loaded chunk count resets"), Stats.LoadedChunkCount, 0);
	TestEqual(TEXT("Visible chunk count resets"), Stats.VisibleChunkCount, 0);
	TestEqual(TEXT("HISM component count resets"), Stats.HismComponentCount, 0);
	TestEqual(TEXT("Collision proxy count resets"), Stats.CollisionProxyCount, 0);
	TestTrue(TEXT("Last loaded path resets"), Stats.LastLoadedFilePath.IsEmpty());

	PointCloudActor->Destroy();

	return true;
#else
	AddError(TEXT("Runtime stats test requires an editor world."));
	return false;
#endif
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPointCloudWorldActorColorCustomDataTest,
	"RobotDemo.PointCloudWorldActor.ColorCustomData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPointCloudWorldActorColorCustomDataTest::RunTest(const FString& Parameters)
{
#if WITH_EDITOR
	const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("PointCloudColor"));
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString PlyPath = FPaths::Combine(TempDir, TEXT("color_scene.ply"));
	const FString FullPlyPath = FPaths::ConvertRelativePathToFull(PlyPath);
	const FString PlyText =
		TEXT("ply\n")
		TEXT("format ascii 1.0\n")
		TEXT("element vertex 2\n")
		TEXT("property float x\n")
		TEXT("property float y\n")
		TEXT("property float z\n")
		TEXT("property uchar red\n")
		TEXT("property uchar green\n")
		TEXT("property uchar blue\n")
		TEXT("end_header\n")
		TEXT("0 0 0 255 0 0\n")
		TEXT("10 0 0 0 0 255\n");

	TestTrue(TEXT("Color test PLY file can be written"), FFileHelper::SaveStringToFile(PlyText, *PlyPath));

	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Color custom data test world is available"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Name = MakeUniqueObjectName(TestWorld->PersistentLevel, APointCloudWorldActor::StaticClass(), TEXT("ColorPointCloudActor"));
	SpawnParameters.ObjectFlags |= RF_Transient;

	APointCloudWorldActor* PointCloudActor = TestWorld->SpawnActor<APointCloudWorldActor>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParameters);
	TestNotNull(TEXT("Point cloud actor can be spawned for color test"), PointCloudActor);
	if (!PointCloudActor)
	{
		return false;
	}

	TestTrue(TEXT("Point cloud actor loads colored PLY"), PointCloudActor->LoadPointCloudFromFile(FullPlyPath));
	TestEqual(TEXT("Loaded colored point count"), PointCloudActor->GetRuntimeStats().LoadedPointCount, 2);

	TArray<UHierarchicalInstancedStaticMeshComponent*> HismComponents;
	PointCloudActor->GetComponents(HismComponents);
	TestEqual(TEXT("One HISM component is created for one color chunk"), HismComponents.Num(), 1);
	if (HismComponents.Num() != 1)
	{
		PointCloudActor->Destroy();
		return false;
	}

	const UHierarchicalInstancedStaticMeshComponent* HismComponent = HismComponents[0];
	TestEqual(TEXT("RGB uses three per-instance custom floats"), HismComponent->NumCustomDataFloats, 3);
	TestEqual(TEXT("Two instances write six custom data values"), HismComponent->PerInstanceSMCustomData.Num(), 6);

	if (HismComponent->PerInstanceSMCustomData.Num() >= 6)
	{
		TestEqual(TEXT("First point red R"), HismComponent->PerInstanceSMCustomData[0], 1.0f);
		TestEqual(TEXT("First point red G"), HismComponent->PerInstanceSMCustomData[1], 0.0f);
		TestEqual(TEXT("First point red B"), HismComponent->PerInstanceSMCustomData[2], 0.0f);
		TestEqual(TEXT("Second point blue R"), HismComponent->PerInstanceSMCustomData[3], 0.0f);
		TestEqual(TEXT("Second point blue G"), HismComponent->PerInstanceSMCustomData[4], 0.0f);
		TestEqual(TEXT("Second point blue B"), HismComponent->PerInstanceSMCustomData[5], 1.0f);
	}

	PointCloudActor->Destroy();

	return true;
#else
	AddError(TEXT("Color custom data test requires an editor world."));
	return false;
#endif
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPointCloudWorldActorCollisionModesTest,
	"RobotDemo.PointCloudWorldActor.CollisionModes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPointCloudWorldActorCollisionModesTest::RunTest(const FString& Parameters)
{
#if WITH_EDITOR
	const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("PointCloudCollision"));
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString PlyPath = FPaths::Combine(TempDir, TEXT("collision_scene.ply"));
	const FString FullPlyPath = FPaths::ConvertRelativePathToFull(PlyPath);
	const FString PlyText =
		TEXT("ply\n")
		TEXT("format ascii 1.0\n")
		TEXT("element vertex 3\n")
		TEXT("property float x\n")
		TEXT("property float y\n")
		TEXT("property float z\n")
		TEXT("property uchar red\n")
		TEXT("property uchar green\n")
		TEXT("property uchar blue\n")
		TEXT("end_header\n")
		TEXT("0 0 0 255 0 0\n")
		TEXT("400 0 0 0 255 0\n")
		TEXT("800 0 0 0 0 255\n");

	TestTrue(TEXT("Collision mode test PLY file can be written"), FFileHelper::SaveStringToFile(PlyText, *PlyPath));

	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Collision mode test world is available"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Name = MakeUniqueObjectName(TestWorld->PersistentLevel, APointCloudWorldActor::StaticClass(), TEXT("CollisionModePointCloudActor"));
	SpawnParameters.ObjectFlags |= RF_Transient;

	APointCloudWorldActor* PointCloudActor = TestWorld->SpawnActor<APointCloudWorldActor>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParameters);
	TestNotNull(TEXT("Point cloud actor can be spawned for collision mode test"), PointCloudActor);
	if (!PointCloudActor)
	{
		return false;
	}

	TestTrue(TEXT("Point cloud actor loads collision test PLY"), PointCloudActor->LoadPointCloudFromFile(FullPlyPath));
	TestEqual(TEXT("Default collision mode is disabled"), PointCloudActor->GetCollisionMode(), EPointCloudCollisionMode::Disabled);
	const FProperty* CollisionModeProperty = APointCloudWorldActor::StaticClass()->FindPropertyByName(TEXT("CollisionMode"));
	TestNotNull(TEXT("CollisionMode is reflected for details and Blueprint reads"), CollisionModeProperty);
	if (CollisionModeProperty)
	{
		TestTrue(TEXT("CollisionMode is visible to Blueprints"), CollisionModeProperty->HasAnyPropertyFlags(CPF_BlueprintVisible));
		TestTrue(TEXT("CollisionMode cannot bypass SetCollisionMode from Blueprint writes"), CollisionModeProperty->HasAnyPropertyFlags(CPF_BlueprintReadOnly));
	}

	TArray<UBoxComponent*> CollisionComponents;
	PointCloudActor->GetComponents(CollisionComponents);
	TestEqual(TEXT("One collision proxy is created per chunk"), CollisionComponents.Num(), 3);
	for (const UBoxComponent* CollisionComponent : CollisionComponents)
	{
		TestEqual(TEXT("Default collision proxy does not block movement"), CollisionComponent->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		TestEqual(TEXT("Disabled collision proxy ignores pawn channel"), CollisionComponent->GetCollisionResponseToChannel(ECC_Pawn), ECR_Ignore);
	}

	PointCloudActor->SetCollisionMode(EPointCloudCollisionMode::QueryOnly);
	TestEqual(TEXT("Collision mode switches to query only"), PointCloudActor->GetCollisionMode(), EPointCloudCollisionMode::QueryOnly);
	for (const UBoxComponent* CollisionComponent : CollisionComponents)
	{
		TestEqual(TEXT("Visible collision proxy uses QueryOnly"), CollisionComponent->GetCollisionEnabled(), ECollisionEnabled::QueryOnly);
		TestEqual(TEXT("QueryOnly collision proxy ignores pawn movement sweeps"), CollisionComponent->GetCollisionResponseToChannel(ECC_Pawn), ECR_Ignore);
		TestEqual(TEXT("QueryOnly collision proxy remains visible to visibility traces"), CollisionComponent->GetCollisionResponseToChannel(ECC_Visibility), ECR_Block);
	}

	PointCloudActor->SetCollisionMode(EPointCloudCollisionMode::BlockAll);
	TestEqual(TEXT("Collision mode switches to block all"), PointCloudActor->GetCollisionMode(), EPointCloudCollisionMode::BlockAll);
	for (const UBoxComponent* CollisionComponent : CollisionComponents)
	{
		TestEqual(TEXT("Visible collision proxy uses QueryAndPhysics"), CollisionComponent->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
		TestEqual(TEXT("BlockAll collision proxy blocks pawn movement sweeps"), CollisionComponent->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
	}

	PointCloudActor->SetChunkVisibilityByDistance(FVector::ZeroVector, 150.0f);
	int32 DisabledAfterVisibilityFilter = 0;
	int32 BlockingAfterVisibilityFilter = 0;
	for (const UBoxComponent* CollisionComponent : CollisionComponents)
	{
		if (CollisionComponent->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			++DisabledAfterVisibilityFilter;
		}
		if (CollisionComponent->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics)
		{
			++BlockingAfterVisibilityFilter;
		}
	}

	TestTrue(TEXT("Distance-hidden collision proxies are disabled"), DisabledAfterVisibilityFilter > 0);
	TestTrue(TEXT("Visible collision proxies keep BlockAll mode"), BlockingAfterVisibilityFilter > 0);

	PointCloudActor->SetCollisionMode(EPointCloudCollisionMode::QueryOnly);
	int32 DisabledAfterModeSwitch = 0;
	int32 QueryOnlyAfterModeSwitch = 0;
	for (const UBoxComponent* CollisionComponent : CollisionComponents)
	{
		if (CollisionComponent->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			++DisabledAfterModeSwitch;
		}
		if (CollisionComponent->GetCollisionEnabled() == ECollisionEnabled::QueryOnly)
		{
			++QueryOnlyAfterModeSwitch;
		}
	}

	TestTrue(TEXT("Distance-hidden proxies stay disabled after mode switches"), DisabledAfterModeSwitch > 0);
	TestTrue(TEXT("Visible proxies adopt the new mode after visibility filtering"), QueryOnlyAfterModeSwitch > 0);

	PointCloudActor->SetCollisionMode(EPointCloudCollisionMode::Disabled);
	for (const UBoxComponent* CollisionComponent : CollisionComponents)
	{
		TestEqual(TEXT("Disabled collision mode turns every proxy off"), CollisionComponent->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	}

	PointCloudActor->Destroy();

	return true;
#else
	AddError(TEXT("Collision mode test requires an editor world."));
	return false;
#endif
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPointCloudWorldActorDistanceClippingStateTest,
	"RobotDemo.PointCloudWorldActor.DistanceClippingState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPointCloudWorldActorDistanceClippingStateTest::RunTest(const FString& Parameters)
{
#if WITH_EDITOR
	const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("PointCloudClip"));
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString PlyPath = FPaths::Combine(TempDir, TEXT("clip_scene.ply"));
	const FString FullPlyPath = FPaths::ConvertRelativePathToFull(PlyPath);
	const FString PlyText =
		TEXT("ply\n")
		TEXT("format ascii 1.0\n")
		TEXT("element vertex 3\n")
		TEXT("property float x\n")
		TEXT("property float y\n")
		TEXT("property float z\n")
		TEXT("property uchar red\n")
		TEXT("property uchar green\n")
		TEXT("property uchar blue\n")
		TEXT("end_header\n")
		TEXT("0 0 0 255 0 0\n")
		TEXT("400 0 0 0 255 0\n")
		TEXT("900 0 0 0 0 255\n");

	TestTrue(TEXT("Distance clipping PLY file can be written"), FFileHelper::SaveStringToFile(PlyText, *PlyPath));

	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Distance clipping test world is available"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Name = MakeUniqueObjectName(TestWorld->PersistentLevel, APointCloudWorldActor::StaticClass(), TEXT("DistanceClipPointCloudActor"));
	SpawnParameters.ObjectFlags |= RF_Transient;

	APointCloudWorldActor* PointCloudActor = TestWorld->SpawnActor<APointCloudWorldActor>(FVector::ZeroVector, FRotator::ZeroRotator, SpawnParameters);
	TestNotNull(TEXT("Point cloud actor can be spawned for distance clipping test"), PointCloudActor);
	if (!PointCloudActor)
	{
		return false;
	}

	TestTrue(TEXT("Point cloud actor loads distance clipping test PLY"), PointCloudActor->LoadPointCloudFromFile(FullPlyPath));

	FPointCloudRuntimeStats Stats = PointCloudActor->GetRuntimeStats();
	TestEqual(TEXT("All chunks visible before clipping"), Stats.VisibleChunkCount, Stats.LoadedChunkCount);
	TestFalse(TEXT("Distance clipping starts inactive"), Stats.bDistanceClippingActive);
	TestEqual(TEXT("Distance clipping distance starts at zero"), Stats.DistanceClipMaxDistanceCm, 0.0f);
	TestFalse(TEXT("Actor reports clipping inactive"), PointCloudActor->IsDistanceClippingActive());
	TestEqual(TEXT("Actor clip distance starts at zero"), PointCloudActor->GetDistanceClipMaxDistanceCm(), 0.0f);

	PointCloudActor->SetChunkVisibilityByDistance(FVector::ZeroVector, 500.0f);
	Stats = PointCloudActor->GetRuntimeStats();
	TestTrue(TEXT("Distance clipping becomes active"), Stats.bDistanceClippingActive);
	TestEqual(TEXT("Clip distance is tracked"), Stats.DistanceClipMaxDistanceCm, 500.0f);
	TestTrue(TEXT("Distance clipping hides at least one chunk"), Stats.VisibleChunkCount < Stats.LoadedChunkCount);
	TestTrue(TEXT("Actor reports clipping active"), PointCloudActor->IsDistanceClippingActive());
	TestEqual(TEXT("Actor reports tracked clip distance"), PointCloudActor->GetDistanceClipMaxDistanceCm(), 500.0f);

	PointCloudActor->SetAllChunksVisible();
	Stats = PointCloudActor->GetRuntimeStats();
	TestEqual(TEXT("All chunks visible after reset"), Stats.VisibleChunkCount, Stats.LoadedChunkCount);
	TestFalse(TEXT("Distance clipping inactive after reset"), Stats.bDistanceClippingActive);
	TestEqual(TEXT("Clip distance resets to zero"), Stats.DistanceClipMaxDistanceCm, 0.0f);

	PointCloudActor->Destroy();
	return true;
#else
	AddError(TEXT("Distance clipping state test requires an editor world."));
	return false;
#endif
}

#endif
