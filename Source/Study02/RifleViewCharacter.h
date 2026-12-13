// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RifleViewCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;

USTRUCT()
struct FRifleShotPing
{
    GENERATED_BODY()
    UPROPERTY() FVector_NetQuantize Location = FVector::ZeroVector;
    UPROPERTY() double ServerTime = -1.;
};

USTRUCT()
struct FReconScan
{
    GENERATED_BODY()
    UPROPERTY() double PulseTime = -1.;
    UPROPERTY() double EndsAt = 0.;
    UPROPERTY() TArray<FVector_NetQuantize> Contacts;
};

UCLASS()
class STUDY02_API URifleCharacterMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual float GetMaxSpeed() const override;
    virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
};

UCLASS()
class STUDY02_API ARifleViewCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ARifleViewCharacter(const FObjectInitializer& ObjectInitializer);
    virtual void BeginPlay() override;
    virtual void PawnClientRestart() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

    UFUNCTION(BlueprintCallable) void Fire();
    UFUNCTION(BlueprintCallable) void Reload();
    UPROPERTY(Replicated) FRifleShotPing LastShotPing;
    UPROPERTY(Replicated, BlueprintReadOnly) bool bRadioReady = false;
    UPROPERTY(Replicated) FReconScan ReconScan;
    static constexpr float ReconInterval = 3.f;
    UPROPERTY(ReplicatedUsing=OnRep_RadioEarnedAt) double RadioEarnedAt = -1.;
    UFUNCTION() void OnRep_RadioEarnedAt();
    double RadioNoticeStart = -1.;
    void CreditRadioKill();
    void GrantRadio();
    void GrantDrone();
    UFUNCTION(Client, Reliable) void ClientDroneReady();
    double DroneNoticeStart = -1.;
    UPROPERTY(ReplicatedUsing=OnRep_Drone) TObjectPtr<class APilotDrone> PilotDrone;
    UPROPERTY(Replicated) bool bDroneReady = false;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> DataPad;
    UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> LinkFrame;
    double PadRaisedAt = -1.;
    double PadLoweredAt = -1.;
    bool IsHoldingDronePad() const { return Health > 0 && (PilotDrone || PadLoweredAt >= 0.); }
    void ToggleDrone();
    UFUNCTION(Server,Reliable) void ServerToggleDrone();
    UFUNCTION() void DroneEnded(AActor* Actor);
    UFUNCTION() void OnRep_Drone();
    bool IsDronePractice() const;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat") float MaxHealth = 100.f;
    UPROPERTY(ReplicatedUsing=OnRep_Health, BlueprintReadOnly, Category="Combat") float Health = 100.f;
    UPROPERTY(ReplicatedUsing=OnRep_Magazine, BlueprintReadOnly, Category="Combat") int32 MagazineAmmo = 30;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Combat") bool bReloading = false;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Combat") float OutOfBoundsDeadline = 0;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Combat") float ProtectionEndsAt = 0;
    void UpdateCombatArea(bool Inside);
    UFUNCTION(Client, Reliable) void ClientConfirmShot(bool Headshot, bool Killed);
    float HitFeedbackOpacity() const;
    FVector HitSourceDirection() const { return LastHitDirection; }

    UFUNCTION(BlueprintCallable) void TogglePerspective();
    UPROPERTY(ReplicatedUsing=OnRep_Stance, BlueprintReadOnly) bool bAiming = false;
    UPROPERTY(ReplicatedUsing=OnRep_Stance, BlueprintReadOnly) bool bSprinting = false;
    UPROPERTY(BlueprintReadOnly) bool bThirdPerson = false;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> ThirdPersonBoom;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> ThirdPersonWeapon;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> FirstPersonHands;
    UFUNCTION(Server, Reliable) void ServerSetStance(bool Aiming, bool Sprinting);
private:
    UFUNCTION(Server, Reliable) void ServerFire(FRotator Aim);
    UFUNCTION(Server, Reliable) void ServerReload();
    UFUNCTION(NetMulticast, Unreliable) void MulticastFire(bool Aimed, uint8 ImpactSurface, FVector_NetQuantize ImpactPoint);
    UFUNCTION(NetMulticast, Reliable) void MulticastReload(bool Empty);
    UFUNCTION(Client, Unreliable) void ClientShowHit(FVector_NetQuantizeNormal SourceDirection);
    UPROPERTY() TObjectPtr<class USoundWave> BodyHitSound;
    UPROPERTY() TArray<TObjectPtr<class USoundWave>> HurtGrunts;
    float NextHurtGruntTime = 0.f;
    UFUNCTION(Client, Unreliable) void ClientHurtGrunt(uint8 Variant);
    UPROPERTY() TObjectPtr<class USoundWave> HeadHitSound;
    UPROPERTY() TObjectPtr<class USoundWave> KillSound;
    UPROPERTY() TObjectPtr<class USoundWave> DeathGroan;
    UPROPERTY() TObjectPtr<class USoundWave> RadioReadySound;
    UPROPERTY() TObjectPtr<class USoundWave> DroneReadySound;
    UPROPERTY() TObjectPtr<USoundWave> DroneLaunchVoice;
    UPROPERTY() TObjectPtr<USoundWave> EnemyDroneVoice;
    UPROPERTY() TObjectPtr<USoundWave> DroneReturnVoice;
    UPROPERTY() TObjectPtr<USoundWave> DroneLostVoice;
    UPROPERTY() TObjectPtr<USoundWave> ReconRequestSound;
    UPROPERTY() TObjectPtr<USoundWave> ReconCompleteSound;
    double LastHitTime = -1000.;
    FVector LastHitDirection = FVector::ZeroVector;
    UFUNCTION() void OnRep_Health();
    UFUNCTION() void OnRep_Magazine(int32 PreviousAmmo);
    void SyncMagazineAnimation();
    void PlayMuzzleFlash();
    UFUNCTION() void OnRep_Stance();
    void FinishReload();
    void Respawn();
    uint8 LifeKills = 0;
    FTimerHandle ReconTimer;
    UFUNCTION(Server, Reliable) void ServerRequestRecon();
    void PlayRadioMessage(class USoundWave* Sound);
    void ScanReconContacts();
    void ToggleCrouchInput();
    virtual void OnStartCrouch(float HeightAdjust,float ScaledHeightAdjust) override;
    virtual void OnEndCrouch(float HeightAdjust,float ScaledHeightAdjust) override;
    void RegenerateHealth();
    FTimerHandle HealthRegenTimer;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> MuzzleFlash;
    FTimerHandle FlashTimer;
    FTimerHandle ReloadTimer;
    FTimerHandle RespawnTimer;
    UPROPERTY() TObjectPtr<class USoundWave> ShotSound;
    UPROPERTY() TObjectPtr<class USoundWave> ReloadSound;
    UPROPERTY() TArray<TObjectPtr<class USoundWave>> Impacts;
    UPROPERTY() TArray<TObjectPtr<class USoundWave>> Steps;
    bool FootLifted[2] = {};
    void UpdateFootsteps();
    void PlayBodySound(class USoundWave* Sound, float Volume);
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
    FVector2D PendingRecoil = FVector2D::ZeroVector;
    UPROPERTY() TSubclassOf<class UCameraShakeBase> ShootShake;
    UPROPERTY() TObjectPtr<class UMaterialInterface> MetalImpact;
    UPROPERTY() TObjectPtr<class UMaterialInterface> OpponentRim;
    UPROPERTY() TObjectPtr<class UMaterialInterface> WoodImpact;
    UPROPERTY(Transient) TObjectPtr<UCameraComponent> ViewCamera;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> FirstPersonWeapon;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> FirstPersonGloves;
    bool bFirstPersonCameraUsesControlRotation = false;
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
// [AI] 끝
