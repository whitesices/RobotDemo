#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TrajectoryReplayActor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTrajectoryReplayActorLoadAndReplayTest,
	"RobotDemo.TrajectoryReplayActor.LoadAndReplayJsonl",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTrajectoryReplayActorLoadAndReplayTest::RunTest(const FString& Parameters)
{
	const FString OutputDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("TrajectoryReplay"));
	IFileManager::Get().MakeDirectory(*OutputDir, true);
	const FString JsonlPath = FPaths::Combine(OutputDir, TEXT("trajectory_replay_test.jsonl"));

	const FString JsonlText =
		TEXT("{\"timestamp\":0.0,\"world_location\":{\"x\":0.0,\"y\":0.0,\"z\":0.0},\"world_rotation\":{\"x\":0.0,\"y\":0.0,\"z\":0.0,\"w\":1.0},\"velocity\":{\"x\":0.0,\"y\":0.0,\"z\":0.0},\"speed\":0.0,\"movement_state\":\"Idle\",\"is_falling\":false,\"left_foot_contact\":true,\"right_foot_contact\":true}\n")
		TEXT("this is a malformed line and should be skipped\n")
		TEXT("{\"timestamp\":1.0,\"world_location\":{\"x\":100.0,\"y\":0.0,\"z\":50.0},\"world_rotation\":{\"x\":0.0,\"y\":0.0,\"z\":0.707106781,\"w\":0.707106781},\"velocity\":{\"x\":100.0,\"y\":0.0,\"z\":50.0},\"speed\":111.8,\"movement_state\":\"Run\",\"is_falling\":false,\"left_foot_contact\":false,\"right_foot_contact\":true}\n");

	TestTrue(TEXT("Test JSONL can be written"), FFileHelper::SaveStringToFile(JsonlText, *JsonlPath));

	ATrajectoryReplayActor* ReplayActor = NewObject<ATrajectoryReplayActor>();
	TestNotNull(TEXT("Replay actor can be constructed"), ReplayActor);
	TestNotNull(TEXT("Ghost mesh component exists"), ReplayActor->GetGhostMeshComponent());

	TestTrue(TEXT("JSONL trajectory loads"), ReplayActor->LoadJsonlTrajectory(JsonlPath));
	TestEqual(TEXT("Malformed line is skipped"), ReplayActor->GetLoadedFrameCount(), 2);
	TestEqual(TEXT("Replay duration"), ReplayActor->GetReplayDuration(), 1.0f);

	FVector SampleLocation = FVector::ZeroVector;
	FQuat SampleRotation = FQuat::Identity;
	TestTrue(TEXT("Can sample midpoint"), ReplayActor->EvaluateTrajectoryAtTime(0.5f, SampleLocation, SampleRotation));
	TestEqual(TEXT("Midpoint X"), SampleLocation.X, 50.0, 0.01);
	TestEqual(TEXT("Midpoint Z"), SampleLocation.Z, 25.0, 0.01);

	ReplayActor->Replay();
	TestTrue(TEXT("Replay is active"), ReplayActor->IsReplaying());
	ReplayActor->AdvanceReplayForTest(0.5f);
	TestEqual(TEXT("Current replay time"), ReplayActor->GetCurrentReplayTime(), 0.5f);
	TestEqual(TEXT("Ghost moved to midpoint"), ReplayActor->GetGhostMeshComponent()->GetRelativeLocation().X, 50.0, 0.01);

	ReplayActor->StopReplay();
	TestFalse(TEXT("Replay stopped"), ReplayActor->IsReplaying());
	ReplayActor->ClearReplay();
	TestEqual(TEXT("Replay cleared"), ReplayActor->GetLoadedFrameCount(), 0);

	return true;
}

#endif
