#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SimpleMotionCharacter.h"
#include "MotionRecorderComponent.h"
#include "PointCloudWorldActor.h"
#include "RobotDemoGameMode.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSimpleMotionCharacterDefaultsTest,
	"RobotDemo.SimpleMotionCharacter.DefaultComponents",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimpleMotionCharacterDefaultsTest::RunTest(const FString& Parameters)
{
	ASimpleMotionCharacter* Character = NewObject<ASimpleMotionCharacter>();
	TestNotNull(TEXT("Character can be constructed"), Character);

	TestNotNull(TEXT("Camera boom exists"), Character->GetCameraBoom());
	TestNotNull(TEXT("Follow camera exists"), Character->GetFollowCamera());
	TestNotNull(TEXT("Visual mesh exists"), Character->GetVisualMesh());
	TestNotNull(TEXT("Visual mesh asset exists"), Character->GetVisualMesh()->GetStaticMesh().Get());
	TestNotNull(TEXT("Motion recorder component exists"), Character->GetMotionRecorderComponent());
	TestTrue(
		TEXT("Motion recorder component has expected type"),
		Character->GetMotionRecorderComponent()->IsA<UMotionRecorderComponent>());

	const TArray<float> ClipDistances = Character->GetPointCloudClipDistancesCm();
	TestEqual(TEXT("Default point cloud clip preset count"), ClipDistances.Num(), 3);
	if (ClipDistances.Num() == 3)
	{
		TestEqual(TEXT("Near clip distance"), ClipDistances[0], 600.0f);
		TestEqual(TEXT("Mid clip distance"), ClipDistances[1], 1200.0f);
		TestEqual(TEXT("Far clip distance"), ClipDistances[2], 2400.0f);
	}
	TestFalse(TEXT("Clip cycling starts inactive"), Character->IsPointCloudDistanceClippingActive());
	AddExpectedError(TEXT("Cannot cycle point cloud clipping: no APointCloudWorldActor found."), EAutomationExpectedErrorFlags::Contains, 1);
	Character->CyclePointCloudClipDistance();
	TestFalse(TEXT("Clip cycling remains inactive when no point cloud actor exists"), Character->IsPointCloudDistanceClippingActive());

	Character->MoveForward(1.0f);
	Character->MoveRight(1.0f);
	Character->Turn(10.0f);
	Character->LookUp(-5.0f);

	ARobotDemoGameMode* GameMode = NewObject<ARobotDemoGameMode>();
	TestNotNull(TEXT("RobotDemo game mode can be constructed"), GameMode);
	TestEqual(TEXT("Default pawn class is SimpleMotionCharacter"), GameMode->DefaultPawnClass.Get(), ASimpleMotionCharacter::StaticClass());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSimpleMotionCharacterPointCloudClipCycleTest,
	"RobotDemo.SimpleMotionCharacter.PointCloudClipCycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimpleMotionCharacterPointCloudClipCycleTest::RunTest(const FString& Parameters)
{
#if WITH_EDITOR
	const FString TempDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("CharacterClipCycle"));
	IFileManager::Get().MakeDirectory(*TempDir, true);

	const FString PlyPath = FPaths::Combine(TempDir, TEXT("character_clip_scene.ply"));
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
		TEXT("700 0 0 0 255 0\n")
		TEXT("1400 0 0 0 0 255\n");

	TestTrue(TEXT("Character clip cycle PLY file can be written"), FFileHelper::SaveStringToFile(PlyText, *PlyPath));

	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Character clip cycle test world is available"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	FActorSpawnParameters PointCloudSpawnParameters;
	PointCloudSpawnParameters.Name = MakeUniqueObjectName(TestWorld->PersistentLevel, APointCloudWorldActor::StaticClass(), TEXT("CharacterClipPointCloudActor"));
	PointCloudSpawnParameters.ObjectFlags |= RF_Transient;

	APointCloudWorldActor* PointCloudActor = TestWorld->SpawnActor<APointCloudWorldActor>(FVector::ZeroVector, FRotator::ZeroRotator, PointCloudSpawnParameters);
	TestNotNull(TEXT("Point cloud actor can be spawned for character clip cycle test"), PointCloudActor);
	if (!PointCloudActor)
	{
		return false;
	}

	TestTrue(TEXT("Point cloud actor loads character clip cycle PLY"), PointCloudActor->LoadPointCloudFromFile(FullPlyPath));
	TestEqual(TEXT("Character clip cycle test has three chunks"), PointCloudActor->GetRuntimeStats().LoadedChunkCount, 3);

	FActorSpawnParameters CharacterSpawnParameters;
	CharacterSpawnParameters.Name = MakeUniqueObjectName(TestWorld->PersistentLevel, ASimpleMotionCharacter::StaticClass(), TEXT("CharacterClipSimpleMotionCharacter"));
	CharacterSpawnParameters.ObjectFlags |= RF_Transient;

	ASimpleMotionCharacter* Character = TestWorld->SpawnActor<ASimpleMotionCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, CharacterSpawnParameters);
	TestNotNull(TEXT("Character can be spawned for point cloud clip cycle test"), Character);
	if (!Character)
	{
		PointCloudActor->Destroy();
		return false;
	}

	Character->SetTargetPointCloudActor(PointCloudActor);
	TestEqual(TEXT("Character stores explicit point cloud target"), Character->GetTargetPointCloudActor(), PointCloudActor);

	Character->CyclePointCloudClipDistance();
	FPointCloudRuntimeStats Stats = PointCloudActor->GetRuntimeStats();
	const int32 NearVisibleChunkCount = Stats.VisibleChunkCount;
	TestTrue(TEXT("Near clip activates actor clipping"), Stats.bDistanceClippingActive);
	TestEqual(TEXT("Near clip distance"), Stats.DistanceClipMaxDistanceCm, 600.0f);
	TestTrue(TEXT("Near clip hides at least one chunk"), NearVisibleChunkCount < Stats.LoadedChunkCount);
	TestTrue(TEXT("Character reports active clipping after near cycle"), Character->IsPointCloudDistanceClippingActive());

	Character->CyclePointCloudClipDistance();
	Stats = PointCloudActor->GetRuntimeStats();
	const int32 MidVisibleChunkCount = Stats.VisibleChunkCount;
	TestTrue(TEXT("Mid clip remains active"), Stats.bDistanceClippingActive);
	TestEqual(TEXT("Mid clip distance"), Stats.DistanceClipMaxDistanceCm, 1200.0f);
	TestTrue(TEXT("Mid clip shows at least as many chunks as near"), MidVisibleChunkCount >= NearVisibleChunkCount);

	Character->CyclePointCloudClipDistance();
	Stats = PointCloudActor->GetRuntimeStats();
	TestTrue(TEXT("Far clip remains active"), Stats.bDistanceClippingActive);
	TestEqual(TEXT("Far clip distance"), Stats.DistanceClipMaxDistanceCm, 2400.0f);
	TestEqual(TEXT("Far clip shows all test chunks"), Stats.VisibleChunkCount, Stats.LoadedChunkCount);

	Character->CyclePointCloudClipDistance();
	Stats = PointCloudActor->GetRuntimeStats();
	TestFalse(TEXT("Fourth cycle disables actor clipping"), Stats.bDistanceClippingActive);
	TestEqual(TEXT("Fourth cycle resets actor clip distance"), Stats.DistanceClipMaxDistanceCm, 0.0f);
	TestEqual(TEXT("Fourth cycle restores all chunks"), Stats.VisibleChunkCount, Stats.LoadedChunkCount);
	TestFalse(TEXT("Character reports inactive clipping after off cycle"), Character->IsPointCloudDistanceClippingActive());

	Character->Destroy();
	PointCloudActor->Destroy();
	return true;
#else
	AddError(TEXT("Point cloud clip cycle test requires an editor world."));
	return false;
#endif
}

#endif
