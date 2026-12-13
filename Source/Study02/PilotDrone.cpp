// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "PilotDrone.h"
#include "Components/AudioComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundCue.h"
#include "TimerManager.h"
#include "RifleViewCharacter.h"
#include "TriggerCombatArea.h"
#include "TriggerMatch.h"
#include "Animation/AnimSequence.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

APilotDrone::APilotDrone()
{
    bReplicates = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(45);
    PrimaryActorTick.bCanEverTick = true;
    auto* Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Hull"));
    SetRootComponent(Collision);
    Collision->InitSphereRadius(66.f);
    Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    DisplayRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DroneDisplay"));
    DisplayRoot->SetupAttachment(RootComponent);
    Shell = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Aeris"));
    Shell->SetupAttachment(DisplayRoot);
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Model(TEXT("/Game/AdvancedCompanionDroneSystem/Mesh/Drone/Aeris/SKM_AerisDrone"));
    Shell->SetSkeletalMesh(Model.Object);
    Shell->SetRelativeScale3D(FVector(1.70f));
    auto* Gun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AerisSkillGun"));
    Gun->SetupAttachment(Shell,TEXT("arm_03"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> GunModel(TEXT("/Game/AdvancedCompanionDroneSystem/Mesh/Drone/Aeris/SM_AerisSkillGun"));
    Gun->SetStaticMesh(GunModel.Object);
    Gun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Gun->SetOwnerNoSee(true);
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Hover(TEXT("/Game/AdvancedCompanionDroneSystem/Mesh/Drone/Aeris/Animation/AnimationSequence/AS_Aeris_Idle"));
    Idle = Hover.Object;
    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Dissolve(TEXT("/Game/AdvancedCompanionDroneSystem/Particles/NS_DissolveDrone"));
    static ConstructorHelpers::FObjectFinder<USoundCue> Explosion(TEXT("/Game/AdvancedCompanionDroneSystem/Sounds/Cues/SC_SmallExplosion"));
    DestructionEffect = Dissolve.Object;
    DestructionSound = Explosion.Object;
    for (const TCHAR* Path : {TEXT("/Game/Game/Audio/DroneShot1"), TEXT("/Game/Game/Audio/DroneShot2"), TEXT("/Game/Game/Audio/DroneShot3")})
    {
        ConstructorHelpers::FObjectFinder<USoundWave> Sample(Path);
        if (Sample.Succeeded()) ShotSounds.Add(Sample.Object);
    }
    auto* Rotor = CreateDefaultSubobject<UAudioComponent>(TEXT("RotorAudio"));
    Rotor->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<USoundWave> RotorLoop(TEXT("/Game/Game/Audio/DroneRotor"));
    Rotor->SetSound(RotorLoop.Object);
    Rotor->SetVolumeMultiplier(.22f);
    Rotor->bOverrideAttenuation = true;
    Rotor->AttenuationOverrides.bSpatialize = true;
    Rotor->AttenuationOverrides.AttenuationShapeExtents = FVector(220.f);
    Rotor->AttenuationOverrides.FalloffDistance = 3500.f;
    Rotor->bStopWhenOwnerDestroyed = true;
    auto* Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Optics"));
    Lens->SetupAttachment(DisplayRoot);
    Lens->SetRelativeLocation(FVector(20,0,-8));
    Lens->FieldOfView = 84;
    auto* PilotGun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OpticsGun"));
    PilotGun->SetupAttachment(Lens);
    PilotGun->SetStaticMesh(GunModel.Object);
    PilotGun->SetOnlyOwnerSee(true);
    PilotGun->SetCastShadow(false);
    PilotGun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    constexpr float PilotGunScale = 1.25f;
    const FName MuzzleSocket(TEXT("Muzzle"));
    const FVector SocketOffset = PilotGun->GetSocketTransform(MuzzleSocket, RTS_Component).GetLocation();
    PilotGun->SetRelativeScale3D(FVector(PilotGunScale));
    PilotGun->SetRelativeLocation(FVector(48, 0, -17) - SocketOffset * PilotGunScale);
    MuzzleFlash = CreateDefaultSubobject<UNiagaraComponent>(TEXT("GunFlash"));
    MuzzleFlash->SetupAttachment(PilotGun, MuzzleSocket);
    MuzzleFlash->SetRelativeRotation(FRotator(0, 0, -90));
    MuzzleFlash->SetRelativeScale3D(FVector(.22f / PilotGunScale));
    MuzzleFlash->SetAutoActivate(false);
    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FlashAsset(TEXT("/Game/Game/Weapons/NS_RifleFlash"));
    MuzzleFlash->SetAsset(FlashAsset.Object);
    MuzzleFlash->SetOnlyOwnerSee(true);
    ExternalFlash = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ExternalGunFlash"));
    ExternalFlash->SetupAttachment(Gun, MuzzleSocket);
    ExternalFlash->SetRelativeRotation(FRotator(0,0,-90));
    ExternalFlash->SetRelativeScale3D(FVector(.34f));
    ExternalFlash->SetAutoActivate(false);
    ExternalFlash->SetAsset(FlashAsset.Object);
    ExternalFlash->SetOwnerNoSee(true);
    Shell->SetOwnerNoSee(true);
}
UTextureRenderTarget2D* APilotDrone::CaptureLinkFrame()
{
    auto* Frame=NewObject<UTextureRenderTarget2D>(this);
    Frame->InitCustomFormat(480,270,PF_B8G8R8A8,false);
    auto* Capture=NewObject<USceneCaptureComponent2D>(this);
    Capture->bCaptureEveryFrame=false;
    Capture->bCaptureOnMovement=false;
    Capture->FOVAngle=84;
    Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Capture->TextureTarget=Frame;
    Capture->HiddenActors.Add(this);
    Capture->RegisterComponent();
    Capture->SetWorldTransform(FindComponentByClass<UCameraComponent>()->GetComponentTransform());
    Capture->CaptureScene();
    Capture->DestroyComponent();
    return Frame;
}
void APilotDrone::BeginPlay()
{
    Super::BeginPlay();
    DisplayRoot->SetAbsolute(true, true, false);
    DisplayRoot->SetWorldLocationAndRotation(GetActorLocation(), GetActorQuat());
    Shell->PlayAnimation(Idle,true);
    Heading = GetActorRotation();
    if (HasAuthority())
    {
        LaunchHeight = GetActorLocation().Z;
        EndsAt = GetWorld()->GetTimeSeconds()+FlightSeconds;
        Area = ATriggerCombatArea::Find(GetWorld());
        SetLifeSpan(FlightSeconds);
    }
}
void APilotDrone::ServerCommand_Implementation(FVector_NetQuantizeNormal Axes, FRotator View, bool bFire)
{
    if (Axes.ContainsNaN() || View.ContainsNaN()) return;
    InputAxes = Axes.GetClampedToMaxSize(1.);
    Heading = FRotator(FMath::ClampAngle(View.Pitch,-80.f,65.f),View.Yaw,0);
    LastCommand = GetWorld()->GetTimeSeconds();
    auto* Pilot = Cast<APlayerController>(GetOwner());
    const double Now = LastCommand;
    if (bFire && Pilot && ATriggerMatchState::AllowsCombat(GetWorld()) && Now>=NextShot)
    {
        constexpr double ShotInterval = .105;
        // Keep the cadence across input ticks without banking missed shots during a pause.
        NextShot = (Now - NextShot < ShotInterval * .5 ? NextShot : Now) + ShotInterval;
        const FVector Start = GetActorLocation()+Heading.RotateVector(FVector(20,0,-8));
        FCollisionQueryParams Query(SCENE_QUERY_STAT(DroneShot),true,this);
        Query.AddIgnoredActor(Pilot->GetPawn());
        FHitResult Hit;
        if (GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Heading.Vector()*10000.,ECC_Visibility,Query))
        {
            auto* Target = Cast<ARifleViewCharacter>(Hit.GetActor());
            const bool Headshot = Target && Hit.GetComponent() == Target->GetMesh() && Hit.BoneName == TEXT("head");
            const float Damage = UGameplayStatics::ApplyPointDamage(Hit.GetActor(),25.f,Heading.Vector(),Hit,Pilot,this,UDamageType::StaticClass());
            if (Target && Damage > 0.f)
                if (auto* Shooter = Cast<ARifleViewCharacter>(Pilot->GetPawn()))
                    Shooter->ClientConfirmShot(Headshot, Target->Health <= 0.f);
        }
        ShotFX();
    }
}
void APilotDrone::Tick(float Dt)
{
    Super::Tick(Dt);
    if (HasAuthority()) SimulateFlight(Dt);
    if (IsActorBeingDestroyed() || GetNetMode() == NM_DedicatedServer) return;

    // Network corrections move the collision hull immediately. Ease only the visible rig.
    const float Blend = 1.f - FMath::Exp(-20.f * Dt);
    const FVector Position = HasAuthority() ? GetActorLocation()
        : FMath::Lerp(DisplayRoot->GetComponentLocation(), GetActorLocation(), Blend);
    const FQuat Rotation = LocalLook.IsSet() ? LocalLook->Quaternion()
        : FQuat::Slerp(DisplayRoot->GetComponentQuat(), GetActorQuat(), Blend);
    DisplayRoot->SetWorldLocationAndRotation(Position, Rotation);
}
void APilotDrone::SetPilotLook(FRotator Look)
{
    LocalLook = Look;
    DisplayRoot->SetWorldRotation(Look);
}
FRotator APilotDrone::GetDisplayRotation() const
{
    return DisplayRoot->GetComponentRotation();
}
void APilotDrone::SimulateFlight(float Dt)
{
    auto* Pilot = Cast<APlayerController>(GetOwner());
    if (!Pilot || !Pilot->GetPawn() || !ATriggerMatchState::AllowsCombat(GetWorld())) { Destroy(); return; }
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now-LastCommand>.22) InputAxes=FVector::ZeroVector;
    SetActorRotation(Heading);
    const FVector Target = FRotator(0,Heading.Yaw,0).RotateVector(InputAxes)*650.;
    FlightVelocity = FMath::VInterpTo(FlightVelocity,Target,Dt,7.f);
    const FVector Step = FlightVelocity*Dt;
    if (!Area || Area->ContainsLocation(GetActorLocation()+Step))
        AddActorWorldOffset(Step,true);

}
void APilotDrone::ShotFX_Implementation()
{
    LastFlash=GetWorld()->GetTimeSeconds();
    if (GetNetMode()==NM_DedicatedServer) return;
    if (!ShotSounds.IsEmpty())
    {
        UGameplayStatics::PlaySoundAtLocation(this,ShotSounds[NextShotSound],GetActorLocation(),.55f);
        NextShotSound = (NextShotSound + 1) % ShotSounds.Num();
    }
    const auto* Pilot = Cast<APlayerController>(GetOwner());
    auto* Flash = Pilot && Pilot->IsLocalController() ? MuzzleFlash.Get() : ExternalFlash.Get();
    Flash->Activate(true);
    GetWorldTimerManager().SetTimer(FlashTimer,Flash,&UNiagaraComponent::DeactivateImmediate,.055f,false);
}
float APilotDrone::TakeDamage(float Amount,const FDamageEvent& Event,AController* InstigatorController,AActor* Causer)
{
    if (!HasAuthority() || Hull<=0 || !FMath::IsFinite(Amount)) return 0;
    const float Loss=FMath::Clamp(Amount,0.f,Hull);
    Hull-=Loss;
    if (Loss > 0.f && InstigatorController && InstigatorController->IsPlayerController())
        if (auto* Shooter = Cast<ARifleViewCharacter>(InstigatorController->GetPawn()))
            Shooter->ClientConfirmShot(false,false);
    if (Hull<=0)
    {
        PlayDestructionFX();
        Destroy();
    }
    return Loss;
}
void APilotDrone::PlayDestructionFX_Implementation()
{
    if (GetNetMode() == NM_DedicatedServer) return;
    UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,DestructionEffect,GetActorLocation(),
        GetActorRotation(),Shell->GetComponentScale());
    UGameplayStatics::PlaySoundAtLocation(this,DestructionSound,GetActorLocation(),3.f);
}
void APilotDrone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APilotDrone,Hull);
    DOREPLIFETIME(APilotDrone,EndsAt);
    DOREPLIFETIME(APilotDrone,LaunchHeight);
}

// [AI] 끝
