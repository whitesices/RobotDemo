// Copyright Epic Games, Inc. All Rights Reserved.

#include "RobotDemoEditorAutomationLibrary.h"

#if WITH_EDITOR

#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PointCloudWorldActor.h"
#include "RobotDemoGameMode.h"
#include "SimpleMotionCharacter.h"
#include "TrajectoryReplayActor.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogRobotDemoEditorAutomation, Log, All);

namespace
{
constexpr const TCHAR* MotionLabMapPath = TEXT("/Game/PointCloudMotionLab/Maps/L_PointCloudMotionLab");
constexpr const TCHAR* MotionLabReportName = TEXT("pointcloud_motion_lab_map_report.json");

void EnsureContentDirectories()
{
	const FString ContentRoot = FPaths::ProjectContentDir();
	IFileManager::Get().MakeDirectory(*FPaths::Combine(ContentRoot, TEXT("PointCloudMotionLab")), true);
	IFileManager::Get().MakeDirectory(*FPaths::Combine(ContentRoot, TEXT("PointCloudMotionLab"), TEXT("Maps")), true);
	IFileManager::Get().MakeDirectory(*FPaths::Combine(ContentRoot, TEXT("PointCloudMotionLab"), TEXT("UI")), true);
	IFileManager::Get().MakeDirectory(*FPaths::Combine(ContentRoot, TEXT("PointCloudMotionLab"), TEXT("Materials")), true);
}

void SetStringProperty(UObject* Object, const FName PropertyName, const FString& Value)
{
	if (FStrProperty* Property = FindFProperty<FStrProperty>(Object->GetClass(), PropertyName))
	{
		Property->SetPropertyValue_InContainer(Object, Value);
	}
	else
	{
		UE_LOG(LogRobotDemoEditorAutomation, Warning, TEXT("String property '%s' was not found on %s."), *PropertyName.ToString(), *GetNameSafe(Object));
	}
}

void SetBoolProperty(UObject* Object, const FName PropertyName, const bool bValue)
{
	if (FBoolProperty* Property = FindFProperty<FBoolProperty>(Object->GetClass(), PropertyName))
	{
		Property->SetPropertyValue_InContainer(Object, bValue);
	}
	else
	{
		UE_LOG(LogRobotDemoEditorAutomation, Warning, TEXT("Bool property '%s' was not found on %s."), *PropertyName.ToString(), *GetNameSafe(Object));
	}
}

void SetFloatProperty(UObject* Object, const FName PropertyName, const float Value)
{
	if (FFloatProperty* Property = FindFProperty<FFloatProperty>(Object->GetClass(), PropertyName))
	{
		Property->SetPropertyValue_InContainer(Object, Value);
	}
	else
	{
		UE_LOG(LogRobotDemoEditorAutomation, Warning, TEXT("Float property '%s' was not found on %s."), *PropertyName.ToString(), *GetNameSafe(Object));
	}
}

template <typename ActorType>
ActorType* SpawnActor(UWorld* World, const TCHAR* Label, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator)
{
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Name = MakeUniqueObjectName(World->PersistentLevel, ActorType::StaticClass(), FName(Label));
	SpawnParameters.OverrideLevel = World->PersistentLevel;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ActorType* Actor = World->SpawnActor<ActorType>(ActorType::StaticClass(), Location, Rotation, SpawnParameters);
	if (Actor)
	{
		Actor->SetActorLabel(Label);
	}
	return Actor;
}

bool WriteReport(UWorld* World, const FString& PointCloudFilePath, FString& OutReportPath)
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("map_package"), MotionLabMapPath);
	Root->SetStringField(TEXT("point_cloud_file"), PointCloudFilePath);
	Root->SetBoolField(TEXT("point_cloud_exists"), FPaths::FileExists(PointCloudFilePath));

	TArray<TSharedPtr<FJsonValue>> ActorValues;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		TSharedRef<FJsonObject> ActorObject = MakeShared<FJsonObject>();
		ActorObject->SetStringField(TEXT("label"), Actor->GetActorLabel());
		ActorObject->SetStringField(TEXT("name"), Actor->GetName());
		ActorObject->SetStringField(TEXT("class"), Actor->GetClass()->GetName());
		ActorValues.Add(MakeShared<FJsonValueObject>(ActorObject));
	}
	Root->SetArrayField(TEXT("actors"), ActorValues);
	Root->SetNumberField(TEXT("actor_count"), ActorValues.Num());

	FString ReportText;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ReportText);
	FJsonSerializer::Serialize(Root, Writer);

	const FString OutputDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("Round8"));
	IFileManager::Get().MakeDirectory(*OutputDir, true);
	OutReportPath = FPaths::Combine(OutputDir, MotionLabReportName);
	return FFileHelper::SaveStringToFile(ReportText, *OutReportPath);
}
}

#endif

bool URobotDemoEditorAutomationLibrary::CreatePointCloudMotionLabMap()
{
#if WITH_EDITOR
	EnsureContentDirectories();

	const FString PointCloudFilePath = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("pointcloud"), TEXT("simple_scene.ply")));

	if (!FPaths::FileExists(PointCloudFilePath))
	{
		UE_LOG(LogRobotDemoEditorAutomation, Error, TEXT("Point cloud file does not exist: %s"), *PointCloudFilePath);
		return false;
	}

	UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
	if (!World)
	{
		UE_LOG(LogRobotDemoEditorAutomation, Error, TEXT("Failed to create a blank editor map."));
		return false;
	}

	World->GetWorldSettings()->DefaultGameMode = ARobotDemoGameMode::StaticClass();

	APlayerStart* PlayerStart = SpawnActor<APlayerStart>(World, TEXT("RD_PlayerStart"), FVector(-500.0, 0.0, 120.0));
	ADirectionalLight* DirectionalLight = SpawnActor<ADirectionalLight>(World, TEXT("RD_DirectionalLight"), FVector(-500.0, -500.0, 900.0), FRotator(-45.0, -35.0, 0.0));
	ASkyLight* SkyLight = SpawnActor<ASkyLight>(World, TEXT("RD_SkyLight"), FVector(0.0, 0.0, 400.0));
	APointCloudWorldActor* PointCloudActor = SpawnActor<APointCloudWorldActor>(World, TEXT("RD_PointCloudWorld"), FVector::ZeroVector);
	ASimpleMotionCharacter* Character = SpawnActor<ASimpleMotionCharacter>(World, TEXT("RD_SimpleMotionCharacter"), FVector(-500.0, 0.0, 120.0));
	ATrajectoryReplayActor* ReplayActor = SpawnActor<ATrajectoryReplayActor>(World, TEXT("RD_TrajectoryReplayActor"), FVector(250.0, -300.0, 80.0));

	if (!PlayerStart || !DirectionalLight || !SkyLight || !PointCloudActor || !Character || !ReplayActor)
	{
		UE_LOG(LogRobotDemoEditorAutomation, Error, TEXT("Failed to spawn one or more required Round 8 actors."));
		return false;
	}

	SetStringProperty(PointCloudActor, TEXT("PointCloudFilePath"), PointCloudFilePath);
	SetBoolProperty(PointCloudActor, TEXT("bAutoLoadOnBeginPlay"), true);
	SetFloatProperty(PointCloudActor, TEXT("GridSize"), 300.0f);
	SetFloatProperty(PointCloudActor, TEXT("PointSizeCm"), 6.0f);
	SetFloatProperty(PointCloudActor, TEXT("CollisionPaddingCm"), 10.0f);

	Character->AutoPossessPlayer = EAutoReceiveInput::Player0;
	ReplayActor->PlayRate = 1.0f;

	World->MarkPackageDirty();
	World->PersistentLevel->MarkPackageDirty();

	if (!UEditorLoadingAndSavingUtils::SaveMap(World, MotionLabMapPath))
	{
		UE_LOG(LogRobotDemoEditorAutomation, Error, TEXT("Failed to save map: %s"), MotionLabMapPath);
		return false;
	}

	FString ReportPath;
	if (!WriteReport(World, PointCloudFilePath, ReportPath))
	{
		UE_LOG(LogRobotDemoEditorAutomation, Error, TEXT("Failed to write Round 8 report."));
		return false;
	}

	UE_LOG(LogRobotDemoEditorAutomation, Display, TEXT("Created %s and wrote report %s."), MotionLabMapPath, *ReportPath);
	return true;
#else
	return false;
#endif
}
