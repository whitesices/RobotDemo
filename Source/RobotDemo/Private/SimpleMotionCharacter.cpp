// Copyright Epic Games, Inc. All Rights Reserved.

#include "SimpleMotionCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/PackageName.h"
#include "MotionRecorderComponent.h"
#include "PointCloudWorldActor.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogRobotSimpleMotionCharacter, Log, All);

ASimpleMotionCharacter::ASimpleMotionCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	MovementComponent->bOrientRotationToMovement = true;
	MovementComponent->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	MovementComponent->JumpZVelocity = 520.0f;
	MovementComponent->AirControl = 0.35f;
	MovementComponent->MaxWalkSpeed = 420.0f;
	MovementComponent->MaxAcceleration = 1600.0f;
	MovementComponent->BrakingDecelerationWalking = 1800.0f;

	PointCloudClipDistancesCm = {600.0f, 1200.0f, 2400.0f};

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 420.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 55.0f, 70.0f);
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(RootComponent);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -2.0f));
	VisualMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.9f));

	if (FPackageName::DoesPackageExist(TEXT("/Engine/BasicShapes/Capsule")))
	{
		UStaticMesh* CapsuleMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Capsule.Capsule"));
		if (CapsuleMesh)
		{
			VisualMesh->SetStaticMesh(CapsuleMesh);
		}
	}

	if (!VisualMesh->GetStaticMesh())
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMeshFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (CylinderMeshFinder.Succeeded())
		{
			VisualMesh->SetStaticMesh(CylinderMeshFinder.Object);
			UE_LOG(LogRobotSimpleMotionCharacter, Log, TEXT("Using /Engine/BasicShapes/Cylinder.Cylinder as SimpleMotionCharacter visual mesh fallback."));
		}
		else
		{
			UE_LOG(LogRobotSimpleMotionCharacter, Warning, TEXT("Could not load a BasicShapes mesh for SimpleMotionCharacter."));
		}
	}

	MotionRecorderComponent = CreateDefaultSubobject<UMotionRecorderComponent>(TEXT("MotionRecorderComponent"));
}

void ASimpleMotionCharacter::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(
		LogRobotSimpleMotionCharacter,
		Log,
		TEXT("SimpleMotionCharacter ready. Location=%s Recorder=%s"),
		*GetActorLocation().ToCompactString(),
		MotionRecorderComponent ? TEXT("Valid") : TEXT("Missing"));
}

void ASimpleMotionCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!PlayerInputComponent)
	{
		UE_LOG(LogRobotSimpleMotionCharacter, Warning, TEXT("SetupPlayerInputComponent received null input component."));
		return;
	}

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ASimpleMotionCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ASimpleMotionCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ASimpleMotionCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ASimpleMotionCharacter::LookUp);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ACharacter::Jump);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ACharacter::StopJumping);
	PlayerInputComponent->BindAction(TEXT("CyclePointCloudClipDistance"), IE_Pressed, this, &ASimpleMotionCharacter::CyclePointCloudClipDistance);
}

void ASimpleMotionCharacter::MoveForward(float Value)
{
	if (Controller && !FMath::IsNearlyZero(Value))
	{
		const FRotator YawRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
		const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		AddMovementInput(Direction, Value);
	}
}

void ASimpleMotionCharacter::MoveRight(float Value)
{
	if (Controller && !FMath::IsNearlyZero(Value))
	{
		const FRotator YawRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
		const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(Direction, Value);
	}
}

void ASimpleMotionCharacter::Turn(float Value)
{
	if (!FMath::IsNearlyZero(Value))
	{
		AddControllerYawInput(Value);
	}
}

void ASimpleMotionCharacter::LookUp(float Value)
{
	if (!FMath::IsNearlyZero(Value))
	{
		AddControllerPitchInput(Value);
	}
}

void ASimpleMotionCharacter::SetTargetPointCloudActor(APointCloudWorldActor* InPointCloudActor)
{
	TargetPointCloudActor = InPointCloudActor;
}

void ASimpleMotionCharacter::CyclePointCloudClipDistance()
{
	APointCloudWorldActor* PointCloudActor = TargetPointCloudActor.Get();
	if (!IsValid(PointCloudActor))
	{
		TargetPointCloudActor = nullptr;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<APointCloudWorldActor> It(World); It; ++It)
			{
				PointCloudActor = *It;
				TargetPointCloudActor = PointCloudActor;
				break;
			}
		}
	}

	if (!IsValid(PointCloudActor))
	{
		PointCloudClipPresetIndex = INDEX_NONE;
		UE_LOG(LogRobotSimpleMotionCharacter, Warning, TEXT("Cannot cycle point cloud clipping: no APointCloudWorldActor found."));
		return;
	}

	if (PointCloudClipDistancesCm.Num() == 0)
	{
		PointCloudClipPresetIndex = INDEX_NONE;
		UE_LOG(LogRobotSimpleMotionCharacter, Warning, TEXT("Cannot cycle point cloud clipping: no clip distances configured."));
		return;
	}

	if (PointCloudClipPresetIndex == INDEX_NONE)
	{
		PointCloudClipPresetIndex = 0;
	}
	else
	{
		++PointCloudClipPresetIndex;
		if (PointCloudClipPresetIndex >= PointCloudClipDistancesCm.Num())
		{
			PointCloudClipPresetIndex = INDEX_NONE;
		}
	}

	if (PointCloudClipPresetIndex == INDEX_NONE)
	{
		PointCloudActor->SetAllChunksVisible();
		UE_LOG(LogRobotSimpleMotionCharacter, Log, TEXT("Point cloud distance clipping preset: Off."));
		return;
	}

	const float ClipDistance = FMath::Max(0.0f, PointCloudClipDistancesCm[PointCloudClipPresetIndex]);
	const FVector ClipCenter = FollowCamera ? FollowCamera->GetComponentLocation() : GetActorLocation();
	PointCloudActor->SetChunkVisibilityByDistance(ClipCenter, ClipDistance);
	UE_LOG(LogRobotSimpleMotionCharacter, Log, TEXT("Point cloud distance clipping preset: %.0f cm."), ClipDistance);
}
