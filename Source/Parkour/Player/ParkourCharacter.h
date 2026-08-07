// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InputActionValue.h"
#include "GameFramework/Character.h"
#include "MotionWarpingComponent.h"
#include "ParkourCharacter.generated.h"


class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
class UCameraComponent;

UCLASS()
class PARKOUR_API AParkourCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AParkourCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public: 
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
private:
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputMappingContext* ParkourIMC;
	
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* IA_Move;
	
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* IA_Look;
	
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* IA_Jump;
	
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* IA_Sprint;
	
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* IA_Slide;
	
	UPROPERTY(EditAnywhere, Category="Movement")
	float WalkSpeed = 400.f;
	
	UPROPERTY(EditAnywhere, Category="Movement")
	float SprintSpeed = 600.f;
	
	UPROPERTY(EditAnywhere, Category = "Components")
	USpringArmComponent* CameraBoom;
	
	UPROPERTY(EditAnywhere, Category = "Components")
	UCameraComponent* ParkourCamera;
	
	UPROPERTY(EditAnywhere, Category = "Components")
	UMotionWarpingComponent* MotionWarpingComponent;
	
	UPROPERTY(EditAnywhere, Category = "Animation")
	TArray<UAnimMontage*> VaultMontageIdle;
	
	UPROPERTY(EditAnywhere, Category = "Animation")
	TArray<UAnimMontage*> VaultMontageWalk;
	
	UPROPERTY(EditAnywhere, Category = "Animation")
	TArray<UAnimMontage*> VaultMontageRun;
	
	float TraceDistance = 200;
	float VaultMaxHeight = 50.f;
	FTimerHandle VaultMovementTimer;
	
	UPROPERTY(EditAnywhere, Category = "Animation")
	TArray<UAnimMontage*> MantleMontageIdle;
	
	UPROPERTY(EditAnywhere, Category = "Animation")
	TArray<UAnimMontage*> MantleMontageWalk;
	
	UPROPERTY(EditAnywhere, Category = "Animation")
	TArray<UAnimMontage*> MantleMontageRun;
	
	UPROPERTY(EditAnywhere, Category = "Animation")
	UAnimMontage*  ClimbMontage;
	
	UPROPERTY(EditAnywhere, Category="Animations")
	UAnimMontage* FallGrabMontage;
	
	UPROPERTY(EditAnywhere, Category="Parkour")
	float ClimbMaxHeight = 161.f;
	
	UPROPERTY()
	float LedgeCheckTimer = 0.f;
	
protected:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	void StartJumping();
	
	void StartSprint();
	void StopSprint();
	
	bool bIsTraversing = false;
	
	bool ParkourTrace(FHitResult& OutFrontHit);
	void CalculateObstacleDimensions(const FHitResult& FrontHit);
	
	UAnimMontage* SelectParkourAnimation(TArray<UAnimMontage*>& InVaultMontageIdle, TArray<UAnimMontage*>& InVaultMontageWalk, TArray<UAnimMontage*>& InVaultMontageRun);
	
	void ExecuteVault(FVector HandLoc, FVector LandLoc);
	void ExecuteMantle(FVector LedgeLocation, FVector WallNormal);
	
	bool IsLandingLocationValid(FVector LandLocation);
	void FindLandingSpot(FVector EdgeLocation, FVector Forward, float ObstacleHeight);
	
	void ExecuteClimb(FVector LedgeLocation, FVector WallNormal);
	
	void FindClimbLedge(const FHitResult& FrontHit);
	bool bIsTryingToGrabLedge = false;
	void TryGrabLedge();
	
	void BeginParkourMovement(UAnimMontage* ParkourMontage, FVector HandLoc, FVector LandLoc, FRotator Rotation);
	
  // === SLIDE PROPERTIES ===
    
    // Core slide parameters
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Parameters")
    float SlideMaxSpeed = 1200.f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Parameters")
    float SlideAcceleration = 4000.f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Parameters")
    float SlideFrictionCoefficient = 0.5f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Parameters")
    float SlideGravityScale = 2.0f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Parameters")
    float MinSlideSpeed = 200.f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Parameters")
    float SlideCapsuleHalfHeight = 30.f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Parameters")
    float MinSlideSlopeAngle = 15.f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Parameters")
    float MinSlideExitSpeed = 200.f;

    // Smooth transition properties
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Smoothing")
    float CapsuleLerpSpeed = 15.f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Smoothing")
    float SpeedLerpSpeed = 8.f;
    
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Smoothing")
    float VelocityInterpSpeed = 10.f;

    // === SLIDE STATE ===
    
    UPROPERTY(BlueprintReadOnly, Category = "Slide")
    bool bIsSliding = false;
    
    UPROPERTY(BlueprintReadOnly, Category = "Slide")
    float DefaultCapsuleHalfHeight = 0.f;
    
    // Smooth transition variables
    UPROPERTY(BlueprintReadOnly, Category = "Slide")
    float CurrentCapsuleHalfHeight = 0.f;
    
    UPROPERTY(BlueprintReadOnly, Category = "Slide")
    float TargetCapsuleHalfHeight = 0.f;
    
    UPROPERTY(BlueprintReadOnly, Category = "Slide")
    float CurrentSlideSpeed = 0.f;
    
    UPROPERTY(BlueprintReadOnly, Category = "Slide")
    float TargetSlideSpeed = 0.f;

    // Default movement values (for restoration)
    float DefaultGroundFriction = 0.f;
    float DefaultBrakingDeceleration = 0.f;
    float DefaultMaxWalkSpeed = 400.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parkour|Slide")
	float UphillSlopeDecelMultiplier = 1.5f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Parkour|Slide")
	float UphillBrakingDeceleration = 400.f;
	
	FVector DefaultMeshLocation;
    void UpdateMeshPos();
public:
	void StartSlide();
	void UpdateSlide(float DeltaTime);
	void StopSlide();
	
public:
	// Getters
	UFUNCTION(BlueprintCallable, Category = "Slide")
	bool IsSliding() const { return bIsSliding; }
    
	UFUNCTION(BlueprintCallable, Category = "Slide")
	float GetSlideSpeed() const { return CurrentSlideSpeed; }
	
	/////////////////////////////
	/// For Now
	////////////////////////////
	void DebugParkourTrace(FVector Start, FVector End, bool bHit);
};