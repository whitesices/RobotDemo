// Copyright Epic Games, Inc. All Rights Reserved.

#include "RobotDemoDebugHUD.h"

#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"
#include "MotionRecorderComponent.h"
#include "PointCloudWorldActor.h"
#include "SimpleMotionCharacter.h"

ARobotDemoDebugHUD::ARobotDemoDebugHUD()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ARobotDemoDebugHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!bShowPointCloudDebugHud || !Canvas)
	{
		return;
	}

	constexpr float PanelX = 24.0f;
	float Y = 28.0f;
	const float SafeTextScale = FMath::Clamp(TextScale, 0.5f, 2.0f);
	const float LineHeight = 17.0f * SafeTextScale;
	const FLinearColor HeaderColor(0.95f, 0.72f, 0.48f, 1.0f);
	const FLinearColor TextColor(0.92f, 0.92f, 0.88f, 1.0f);
	const FLinearColor MutedColor(0.68f, 0.72f, 0.72f, 1.0f);
	const FLinearColor WarningColor(1.0f, 0.45f, 0.35f, 1.0f);

	DrawHudLine(TEXT("RobotDemo PointCloud Debug HUD"), PanelX, Y, LineHeight, HeaderColor);

	UWorld* World = GetWorld();
	const float DeltaSeconds = World ? World->GetDeltaSeconds() : 0.0f;
	const float Fps = DeltaSeconds > SMALL_NUMBER ? 1.0f / DeltaSeconds : 0.0f;
	DrawHudLine(FString::Printf(TEXT("FPS: %.1f"), Fps), PanelX, Y, LineHeight, TextColor);

	const APointCloudWorldActor* PointCloudActor = FindPointCloudActor();
	if (!PointCloudActor)
	{
		DrawHudLine(TEXT("PointCloud: missing APointCloudWorldActor"), PanelX, Y, LineHeight, WarningColor);
		return;
	}

#if WITH_EDITOR
	const FString PointCloudActorName = PointCloudActor->GetActorLabel();
#else
	const FString PointCloudActorName = PointCloudActor->GetName();
#endif

	const FPointCloudRuntimeStats Stats = PointCloudActor->GetRuntimeStats();
	DrawHudLine(FString::Printf(TEXT("Actor: %s"), *PointCloudActorName), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(FString::Printf(TEXT("Points: %d"), Stats.LoadedPointCount), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(FString::Printf(TEXT("Chunks: %d visible / %d total"), Stats.VisibleChunkCount, Stats.LoadedChunkCount), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(
		Stats.bDistanceClippingActive
			? FString::Printf(TEXT("Clip: %.0f cm"), Stats.DistanceClipMaxDistanceCm)
			: FString(TEXT("Clip: Off")),
		PanelX,
		Y,
		LineHeight,
		Stats.bDistanceClippingActive ? HeaderColor : MutedColor);
	DrawHudLine(FString::Printf(TEXT("HISM Components: %d"), Stats.HismComponentCount), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(FString::Printf(TEXT("Collision Proxies: %d"), Stats.CollisionProxyCount), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(FString::Printf(TEXT("Grid: %.0f cm  Point: %.1f cm"), Stats.GridSizeCm, Stats.PointSizeCm), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(FString::Printf(TEXT("Load Time: %.2f ms"), Stats.LastLoadTimeMs), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(FString::Printf(TEXT("File Size: %s"), *FormatKilobytes(Stats.PointCloudFileSizeKB)), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(FString::Printf(TEXT("Est. Point Memory: %s"), *FormatKilobytes(Stats.EstimatedPointMemoryKB)), PanelX, Y, LineHeight, TextColor);
	DrawHudLine(
		FString::Printf(
			TEXT("File: %s"),
			Stats.LastLoadedFilePath.IsEmpty() ? TEXT("<none>") : *FPaths::GetCleanFilename(Stats.LastLoadedFilePath)),
		PanelX,
		Y,
		LineHeight,
		MutedColor);

	if (const ASimpleMotionCharacter* Character = FindMotionCharacter())
	{
		if (const UMotionRecorderComponent* Recorder = Character->GetMotionRecorderComponent())
		{
			const bool bIsRecording = Recorder->IsRecording();
			DrawHudLine(
				FString::Printf(
					TEXT("Recorder: %s  Frames: %d"),
					bIsRecording ? TEXT("ON") : TEXT("OFF"),
					Recorder->GetRecordedFrameCount()),
				PanelX,
				Y,
				LineHeight,
				bIsRecording ? HeaderColor : TextColor);
		}
	}
}

APointCloudWorldActor* ARobotDemoDebugHUD::FindPointCloudActor() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<APointCloudWorldActor> It(World); It; ++It)
	{
		return *It;
	}

	return nullptr;
}

ASimpleMotionCharacter* ARobotDemoDebugHUD::FindMotionCharacter() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ASimpleMotionCharacter> It(World); It; ++It)
	{
		return *It;
	}

	return nullptr;
}

void ARobotDemoDebugHUD::DrawHudLine(const FString& Text, float X, float& Y, float LineHeight, const FLinearColor& Color)
{
	const float SafeTextScale = FMath::Clamp(TextScale, 0.5f, 2.0f);
	const FLinearColor ShadowColor(0.02f, 0.02f, 0.02f, 0.95f);
	DrawText(Text, ShadowColor, X + 1.0f, Y + 1.0f, nullptr, SafeTextScale, false);
	DrawText(Text, Color, X, Y, nullptr, SafeTextScale, false);
	Y += LineHeight;
}

FString ARobotDemoDebugHUD::FormatKilobytes(float Kilobytes)
{
	if (Kilobytes >= 1024.0f)
	{
		return FString::Printf(TEXT("%.2f MB"), Kilobytes / 1024.0f);
	}

	return FString::Printf(TEXT("%.1f KB"), Kilobytes);
}
