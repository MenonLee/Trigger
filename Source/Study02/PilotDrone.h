// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PilotDrone.generated.h"

UCLASS()
class STUDY02_API APilotDrone : public AActor
{
    GENERATED_BODY()
public:
    APilotDrone();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UFUNCTION(Server, Unreliable) void ServerCommand(FVector_NetQuantizeNormal Axes, FRotator View, bool bFire);
    static constexpr float MaxHull = 200.f;
    static constexpr float FlightSeconds = 40.f;
    UPROPERTY(Replicated) float Hull = MaxHull;
    UPROPERTY(Replicated) double EndsAt = 0.;
    UPROPERTY(Replicated) float LaunchHeight = 0.f;
    class UTextureRenderTarget2D* CaptureLinkFrame();
    void SetPilotLook(FRotator Look);
    FRotator GetDisplayRotation() const;
    float LastFlash = -10.f;
private:
    void SimulateFlight(float Dt);
    UPROPERTY() TObjectPtr<class USceneComponent> DisplayRoot;
    TOptional<FRotator> LocalLook;
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Shell;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> MuzzleFlash;
    FTimerHandle FlashTimer;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> ExternalFlash;
    UPROPERTY() TObjectPtr<class UAnimationAsset> Idle;
    UPROPERTY() TArray<TObjectPtr<class USoundWave>> ShotSounds;
    int32 NextShotSound = 0;
    UPROPERTY() TObjectPtr<class ATriggerCombatArea> Area;
    UFUNCTION(NetMulticast, Unreliable) void ShotFX();
    UFUNCTION(NetMulticast, Reliable) void PlayDestructionFX();
    UPROPERTY() TObjectPtr<class UNiagaraSystem> DestructionEffect;
    UPROPERTY() TObjectPtr<class USoundCue> DestructionSound;
    FVector InputAxes = FVector::ZeroVector;
    FVector FlightVelocity = FVector::ZeroVector;
    FRotator Heading;
    double LastCommand = -10., NextShot = 0.;
};
// [AI] 끝
