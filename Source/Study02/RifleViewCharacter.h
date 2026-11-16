#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RifleViewCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;

UCLASS()
class STUDY02_API ARifleViewCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ARifleViewCharacter();
    virtual void BeginPlay() override;
    virtual void PawnClientRestart() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

    UFUNCTION(BlueprintCallable) void TogglePerspective();
    UPROPERTY(BlueprintReadOnly) bool bAiming = false;
    UPROPERTY(BlueprintReadOnly) bool bSprinting = false;
    UPROPERTY(BlueprintReadOnly) bool bThirdPerson = false;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> ThirdPersonBoom;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> ThirdPersonWeapon;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> FirstPersonHands;
private:
    UPROPERTY(Transient) TObjectPtr<UCameraComponent> ViewCamera;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> FirstPersonWeapon;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> FirstPersonGloves;
    FTransform FirstPersonCameraTransform;
    void ApplyPerspective();
    bool bSprintCanceled = false;
    void StartAim();
    void StopAim();
    void StartSprint();
    void UpdateSprintShake();
    void StopSprint();
    void UpdateAimMovement();
    UPROPERTY() TObjectPtr<class UInputAction> AimAction;
    UPROPERTY() TObjectPtr<class UInputAction> SprintAction;
    UPROPERTY() TSubclassOf<class UCameraShakeBase> SprintShake;
    UPROPERTY(Transient) TObjectPtr<class UTimelineComponent> AimTimeline;
};
