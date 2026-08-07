// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/ParkourCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InteractiveGizmo.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/OverlapResult.h"

#define ECC_Traversable ECC_GameTraceChannel1

// Sets default values
AParkourCharacter::AParkourCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>("Camera Boom");
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->bUsePawnControlRotation = true;
	
	ParkourCamera = CreateDefaultSubobject<UCameraComponent>("Parkour Camera");
	ParkourCamera->SetupAttachment(CameraBoom);
	
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	bUseControllerRotationYaw = false;
	
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	
	MotionWarpingComponent = CreateDefaultSubobject<UMotionWarpingComponent>("MotionWarping");
}

// Called when the game starts or when spawned
void AParkourCharacter::BeginPlay()
{
	Super::BeginPlay();
	
	// Adding Mapping Context
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(ParkourIMC, 0);
		}
	}
	
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	UCharacterMovementComponent* Movement = GetCharacterMovement();
    
	DefaultCapsuleHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
	DefaultGroundFriction = Movement->GroundFriction;
	DefaultBrakingDeceleration = Movement->BrakingDecelerationWalking;
	DefaultMaxWalkSpeed = Movement->MaxWalkSpeed;
    
	// Store default mesh location
	DefaultMeshLocation = GetMesh()->GetRelativeLocation();
    
	// Initialize smoothing variables
	CurrentCapsuleHalfHeight = DefaultCapsuleHalfHeight;
	TargetCapsuleHalfHeight = DefaultCapsuleHalfHeight;
}
 
// Called every frame
void AParkourCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	
	if (bIsSliding)
	{
		UpdateSlide(DeltaTime);
	}
}

// Called to bind functionality to input
void AParkourCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	
	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EIC->BindAction(IA_Move, ETriggerEvent::Triggered, this, &AParkourCharacter::Move);
		EIC->BindAction(IA_Look, ETriggerEvent::Triggered, this, &AParkourCharacter::Look);
		
		EIC->BindAction(IA_Jump, ETriggerEvent::Started, this, &AParkourCharacter::StartJumping);
		EIC->BindAction(IA_Jump, ETriggerEvent::Triggered, this, &AParkourCharacter::TryGrabLedge);
		
		EIC->BindAction(IA_Sprint, ETriggerEvent::Started, this, &AParkourCharacter::StartSprint);
		EIC->BindAction(IA_Sprint, ETriggerEvent::Completed, this, &AParkourCharacter::StopSprint);
		
		EIC->BindAction(IA_Slide, ETriggerEvent::Started, this, &AParkourCharacter::StartSlide);
	}
}

void AParkourCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MoveVector = Value.Get<FVector2D>();
	
	if (Controller && !bIsSliding)
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		
		const FVector ForwardDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		
		AddMovementInput(ForwardDir, MoveVector.Y);
		AddMovementInput(RightDir, MoveVector.X);
	}
}

void AParkourCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookVector = Value.Get<FVector2D>();
	
	AddControllerYawInput(LookVector.X);
	AddControllerPitchInput(LookVector.Y);
}

void AParkourCharacter::StartJumping()
{
	//If FrontHit = True then Calculate Obstacle Dimension else jump.
	FHitResult FrontHit;
	if (ParkourTrace(FrontHit))
	{
		CalculateObstacleDimensions(FrontHit);
	}
	else
	{
		Jump();
	}
}

void AParkourCharacter::StartSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
}

void AParkourCharacter::StopSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

bool AParkourCharacter::ParkourTrace(FHitResult& OutFrontHit)
{
	//First trace is to detect a parkour object. 
	const FVector StartLoc = GetActorLocation();
	const FVector Forward = GetActorForwardVector();
	FVector EndLoc = StartLoc + (Forward * TraceDistance);
	
	FCollisionQueryParams CollisionParams;
	CollisionParams.AddIgnoredActor(this);
	
	bool bHit = GetWorld()->LineTraceSingleByChannel(OutFrontHit, StartLoc, EndLoc, ECC_Traversable, CollisionParams);
	
	return bHit;
}

void AParkourCharacter::CalculateObstacleDimensions(const FHitResult& FrontHit)
{
	FHitResult HeightHit;

	FCollisionQueryParams CollisionParams;
	CollisionParams.AddIgnoredActor(this);

	UWorld* World = GetWorld();

	const FVector Forward = GetActorForwardVector();

	// -------------------------
	// Find Top Of Obstacle
	// -------------------------

	FVector TraceStart = FrontHit.Location + Forward * 10.f + FVector(0, 0, 300.f);
	FVector TraceEnd   = FrontHit.Location + Forward * 10.f;

	bool bHit = World->LineTraceSingleByChannel(HeightHit, TraceStart, TraceEnd, ECC_Traversable, CollisionParams);
	
	if (!bHit)
	{
		return;
	}

	const FVector TopLocation = HeightHit.Location;
	const float ObstacleHeight = TopLocation.Z - GetActorLocation().Z;
	

	// -------------------------
	// Find Back Edge
	// -------------------------

	FVector LastTopHit = TopLocation;
	bool bFoundEdge = false;

	const float StepDistance = 20.f;
	const int32 MaxSteps = 3;
	
	for (int32 i = 1; i <= MaxSteps; i++)
	{
		// Move the trace forward incrementally across the top surface of the obstacle.
		FVector TestStart = TraceStart + Forward * (StepDistance * i);
		FVector TestEnd = TraceEnd + Forward * (StepDistance * i);

		FHitResult TestHit;

		bool bStillOnObstacle = World->LineTraceSingleByChannel(TestHit, TestStart, TestEnd, ECC_Traversable, CollisionParams);
		
		if (bStillOnObstacle)
		{
			LastTopHit = TestHit.Location;
		}
		else
		{
			// Use the last valid top surface location to determine a suitable landing spot.
			bFoundEdge = true;
			FindLandingSpot(LastTopHit, Forward, ObstacleHeight);
			break;
		}
	}

	if (!bFoundEdge)
	{
		UE_LOG(LogTemp, Warning, TEXT("ObstacleHeight: %.2f"), ObstacleHeight);
		if (ObstacleHeight < VaultMaxHeight)
		{
			ExecuteMantle(TopLocation, FrontHit.Normal);
		}
		else if (ObstacleHeight < ClimbMaxHeight)
		{
			FindClimbLedge(FrontHit);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("Too Tall"));
		}
		
		return;
	}

}

UAnimMontage* AParkourCharacter::SelectParkourAnimation(TArray<UAnimMontage*>& InVaultMontageIdle, TArray<UAnimMontage*>& InVaultMontageWalk, TArray<UAnimMontage*>& InVaultMontageRun)
{
	//Selecting parkour animation based on speed. 
	float Speed = GetVelocity().Size();
	
	const TArray<UAnimMontage*>* ChooserArray = &InVaultMontageIdle;
	if (Speed > 400.f)
	{
		ChooserArray = &InVaultMontageRun;
	}
	else if (Speed > 200.f)
	{
		ChooserArray = &InVaultMontageWalk;
	}
	
	if (ChooserArray->Num() == 0)
	{
		return nullptr;
	}
	
	int32 RandomIndex = FMath::RandRange(0, ChooserArray->Num() - 1);
	return (*ChooserArray)[RandomIndex];
}

void AParkourCharacter::ExecuteVault(FVector HandLoc, FVector LandLoc)
{
	UAnimMontage* SelectedMontage = SelectParkourAnimation(VaultMontageIdle, VaultMontageWalk, VaultMontageRun);
	if (!SelectedMontage)
		return;
	
	
	BeginParkourMovement(SelectedMontage, HandLoc, LandLoc, GetActorRotation());
}

void AParkourCharacter::ExecuteMantle(FVector LedgeLocation, FVector WallNormal)
{
	UAnimMontage* SelectedMontage = SelectParkourAnimation(MantleMontageIdle, MantleMontageWalk, MantleMontageRun);
	if (!SelectedMontage) return;

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	FRotator WallRotation = (-WallNormal).Rotation();

	// Find landing spot on top of obstacle - step forward from ledge
	FVector Forward = -WallNormal;
	FVector LandTraceStart = LedgeLocation + Forward * 25.f + FVector(0, 0, 50.f);
	FVector LandTraceEnd = LedgeLocation + Forward * 25.f - FVector(0, 0, 50.f);

	FHitResult LandHit;
	GetWorld()->LineTraceSingleByChannel(LandHit, LandTraceStart, LandTraceEnd, ECC_Traversable, Params);

	FVector LandLocation = LandHit.bBlockingHit ? LandHit.Location : LedgeLocation;

	BeginParkourMovement(SelectedMontage, LedgeLocation, LandLocation, WallRotation);
}

bool AParkourCharacter::IsLandingLocationValid(FVector LandLocation)
{
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	// ---------------> NEEDS TO BE FIXED ---------------> 
	FCollisionShape CapsuleShape = FCollisionShape::MakeCapsule(
		GetCapsuleComponent()->GetScaledCapsuleRadius(),
		GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
	);
	FVector CheckLocation = FVector(
		LandLocation.X,
		LandLocation.Y, 
		LandLocation.Z + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f
	);

	bool bBlocked = GetWorld()->OverlapBlockingTestByChannel(
		CheckLocation,
		FQuat::Identity,
		ECC_WorldStatic,
		CapsuleShape,
		Params
	);

	return !bBlocked;
}

void AParkourCharacter::FindLandingSpot(FVector EdgeLocation, FVector Forward, float ObstacleHeight)
{
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
    //Calculates landing position based on sprint speed.
	float Speed = GetVelocity().Size();
	
	float LandingDistance = FMath::GetMappedRangeValueClamped(
		FVector2D(0.f, SprintSpeed),
		FVector2D(40, 150),
		Speed
		);
	
	FVector LandingStart = EdgeLocation + Forward * LandingDistance + FVector(0, 0, 300.f);
	FVector LandingEnd   = EdgeLocation + Forward * LandingDistance - FVector(0, 0, 500.f);

	FHitResult LandingHit;
	bool bLanding = GetWorld()->LineTraceSingleByChannel(LandingHit, LandingStart, LandingEnd, ECC_WorldStatic, Params);
	
	if (!bLanding)
		return;
	
	FVector FinalLanding = LandingHit.Location;
	for (int32 i = 0; i < 5; i++)
	{
		if (IsLandingLocationValid(FinalLanding)) break;
		FinalLanding += Forward * 20.f;
	}
 
	if (ObstacleHeight < VaultMaxHeight)
	{
		ExecuteVault(EdgeLocation, FinalLanding);
	}
}

void AParkourCharacter::ExecuteClimb(FVector LedgeLocation, FVector WallNormal)
{
	UAnimMontage* SelectedMontage = ClimbMontage;
	if (!SelectedMontage) return;

	FRotator WallRotation = (-WallNormal).Rotation();
	FVector Forward = -WallNormal;

	// Landing is just on top of ledge, pulled slightly forward
	FVector LandLocation = LedgeLocation + Forward * 30.f + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	
	BeginParkourMovement(SelectedMontage, LedgeLocation, LandLocation, WallRotation);

}

void AParkourCharacter::FindClimbLedge(const FHitResult& FrontHit)
{
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	const FVector Forward = GetActorForwardVector();
	const float StepSize = 20.f;
	const int32 MaxSteps = 50;

	FVector LastHitLocation = FrontHit.Location;

	for (int32 i = 1; i <= MaxSteps; i++)
	{
		// Start behind the wall surface, trace forward into it
		FVector TraceStart = FrontHit.Location - Forward * 5.f + FVector(0, 0, StepSize * i);
		FVector TraceEnd   = FrontHit.Location + Forward * 20.f + FVector(0, 0, StepSize * i);

		FHitResult StepHit;
		bool bStillHitting = GetWorld()->LineTraceSingleByChannel(StepHit, TraceStart, TraceEnd, ECC_Traversable, Params);
		DebugParkourTrace(TraceStart, TraceEnd, bStillHitting);

		if (bStillHitting)
		{
			LastHitLocation = StepHit.Location;
		}
		else
		{
			// Wall ended — last hit was the edge
			FVector DownStart = LastHitLocation + FVector(0, 0, StepSize) + Forward * 10.f;
			FVector DownEnd   = LastHitLocation - FVector(0, 0, StepSize) + Forward * 10.f;

			FHitResult TopHit;
			bool bTopHit = GetWorld()->LineTraceSingleByChannel(TopHit, DownStart, DownEnd, ECC_Traversable, Params);
			DebugParkourTrace(DownStart, DownEnd, bTopHit);

			if (bTopHit)
			{
				float ArmReachOffset = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 1.65f;
				FVector AdjustedWarpTarget = TopHit.Location - FVector(0, 0, ArmReachOffset);
				UE_LOG(LogTemp, Warning, TEXT("FindClimbLedge: wall too tall"));
				ExecuteClimb(AdjustedWarpTarget, FrontHit.Normal);
			}
			return;
		}
	}
	bIsTraversing = false;
}

void AParkourCharacter::TryGrabLedge()
{
	// Only attempt a ledge grab while falling and not already traversing.
	if (!GetCharacterMovement()->IsFalling()) return;
	if (bIsTraversing) return;
	if (bIsTryingToGrabLedge) return;

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	const FVector Forward = GetActorForwardVector();
	const float CapsuleHalfHeight =
		GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	//----------------------------------------------------------------------
	// Initial wall trace at head height.
	//----------------------------------------------------------------------

	FVector TraceStart =
		GetActorLocation() +
		FVector(0.f, 0.f, CapsuleHalfHeight + 20.f);

	FVector TraceEnd =
		TraceStart +
		(Forward * TraceDistance);

	FHitResult WallHit;

	bool bHit = GetWorld()->LineTraceSingleByChannel(
		WallHit,
		TraceStart,
		TraceEnd,
		ECC_Traversable,
		Params);

	DebugParkourTrace(TraceStart, TraceEnd, bHit);

	if (!bHit)
	{
		return;
	}

	//----------------------------------------------------------------------
	// Check for enough clearance above the character.
	//----------------------------------------------------------------------

	const FVector BoxHalfSize(20.f, 20.f, 50.f);

	FHitResult ClearanceHit;

	bool bBlockedAbove = GetWorld()->SweepSingleByChannel(
		ClearanceHit,
		TraceStart,
		TraceStart + (FVector::UpVector * 200.f),
		FQuat::Identity,
		ECC_Visibility,
		FCollisionShape::MakeBox(BoxHalfSize),
		Params);

	if (bBlockedAbove)
	{
		return;
	}

	//----------------------------------------------------------------------
	// Walk the trace upwards until it no longer hits the wall.
	//----------------------------------------------------------------------

	const float HeightStep = 10.f;
	const float MaxLedgeHeight = 200.f;

	FHitResult LastValidHit;
	bool bFoundTop = false;

	for (float CurrentHeight = 0.f;
		 CurrentHeight <= MaxLedgeHeight;
		 CurrentHeight += HeightStep)
	{
		FVector CurrentStart =
			WallHit.Location -
			(Forward * 5.f) +
			(FVector::UpVector * CurrentHeight);

		FVector CurrentEnd =
			WallHit.Location +
			(Forward * 20.f) +
			(FVector::UpVector * CurrentHeight);

		FHitResult HeightHit;

		bool bStillHitting = GetWorld()->LineTraceSingleByChannel(
			HeightHit,
			CurrentStart,
			CurrentEnd,
			ECC_Traversable,
			Params);

		DebugParkourTrace(CurrentStart, CurrentEnd, bStillHitting);

		if (bStillHitting)
		{
			LastValidHit = HeightHit;
		}
		else
		{
			bFoundTop = true;
			break;
		}
	}

	if (!bFoundTop)
	{
		return;
	}

	//----------------------------------------------------------------------
	// Trace downward slightly in front of the ledge to find the top surface.
	//----------------------------------------------------------------------

	const float DownTraceHeight = 50.f;
	const float ForwardOffset = 10.f;

	FVector DownTraceStart =
		LastValidHit.Location +
		(FVector::UpVector * DownTraceHeight) +
		(Forward * ForwardOffset);

	FVector DownTraceEnd =
		LastValidHit.Location -
		(FVector::UpVector * DownTraceHeight) +
		(Forward * ForwardOffset);

	FHitResult TopHit;

	bool bTopHit = GetWorld()->LineTraceSingleByChannel(
		TopHit,
		DownTraceStart,
		DownTraceEnd,
		ECC_Traversable,
		Params);

	DebugParkourTrace(DownTraceStart, DownTraceEnd, bTopHit);

	if (!bTopHit)
	{
		return;
	}

	//----------------------------------------------------------------------
	// Valid ledge found.
	//----------------------------------------------------------------------

	bIsTryingToGrabLedge = true;
	bIsTraversing = true;

	GetCharacterMovement()->SetMovementMode(MOVE_Flying);

	GetCapsuleComponent()->SetCollisionResponseToChannel(
		ECC_WorldStatic,
		ECR_Ignore);

	//----------------------------------------------------------------------
	// Calculate the final hand position.
	//----------------------------------------------------------------------

	const float ArmReachOffset =
		GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 1.65f;

	FVector HandLocation =
		TopHit.ImpactPoint -
		FVector(0.f, 0.f, ArmReachOffset);

	// Slightly pull the target away from the wall.
	HandLocation -= Forward * 5.f;

	DrawDebugSphere(
		GetWorld(),
		HandLocation,
		10.f,
		12,
		FColor::Green,
		false,
		5.f);

	//----------------------------------------------------------------------
	// Face the wall while climbing.
	//----------------------------------------------------------------------

	FRotator GrabRotation =
		(-LastValidHit.ImpactNormal).Rotation();

	MotionWarpingComponent->AddOrUpdateWarpTargetFromLocationAndRotation(
		TEXT("HandPosition"),
		HandLocation,
		GrabRotation);

	//----------------------------------------------------------------------
	// Play the climb montage.
	//----------------------------------------------------------------------

	const float MontageLength =
		PlayAnimMontage(ClimbMontage);

	//----------------------------------------------------------------------
	// Reset traversal state once the montage has finished.
	//----------------------------------------------------------------------

	GetWorldTimerManager().SetTimer(
		VaultMovementTimer,
		[this]()
		{
			GetCapsuleComponent()->SetCollisionResponseToChannel(
				ECC_WorldStatic,
				ECR_Block);

			GetCharacterMovement()->SetMovementMode(
				MOVE_Walking);

			bIsTraversing = false;
			bIsTryingToGrabLedge = false;
		},
		MontageLength,
		false);
}

void AParkourCharacter::BeginParkourMovement(UAnimMontage* ParkourMontage, FVector HandLoc, FVector LandLoc, FRotator Rotation)
{
	if (!ParkourMontage)
		return;
	
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
	
	MotionWarpingComponent->AddOrUpdateWarpTargetFromLocationAndRotation(TEXT("HandPosition"), HandLoc, Rotation);
	MotionWarpingComponent->AddOrUpdateWarpTargetFromLocationAndRotation(TEXT("LandPosition"), LandLoc, Rotation);
	
	const float MontageLength = PlayAnimMontage(ParkourMontage);
	
	GetWorldTimerManager().SetTimer(VaultMovementTimer, [this]()
	{
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		bIsTraversing = false;
		bIsTryingToGrabLedge = false;
	}, MontageLength, false);
}


void AParkourCharacter::StartSlide()
{
	if (bIsSliding) return;
    
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement) return;
	if (!Movement->IsMovingOnGround()) return;
    
	FVector Velocity = Movement->Velocity;
	if (Velocity.Length() < MinSlideSpeed) return;
    
	bIsSliding = true;
    
	// Store current capsule height
	DefaultCapsuleHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    
	// Set targets for smooth transition
	TargetCapsuleHalfHeight = SlideCapsuleHalfHeight;
	CurrentCapsuleHalfHeight = DefaultCapsuleHalfHeight;
    
	// Smooth speed target
	float CurrentSpeed = Velocity.Length();
	TargetSlideSpeed = FMath::Max(CurrentSpeed + 200.f, SlideMaxSpeed);
	CurrentSlideSpeed = CurrentSpeed;
    
	// Modify movement parameters
	Movement->GroundFriction = 0.1f;
	Movement->BrakingDecelerationWalking = 0.f;
	Movement->MaxWalkSpeed = SlideMaxSpeed;
    
	// Add initial boost
	FVector BoostDirection = Velocity.GetSafeNormal();
	if (!BoostDirection.IsNearlyZero())
	{
		Movement->AddImpulse(BoostDirection * 300.f, true);
	}
}

void AParkourCharacter::UpdateSlide(float DeltaTime)
{
	if (!bIsSliding) return;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement) return;

	// Check if should stop
	if (!Movement->IsMovingOnGround() || Movement->Velocity.Size2D() < MinSlideExitSpeed)
	{
		StopSlide();
		return;
	}

	// === SMOOTH CAPSULE TRANSITION ===
	CurrentCapsuleHalfHeight = FMath::FInterpTo(
		CurrentCapsuleHalfHeight,
		TargetCapsuleHalfHeight,
		DeltaTime,
		CapsuleLerpSpeed
	);

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	float OldHeight = Capsule->GetUnscaledCapsuleHalfHeight();
	float HeightChange = OldHeight - CurrentCapsuleHalfHeight;

	Capsule->SetCapsuleHalfHeight(CurrentCapsuleHalfHeight);

	if (!FMath::IsNearlyZero(HeightChange, 0.01f))
	{
		AddActorWorldOffset(FVector(0.f, 0.f, -HeightChange), true);
	}

	// Mesh position
	float MeshOffset = -35.f;
	FVector TargetLocation = FVector(0.f, 0.f, MeshOffset);
	GetMesh()->SetRelativeLocation(FMath::VInterpTo(GetMesh()->GetRelativeLocation(), TargetLocation, DeltaTime, 20.f));

	// === PHYSICS ===
	FVector Velocity = Movement->Velocity;
	float Speed = Velocity.Size2D();

	// Get floor normal and slope info
	FVector FloorNormal = Movement->CurrentFloor.HitResult.ImpactNormal;
	float SlopeAngleDeg = FMath::RadiansToDegrees(
		FMath::Acos(FMath::Clamp(FVector::DotProduct(FloorNormal, FVector::UpVector), -1.f, 1.f)));
	float SlopeRad = FMath::DegreesToRadians(SlopeAngleDeg);

	// Determine slope direction (project gravity onto floor plane)
	FVector GravityDir = FVector::DownVector;
	FVector SlopeDirection = FVector::VectorPlaneProject(GravityDir, FloorNormal).GetSafeNormal();

	// Check if we're going uphill or downhill.
	// Uses a small negative threshold instead of 0.f so this doesn't flicker
	// between uphill/downhill classification on near-zero dot products.
	float DotWithSlope = FVector::DotProduct(Velocity.GetSafeNormal(), SlopeDirection);
	bool bIsGoingUphill = DotWithSlope < -0.15f;

	float GravityMag = FMath::Abs(GetWorld()->GetGravityZ()) * SlideGravityScale;

	// === SLOPE ACCELERATION ===
	FVector SlopeAccel = FVector::ZeroVector;

	if (SlopeAngleDeg > MinSlideSlopeAngle)
	{
		// Gravity component along slope
		float GravityComponent = GravityMag * FMath::Sin(SlopeRad);

		if (bIsGoingUphill)
		{
			// Uphill: gravity pulls you back DOWN the slope (deceleration).
			// Boosted above pure g*sin(theta) so uphill slides bleed off
			// speed noticeably instead of coasting for a long distance.
			SlopeAccel = SlopeDirection * GravityComponent * UphillSlopeDecelMultiplier;
		}
		else
		{
			// Downhill: gravity pulls you DOWN the slope (acceleration)
			SlopeAccel = SlopeDirection * GravityComponent;
		}
	}

	// === FRICTION (Constant, realistic friction) ===
	FVector FrictionDecel = FVector::ZeroVector;

	if (Speed > 10.f)
	{
		// Consistent friction coefficient for realistic feel
		float FrictionMagnitude = SlideFrictionCoefficient * GravityMag;

		// Slightly more friction on flat ground
		if (SlopeAngleDeg < MinSlideSlopeAngle)
		{
			// On shallow slopes (below the "real slope" threshold) we still
			// want meaningful deceleration when moving uphill, since
			// SlopeAccel is zero here and friction is the only thing
			// slowing the character down.
			FrictionMagnitude *= bIsGoingUphill ? 0.6f : 0.15f;
		}
		else
		{
			// On slopes, friction is proportional to normal force (cosine of slope angle)
			float NormalForce = FMath::Cos(SlopeRad);
			FrictionMagnitude *= NormalForce * 0.1f;
		}

		FrictionDecel = -Velocity.GetSafeNormal() * FrictionMagnitude;
	}

	// === DEDICATED UPHILL BRAKING ===
	// Independent of slope angle and the friction constants above (those are
	// tuned for a fast, far-sliding downhill/flat feel and are far too weak
	// to stop uphill motion in a reasonable time on their own). This is a
	// flat deceleration, always opposing velocity, applied only while going
	// uphill, so uphill slides reliably bleed off speed at a fixed rate no
	// matter how shallow the incline is.
	FVector UphillBrakeDecel = FVector::ZeroVector;
	if (bIsGoingUphill && Speed > 10.f)
	{
		UphillBrakeDecel = -Velocity.GetSafeNormal() * UphillBrakingDeceleration;
	}

	// === FORWARD ACCELERATION (Player input) ===
	FVector ForwardAccel = FVector::ZeroVector;

	// Get player input
	FVector InputVector = GetLastMovementInputVector();
	float InputMagnitude = InputVector.Size();

	if (InputMagnitude > 0.1f && !bIsGoingUphill)
	{
		// Only add input force when not going uphill
		// Reduced force on slopes to feel more realistic
		float InputForce = CurrentSlideSpeed * 2.0f;

		if (SlopeAngleDeg > MinSlideSlopeAngle)
		{
			// Less input influence on slopes
			InputForce *= 0.3f;
		}

		ForwardAccel = InputVector.GetSafeNormal() * InputForce;
	}

	// === APPLY VELOCITY ===
	FVector TotalAccel = SlopeAccel + FrictionDecel + ForwardAccel + UphillBrakeDecel;
	FVector NewVelocity = Velocity + TotalAccel * DeltaTime;

	// Clamp to max speed (only for downhill/flat)
	float NewSpeed = NewVelocity.Size2D();
	if (!bIsGoingUphill && NewSpeed > SlideMaxSpeed)
	{
		NewVelocity = NewVelocity.GetSafeNormal() * SlideMaxSpeed;
	}

	// Hard safety net: uphill speed must never increase, regardless of any
	// upstream misclassification, input, or slope edge case.
	if (bIsGoingUphill && NewSpeed > Speed)
	{
		NewVelocity = NewVelocity.GetSafeNormal() * Speed;
		NewSpeed = Speed;
	}

	// Speed deadzone to prevent micro-movement
	if (NewSpeed < 3.f)
	{
		NewVelocity = FVector::ZeroVector;
	}

	// If going uphill and speed is very low, stop sliding (realistic - you run out of momentum).
	if (bIsGoingUphill && NewSpeed < 30.f)
	{
		Movement->Velocity = FVector::ZeroVector;
		StopSlide();
		return;
	}

	// IMPORTANT FIX: previously this was
	//   Movement->Velocity = FMath::VInterpTo(Velocity, NewVelocity, DeltaTime, VelocityInterpSpeed);
	// NewVelocity is already the correctly-integrated result of this frame's
	// physics (gravity, friction, uphill braking, DeltaTime baked in via
	// TotalAccel * DeltaTime). Re-interpolating the actual movement velocity
	// toward it added a second, hidden layer of smoothing on top of already-
	// correct physics - if VelocityInterpSpeed was low, this diluted the
	// real deceleration every frame, making uphill slides decelerate in
	// extreme slow motion (looked like "climbing for a long time"). Apply
	// the computed result directly instead.
	Movement->Velocity = NewVelocity;
}

void AParkourCharacter::StopSlide()
{
	if (!bIsSliding) return;

	// Get current state
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	float CurrentHeight = Capsule->GetUnscaledCapsuleHalfHeight();

	// Mark as not sliding
	bIsSliding = false;

	// === CHECK IF CAN STAND UP ===
	float HeightDiff = DefaultCapsuleHalfHeight - CurrentHeight;
	bool bCanStand = true;

	if (HeightDiff > 0.1f)
	{
		FVector Start = GetActorLocation();
		FVector End = Start + FVector::UpVector * HeightDiff;

		FCollisionQueryParams Params;
		Params.AddIgnoredActor(this);
		Params.bTraceComplex = true;

		bCanStand = !GetWorld()->SweepTestByChannel(
			Start, End, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeCapsule(Capsule->GetUnscaledCapsuleRadius(), DefaultCapsuleHalfHeight),
			Params);

		if (!bCanStand)
		{
			// Can't stand up, stay in slide
			bIsSliding = true;
			return;
		}
	}

	// === RESTORE CAPSULE HEIGHT ===
	Capsule->SetCapsuleHalfHeight(DefaultCapsuleHalfHeight);

	// Move actor up to compensate for capsule growth
	if (HeightDiff > 0.1f)
	{
		AddActorWorldOffset(FVector(0.f, 0.f, HeightDiff), true);
	}

	// === RESTORE MESH TO DEFAULT POSITION ===
	GetMesh()->SetRelativeLocation(DefaultMeshLocation);

	// === RESTORE MOVEMENT PARAMETERS ===
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement)
	{
		Movement->GroundFriction = DefaultGroundFriction;
		Movement->BrakingDecelerationWalking = DefaultBrakingDeceleration;
		Movement->MaxWalkSpeed = DefaultMaxWalkSpeed;

		// Safety net: make sure no residual horizontal slide momentum
		// carries into normal walking, no matter which path called this
		// (physics threshold in UpdateSlide, or the anim notify).
		Movement->Velocity = FVector(0.f, 0.f, Movement->Velocity.Z);
	}
}

void AParkourCharacter::DebugParkourTrace(FVector Start, FVector End, bool bHit)
{
	FColor Color = bHit ? FColor::Green : FColor::Red;
    
	DrawDebugLine(GetWorld(), Start, End, Color, false, 5.f, 0, 2.f);
    
	if (bHit)
	{
		DrawDebugSphere(GetWorld(), End, 10.f, 12, Color, false, 5.f);
	}
}
