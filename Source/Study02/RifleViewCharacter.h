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
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

    UFUNCTION(BlueprintCallable) void Fire();
    UFUNCTION(BlueprintCallable) void Reload();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat") float MaxHealth = 100.f;
    UPROPERTY(ReplicatedUsing=OnRep_Health, BlueprintReadOnly, Category="Combat") float Health = 100.f;
    UPROPERTY(ReplicatedUsing=OnRep_Magazine, BlueprintReadOnly, Category="Combat") int32 MagazineAmmo = 30;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Combat") bool bReloading = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Combat") float OutOfBoundsDeadline = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Combat") float ProtectionEndsAt = 0;
    void UpdateCombatArea(bool Inside);
    float HitFeedbackOpacity() const;
    FVector HitSourceDirection() const { return LastHitDirection; }

    UFUNCTION(BlueprintCallable) void TogglePerspective();
    UPROPERTY(ReplicatedUsing=OnRep_Stance, BlueprintReadOnly) bool bAiming = false;
    UPROPERTY(ReplicatedUsing=OnRep_Stance, BlueprintReadOnly) bool bSprinting = false;
    UPROPERTY(BlueprintReadOnly) bool bThirdPerson = false;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> ThirdPersonBoom;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> ThirdPersonWeapon;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> FirstPersonHands;
private:
    UFUNCTION(Server, Reliable) void ServerFire(FRotator Aim);
    UFUNCTION(Server, Reliable) void ServerReload();
    UFUNCTION(Server, Reliable) void ServerSetStance(bool Aiming, bool Sprinting);
    UFUNCTION(NetMulticast, Unreliable) void MulticastFire(bool Aimed);
    UFUNCTION(NetMulticast, Reliable) void MulticastReload(bool Empty);
    UFUNCTION(Client, Unreliable) void ClientShowHit(FVector_NetQuantizeNormal SourceDirection);
    double LastHitTime = -1000.;
    FVector LastHitDirection = FVector::ZeroVector;
    UFUNCTION() void OnRep_Health();
    UFUNCTION() void OnRep_Magazine();
    UFUNCTION() void OnRep_Stance();
    void FinishReload();
    void Respawn();
    FTimerHandle ReloadTimer;
    FTimerHandle RespawnTimer;
    double NextShotTime = 0;
    bool bDeathPresented = false;
    bool bApplyingBoundaryDamage = false;
    bool bMatchMovementLocked = false;
    float DeathTime = 0;
    UPROPERTY() TObjectPtr<class UInputAction> ShootAction;
    UPROPERTY() TObjectPtr<class UInputAction> ReloadAction;
    UPROPERTY() TObjectPtr<class UInputMappingContext> RifleMapping;
    // Fire, aimed fire, reload, empty reload, weapon fire, weapon reload, weapon empty reload.
    UPROPERTY() TArray<TObjectPtr<class UAnimMontage>> CombatMontages;
    UPROPERTY() TSubclassOf<class UCameraShakeBase> ShootShake;
    UPROPERTY() TObjectPtr<class UMaterialInterface> MetalImpact;
    UPROPERTY() TObjectPtr<class UMaterialInterface> OpponentRim;
    UPROPERTY() TObjectPtr<class UMaterialInterface> WoodImpact;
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
