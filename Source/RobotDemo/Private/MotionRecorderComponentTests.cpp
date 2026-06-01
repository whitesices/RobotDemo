#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "MotionRecorderComponent.h"
#include "SimpleMotionCharacter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMotionRecorderComponentExportTest,
	"RobotDemo.MotionRecorderComponent.SampleAndExport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMotionRecorderComponentExportTest::RunTest(const FString& Parameters)
{
	ASimpleMotionCharacter* Character = NewObject<ASimpleMotionCharacter>();
	TestNotNull(TEXT("Character can be constructed"), Character);

	UMotionRecorderComponent* Recorder = Character->GetMotionRecorderComponent();
	TestNotNull(TEXT("Recorder exists on SimpleMotionCharacter"), Recorder);

	Recorder->ClearRecord();
	Recorder->SampleRateHz = 30.0f;
	Character->SetActorLocation(FVector(120.0f, -45.0f, 88.0f));
	Character->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));

	Recorder->StartRecord();
	TestTrue(TEXT("Recorder is recording"), Recorder->IsRecording());
	TestTrue(TEXT("Manual sample succeeds"), Recorder->CaptureSample());
	Recorder->StopRecord();

	TestFalse(TEXT("Recorder stopped"), Recorder->IsRecording());
	TestEqual(TEXT("One frame sampled"), Recorder->GetRecordedFrameCount(), 1);

	const FString OutputDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("MotionRecorder"));
	IFileManager::Get().MakeDirectory(*OutputDir, true);
	const FString JsonlPath = FPaths::Combine(OutputDir, TEXT("motion_test.jsonl"));
	const FString CsvPath = FPaths::Combine(OutputDir, TEXT("motion_test.csv"));

	TestTrue(TEXT("JSONL export succeeds"), Recorder->ExportJsonl(JsonlPath));
	TestTrue(TEXT("CSV export succeeds"), Recorder->ExportCsv(CsvPath));
	TestTrue(TEXT("Default JSONL export succeeds"), Recorder->ExportJsonl(TEXT("")));
	TestTrue(TEXT("Default CSV export succeeds"), Recorder->ExportCsv(TEXT("")));

	FString JsonlText;
	FString CsvText;
	TestTrue(TEXT("JSONL can be read"), FFileHelper::LoadFileToString(JsonlText, *JsonlPath));
	TestTrue(TEXT("CSV can be read"), FFileHelper::LoadFileToString(CsvText, *CsvPath));

	TestTrue(TEXT("JSONL contains timestamp"), JsonlText.Contains(TEXT("\"timestamp\"")));
	TestTrue(TEXT("JSONL contains world location"), JsonlText.Contains(TEXT("\"world_location\"")));
	TestTrue(TEXT("JSONL contains world rotation"), JsonlText.Contains(TEXT("\"world_rotation\"")));
	TestTrue(TEXT("JSONL contains movement state"), JsonlText.Contains(TEXT("\"movement_state\"")));
	TestTrue(TEXT("JSONL contains foot contacts"), JsonlText.Contains(TEXT("\"left_foot_contact\"")) && JsonlText.Contains(TEXT("\"right_foot_contact\"")));

	TestTrue(TEXT("CSV contains expected header"), CsvText.StartsWith(TEXT("timestamp,location_x,location_y,location_z,rotation_x,rotation_y,rotation_z,rotation_w,velocity_x,velocity_y,velocity_z,speed,movement_state,is_falling,left_foot_contact,right_foot_contact")));
	TestTrue(TEXT("CSV contains Idle movement state"), CsvText.Contains(TEXT("Idle")));

	return true;
}

#endif
