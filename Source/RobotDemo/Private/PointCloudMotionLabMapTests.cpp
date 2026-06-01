#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "RobotDemoEditorAutomationLibrary.h"

#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPointCloudMotionLabMapCreationTest,
	"RobotDemo.PointCloudMotionLab.CreateMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPointCloudMotionLabMapCreationTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("PointCloud Motion Lab map can be created"), URobotDemoEditorAutomationLibrary::CreatePointCloudMotionLabMap());

	const FString MapFilename = FPackageName::LongPackageNameToFilename(
		TEXT("/Game/PointCloudMotionLab/Maps/L_PointCloudMotionLab"),
		FPackageName::GetMapPackageExtension());
	TestTrue(TEXT("Saved map file exists"), FPaths::FileExists(MapFilename));

	const FString ReportPath = FPaths::Combine(
		FPaths::ProjectSavedDir(),
		TEXT("Automation"),
		TEXT("Round8"),
		TEXT("pointcloud_motion_lab_map_report.json"));
	TestTrue(TEXT("Round 8 report exists"), FPaths::FileExists(ReportPath));

	return true;
}

#endif
