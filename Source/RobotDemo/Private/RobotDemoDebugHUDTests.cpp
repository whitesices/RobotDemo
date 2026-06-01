#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "RobotDemoDebugHUD.h"
#include "RobotDemoGameMode.h"
#include "SimpleMotionCharacter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRobotDemoDebugHUDDefaultsTest,
	"RobotDemo.DebugHUD.DefaultsAndGameModeWiring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRobotDemoDebugHUDDefaultsTest::RunTest(const FString& Parameters)
{
	ARobotDemoDebugHUD* DebugHUD = NewObject<ARobotDemoDebugHUD>();
	TestNotNull(TEXT("Debug HUD can be constructed"), DebugHUD);
	TestTrue(TEXT("Debug HUD is visible by default"), DebugHUD->bShowPointCloudDebugHud);
	TestEqual(TEXT("Debug HUD default text scale"), DebugHUD->TextScale, 1.0f);

	ARobotDemoGameMode* GameMode = NewObject<ARobotDemoGameMode>();
	TestNotNull(TEXT("GameMode can be constructed"), GameMode);
	TestEqual(TEXT("Default pawn class remains SimpleMotionCharacter"), GameMode->DefaultPawnClass.Get(), ASimpleMotionCharacter::StaticClass());
	TestEqual(TEXT("HUD class is RobotDemoDebugHUD"), GameMode->HUDClass.Get(), ARobotDemoDebugHUD::StaticClass());

	return true;
}

#endif
