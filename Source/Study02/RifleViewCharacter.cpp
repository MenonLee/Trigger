// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "RifleViewCharacter.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "RifleBodyAnimInstance.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "RifleHUD.h"
#include "PilotDrone.h"
#include "TriggerCombatArea.h"
#include "Components/StaticMeshComponent.h"
#include "RifleKillFeed.h"
#include "EngineUtils.h"
#include "TriggerMenu.h"
#include "TriggerMatch.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "RifleImpactLibrary.h"
#include "Animation/AnimMontage.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "Components/TimelineComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/UnrealType.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float RifleWalkSpeed = 500.f;
    constexpr float RifleSprintSpeed = 720.f;
}

float URifleCharacterMovement::GetMaxSpeed() const
{
    const float MaxSpeed = Super::GetMaxSpeed();
    if (!CharacterOwner || !IsMovingOnGround()) return MaxSpeed;
    const FVector Direction = (Acceleration.IsNearlyZero() ? Velocity : Acceleration).GetSafeNormal2D();
    const float Backward = -FVector::DotProduct(Direction, CharacterOwner->GetActorForwardVector());
    // Ease into a shorter backpedal without changing the forward or strafe speed.
    const float RearSpeed = MaxSpeed > RifleWalkSpeed ? 330.f : 280.f;
    return FMath::Lerp(MaxSpeed, FMath::Min(MaxSpeed, RearSpeed), FMath::SmoothStep(0.f, .70f, Backward));
}

void URifleCharacterMovement::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
    if (CharacterOwner && CharacterOwner->IsPlayerControlled() && IsMovingOnGround() && !bFluid)
    {
        const FVector Right = CharacterOwner->GetActorRightVector();
        const double SideInput = FVector::DotProduct(Acceleration, Right);
        if (FMath::Abs(SideInput) > FMath::Abs(FVector::DotProduct(Acceleration, CharacterOwner->GetActorForwardVector())))
        {
            // Walking friction also steers velocity toward input. Limit that turn assist
            // on a reversal so a short tap actually has to brake the previous strafe.
            if (SideInput * FVector::DotProduct(Velocity, Right) < 0.)
                Friction = FMath::Min(Friction, 1.f);
            constexpr double MaxStrafeAcceleration = 1050.;
            const FVector Input = Acceleration + Right * (FMath::Clamp(SideInput, -MaxStrafeAcceleration, MaxStrafeAcceleration) - SideInput);
            TGuardValue<FVector> StrafeInput(Acceleration, Input);
            Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
            return;
        }
    }
    Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
}

ARifleViewCharacter::ARifleViewCharacter(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<URifleCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicateMovement(true);
    static ConstructorHelpers::FObjectFinder<UInputAction> ShootInput(TEXT("/Game/Assets/Weapons/Rifle/Demo/Input/Actions/IA_Shoot"));
    static ConstructorHelpers::FObjectFinder<UInputAction> ReloadInput(TEXT("/Game/Assets/Weapons/Rifle/Demo/Input/Actions/IA_Reload"));
    static ConstructorHelpers::FObjectFinder<UInputMappingContext> Mapping(TEXT("/Game/Assets/Weapons/Rifle/Demo/Input/IMC_Default"));
    auto Wave = [](const TCHAR* Name)
    {
        return ConstructorHelpers::FObjectFinder<USoundWave>(*(FString(TEXT("/Game/Game/Audio/")) + Name)).Object.Get();
    };
    ShotSound = Wave(TEXT("AK47Shot"));
    ReloadSound = Wave(TEXT("Reload"));
    BodyHitSound = Wave(TEXT("ConfirmBody"));
    for (const TCHAR* Name : {TEXT("HurtGrunt1"), TEXT("HurtGrunt2"), TEXT("HurtGrunt3")})
        HurtGrunts.Add(Wave(Name));
    HeadHitSound = Wave(TEXT("ConfirmHead"));
    KillSound = Wave(TEXT("ConfirmKill"));
    DeathGroan = Wave(TEXT("DeathGroan07"));
    RadioReadySound = Wave(TEXT("ReconRadioReady"));
    DroneReadySound = Wave(TEXT("DroneReady"));
    DroneLaunchVoice = Wave(TEXT("DroneLaunchVoice"));
    EnemyDroneVoice = Wave(TEXT("EnemyDroneVoice"));
    DroneReturnVoice = Wave(TEXT("DroneReturnVoice"));
    DroneLostVoice = Wave(TEXT("DroneLostVoice"));
    ReconRequestSound = Wave(TEXT("ReconRequest"));
    ReconCompleteSound = Wave(TEXT("ReconComplete"));
    for (const TCHAR* Name : {TEXT("ImpactMetal"),TEXT("ImpactWood")}) Impacts.Add(Wave(Name));
    for (const TCHAR* Name : {TEXT("StepGravel0"),TEXT("StepGravel1"),TEXT("StepMetal0"),TEXT("StepMetal1"),TEXT("StepWood0"),TEXT("StepWood1")})
        Steps.Add(Wave(Name));
    ShootAction = ShootInput.Object;
    ReloadAction = ReloadInput.Object;
    RifleMapping = Mapping.Object;
    const TCHAR* MontagePaths[] = {
        TEXT("AM_Rifle_Fire_Montage"), TEXT("AM_Rifle_ADS_Fire_Montage"),
        TEXT("AM_Rifle_Reload_Montage"), TEXT("AM_Rifle_Reload_Empty_Montage"),
        TEXT("Weapons/AM_Weapon_Rifle_Fire_Montage"), TEXT("Weapons/AM_Weapon_Rifle_Reload_Montage"),
        TEXT("Weapons/AM_Weapon_Rifle_Reload_Empty_Montage"), TEXT("AM_Rifle_Draw_Montage")};
    for (const TCHAR* Path : MontagePaths)
    {
        ConstructorHelpers::FObjectFinder<UAnimMontage> Montage(*(FString(TEXT("/Game/Assets/Weapons/Rifle/Animations/")) + Path));
        CombatMontages.Add(Montage.Object);
    }
    static ConstructorHelpers::FClassFinder<UCameraShakeBase> ShootingShake(TEXT("/Game/Assets/Weapons/Rifle/Misc/CS_Shooting"));
    ShootShake = ShootingShake.Class;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Metal(TEXT("/Game/Game/Weapons/Impacts/M_Impact_Metal"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wood(TEXT("/Game/Game/Weapons/Impacts/M_Impact_Wood"));
    MetalImpact = Metal.Object;
    WoodImpact = Wood.Object;
    static ConstructorHelpers::FObjectFinder<UInputAction> AimInput(TEXT("/Game/Assets/Weapons/Rifle/Demo/Input/Actions/IA_ADS"));
    static ConstructorHelpers::FObjectFinder<UInputAction> SprintInput(TEXT("/Game/Assets/Weapons/Rifle/Demo/Input/Actions/IA_Sprint"));
    AimAction = AimInput.Object;
    SprintAction = SprintInput.Object;
    static ConstructorHelpers::FClassFinder<UCameraShakeBase> SprintShakeAsset(TEXT("/Game/Assets/Weapons/Rifle/Misc/CS_Sprint"));
    SprintShake = SprintShakeAsset.Class;
    ThirdPersonBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("ThirdPersonBoom"));
    ThirdPersonBoom->SetupAttachment(GetCapsuleComponent());
    ThirdPersonBoom->SetRelativeLocation(FVector(0, 0, 55));
    ThirdPersonBoom->TargetArmLength = 270;
    ThirdPersonBoom->SocketOffset = FVector(0, 55, 15);
    ThirdPersonBoom->bUsePawnControlRotation = true;
    ThirdPersonBoom->bDoCollisionTest = true;
    ThirdPersonWeapon = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ThirdPersonWeapon"));
    ThirdPersonWeapon->SetupAttachment(GetMesh(), TEXT("hand_r"));
    ThirdPersonWeapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MuzzleFlash = CreateDefaultSubobject<UNiagaraComponent>(TEXT("RifleMuzzleFlash"));
    MuzzleFlash->SetupAttachment(ThirdPersonWeapon);
    MuzzleFlash->SetAutoActivate(false);
    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FlashAsset(TEXT("/Game/Game/Weapons/NS_RifleFlash"));
    MuzzleFlash->SetAsset(FlashAsset.Object);
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Assets/Characters/Quantum/Mesh/SKM_QuantumCharacter"));
    GetMesh()->SetSkeletalMesh(Body.Object);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rim(TEXT("/Game/Game/Characters/M_OpponentRim"));
    OpponentRim = Rim.Object;
    static ConstructorHelpers::FObjectFinder<UPhysicsAsset> Physics(TEXT("/Game/Assets/Characters/Quantum/Mesh/PA_QuantumCharacter"));
    GetMesh()->SetPhysicsAsset(Physics.Object);
    DataPad = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TacticalDataPad"));
    DataPad->SetupAttachment(GetCapsuleComponent());
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PadAsset(TEXT("/Game/Game/Equipment/DataPad/tactical_data_pad/StaticMeshes/tactical_data_pad"));
    DataPad->SetStaticMesh(PadAsset.Object);
    DataPad->SetRelativeScale3D(FVector(.17f));
    DataPad->SetRelativeRotation(FQuat(FVector::RightVector,FMath::DegreesToRadians(32.f)) * FRotationMatrix::MakeFromXZ(-FVector::UpVector,FVector::RightVector).ToQuat());
    DataPad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DataPad->SetHiddenInGame(true);
    GetMesh()->SetAnimInstanceClass(URifleBodyAnimInstance::StaticClass());
}

void ARifleViewCharacter::BeginPlay()
{
    Super::BeginPlay();
    GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
    GetCharacterMovement()->SetCrouchedHalfHeight(54.f);
    GetCharacterMovement()->MaxWalkSpeed = RifleWalkSpeed;
    GetCharacterMovement()->MaxWalkSpeedCrouched = 165.f;
    if (HasAuthority()) Health = MaxHealth;
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    // The screen HUD replaces the pack's floating ammo counter.
    TArray<USceneComponent*> SceneComponents;
    GetComponents(SceneComponents);
    for (USceneComponent* Component : SceneComponents)
        if (Component->GetFName() == TEXT("AmmoWidget")) Component->SetHiddenInGame(true);
    TArray<USkeletalMeshComponent*> Meshes;
    GetComponents(Meshes);
    for (USkeletalMeshComponent* Component : Meshes)
    {
        if (Component->GetFName() == TEXT("Hands")) FirstPersonHands = Component;
        if (Component->GetFName() == TEXT("SKM_Weapon")) FirstPersonWeapon = Component;
        if (Component->GetFName() == TEXT("Gloves")) FirstPersonGloves = Component;
    }
    ViewCamera = FindComponentByClass<UCameraComponent>();
    if (ViewCamera)
    {
        FirstPersonCameraTransform = ViewCamera->GetRelativeTransform();
        bFirstPersonCameraUsesControlRotation = ViewCamera->bUsePawnControlRotation;
    }
    GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0, -90, 0));
    GetMesh()->SetCollisionResponseToAllChannels(ECR_Ignore);
    GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    if (GetNetMode() != NM_DedicatedServer)
        GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
            FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ARifleViewCharacter::UpdateFootsteps));
    if (FirstPersonHands)
    {
        FirstPersonHands->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        GetMesh()->AddTickPrerequisiteComponent(FirstPersonHands);
    }
    if (FirstPersonWeapon)
    {
        FirstPersonWeapon->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        ThirdPersonWeapon->SetSkeletalMesh(FirstPersonWeapon->GetSkeletalMeshAsset());
        ThirdPersonWeapon->SetRelativeTransform(FirstPersonWeapon->GetRelativeTransform());
        ThirdPersonWeapon->SetLeaderPoseComponent(FirstPersonWeapon);
    }
    TArray<UTimelineComponent*> Timelines;
    GetComponents(Timelines);
    for (UTimelineComponent* Timeline : Timelines)
        if (Timeline->GetFName() == TEXT("Timeline")) AimTimeline = Timeline;
    ApplyPerspective();
    SyncMagazineAnimation();
    OnRep_Health();
}

void ARifleViewCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::Three, IE_Pressed, this, &ARifleViewCharacter::ServerRequestRecon);
    Input->BindKey(EKeys::C, IE_Pressed, this, &ARifleViewCharacter::ToggleCrouchInput);
    Input->BindKey(EKeys::V, IE_Pressed, this, &ARifleViewCharacter::TogglePerspective);
}

void ARifleViewCharacter::ToggleCrouchInput()
{
    if (Health <= 0 || !ATriggerMatchState::AllowsCombat(GetWorld())) return;
    if (GetCharacterMovement()->bWantsToCrouch)
    {
        UnCrouch();
        return;
    }
    StopSprint();
    Crouch();
}

void ARifleViewCharacter::OnStartCrouch(float HeightAdjust,float ScaledHeightAdjust)
{
    Super::OnStartCrouch(HeightAdjust,ScaledHeightAdjust);
    // BeginPlay aligns Quantum to the capsule floor; the inherited Blueprint mesh offset differs.
    FVector Offset = GetMesh()->GetRelativeLocation();
    Offset.Z = -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    GetMesh()->SetRelativeLocation(Offset);
    BaseTranslationOffset.Z = Offset.Z;
}

void ARifleViewCharacter::OnEndCrouch(float HeightAdjust,float ScaledHeightAdjust)
{
    Super::OnEndCrouch(HeightAdjust,ScaledHeightAdjust);
    FVector Offset = GetMesh()->GetRelativeLocation();
    Offset.Z = -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    GetMesh()->SetRelativeLocation(Offset);
    BaseTranslationOffset.Z = Offset.Z;
}

void ARifleViewCharacter::TogglePerspective()
{
    if (!IsLocallyControlled() || !ViewCamera || Health <= 0) return;
    bThirdPerson = !bThirdPerson;
    ApplyPerspective();
}

void ARifleViewCharacter::ApplyPerspective()
{
    const bool bFirstPerson = !IsHoldingDronePad() && Health > 0 && IsPlayerControlled() && IsLocallyControlled() && !bThirdPerson;
    const bool bShowRim = GetNetMode() != NM_DedicatedServer && Health > 0 && !(IsPlayerControlled() && IsLocallyControlled());
    GetMesh()->SetOverlayMaterial(bShowRim ? OpponentRim.Get() : nullptr);
    GetMesh()->SetOwnerNoSee(bFirstPerson);
    ThirdPersonWeapon->SetOwnerNoSee(bFirstPerson);
    ThirdPersonWeapon->SetHiddenInGame(IsHoldingDronePad());
    for (USkeletalMeshComponent* Component : {FirstPersonHands.Get(), FirstPersonWeapon.Get(), FirstPersonGloves.Get()})
        // Keep perspective hiding independent of the Blueprint equip visibility callbacks.
        if (Component) Component->SetHiddenInGame(!bFirstPerson);
    if (!ViewCamera || !IsLocallyControlled()) return;
    ViewCamera->bUsePawnControlRotation = !bThirdPerson && bFirstPersonCameraUsesControlRotation;
    ViewCamera->AttachToComponent(bThirdPerson ? static_cast<USceneComponent*>(ThirdPersonBoom) : GetCapsuleComponent(),
        FAttachmentTransformRules::KeepRelativeTransform, bThirdPerson ? USpringArmComponent::SocketName : NAME_None);
    ViewCamera->SetRelativeTransform(bThirdPerson ? FTransform::Identity : FirstPersonCameraTransform);
}

void ARifleViewCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Health > 0)
    {
        const bool Locked = !ATriggerMatchState::AllowsCombat(GetWorld());
        if (Locked) { GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->DisableMovement(); }
        else if (bMatchMovementLocked) GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        bMatchMovementLocked = Locked;
    }
    if (IsHoldingDronePad())
    {
        const double Now = GetWorld()->GetTimeSeconds();
        const bool Lowering = PadLoweredAt >= 0.;
        const float Rise = Lowering ? 1.f-FMath::SmoothStep(0.f,.46f,float(Now-PadLoweredAt))
            : FMath::SmoothStep(0.f,.46f,float(Now-PadRaisedAt));
        DataPad->SetRelativeLocation(FVector(51,0,FMath::Lerp(18.f,45.f,Rise)));
        if (Lowering && Now-PadLoweredAt >= .46)
        {
            PadLoweredAt = -1.;
            DataPad->SetHiddenInGame(true);
            ApplyPerspective();
            if (auto* PC = Cast<APlayerController>(Controller); PC && PC->IsLocalController())
            {
                GetMesh()->UnHideBoneByName(TEXT("head"));
                EnableInput(PC);
                if (!bThirdPerson && FirstPersonHands && FirstPersonHands->GetAnimInstance())
                    FirstPersonHands->GetAnimInstance()->Montage_Play(CombatMontages[7]);
            }
        }
    }
    if (!IsLocallyControlled()) return;
    if (Health <= 0 || IsHoldingDronePad()) PendingRecoil = FVector2D::ZeroVector;
    if (!PendingRecoil.IsZero())
    {
        const FVector2D Step = PendingRecoil * (1.0 - FMath::Exp(-26.0 * DeltaSeconds));
        AddControllerPitchInput(Step.X);
        AddControllerYawInput(Step.Y);
        PendingRecoil -= Step;
        if (PendingRecoil.IsNearlyZero()) PendingRecoil = FVector2D::ZeroVector;
    }
    // The existing ADS timeline continues to control this camera's FOV in either view.
    if (ViewCamera && bThirdPerson)
    {

        ThirdPersonBoom->TargetArmLength = FMath::FInterpTo(ThirdPersonBoom->TargetArmLength, bAiming ? 160.f : 270.f, DeltaSeconds, 10.f);
    }
}

void ARifleViewCharacter::UpdateFootsteps()
{
    if (Health <= 0 || !GetCharacterMovement()->IsMovingOnGround() || GetVelocity().SizeSquared2D() < 40.f * 40.f)
    {
        FootLifted[0] = FootLifted[1] = false;
        return;
    }

    static const FName Toes[] = {TEXT("ball_l"), TEXT("ball_r")};
    for (int32 Foot = 0; Foot < UE_ARRAY_COUNT(Toes); ++Foot)
    {
        const FVector Toe = GetMesh()->GetSocketLocation(Toes[Foot]);
        const float Height = GetMesh()->GetComponentTransform().InverseTransformPosition(Toe).Z;
        if (Height > 7.f) FootLifted[Foot] = true;
        if (!FootLifted[Foot] || Height > 3.f) continue;
        FootLifted[Foot] = false;

        FHitResult Floor;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(Footstep), true, this);
        Query.bReturnPhysicalMaterial = true;
        GetWorld()->LineTraceSingleByChannel(Floor, Toe + FVector(0,0,20), Toe - FVector(0,0,45), ECC_Visibility, Query);
        const auto Surface = UPhysicalMaterial::DetermineSurfaceType(Floor.PhysMaterial.Get());
        const int32 First = Surface == SurfaceType1 ? 2 : Surface == SurfaceType2 ? 4 : 0;
        PlayBodySound(Steps[First + FMath::RandRange(0,1)], bSprinting ? .62f : .42f);
    }
}

void ARifleViewCharacter::PawnClientRestart()
{
    Super::PawnClientRestart();
    if (auto* Player = Cast<APlayerController>(Controller))
    {
        if (!PilotDrone && Player->GetPawn()==this) Player->SetViewTarget(this);
        if (!Cast<ARifleHUD>(Player->GetHUD())) Player->ClientSetHUD(ARifleHUD::StaticClass());
        if (auto* LocalPlayer = Player->GetLocalPlayer())
            if (auto* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
                Subsystem->AddMappingContext(RifleMapping, 0);
    }
    ApplyPerspective();
    OnRep_Health();
    auto* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (!Input) return;
    // The rifle demo binds F to global slow motion.
    Input->KeyBindings.RemoveAll([this](const FInputKeyBinding& Binding)
    {
        return Binding.Chord == FInputChord(EKeys::F) && Binding.KeyEvent == IE_Pressed
            && Binding.KeyDelegate.IsBoundToObject(this);
    });
    // Replace the pack's separate ADS/speed handlers after Blueprint input delegates are installed.
    const auto& Bindings = Input->GetActionEventBindings();
    for (int32 I = Bindings.Num() - 1; I >= 0; --I)
    {
        const auto* Action = Bindings[I]->GetAction();
        if (Action == AimAction || Action == SprintAction || Action == ShootAction || Action == ReloadAction)
            Input->RemoveBindingByHandle(Bindings[I]->GetHandle());
    }
    Input->BindAction(AimAction, ETriggerEvent::Started, this, &ARifleViewCharacter::StartAim);
    Input->BindAction(AimAction, ETriggerEvent::Completed, this, &ARifleViewCharacter::StopAim);
    Input->BindAction(AimAction, ETriggerEvent::Canceled, this, &ARifleViewCharacter::StopAim);
    Input->BindAction(SprintAction, ETriggerEvent::Triggered, this, &ARifleViewCharacter::UpdateSprintShake);
    Input->BindAction(SprintAction, ETriggerEvent::Started, this, &ARifleViewCharacter::StartSprint);
    Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &ARifleViewCharacter::StopSprint);
    Input->BindAction(SprintAction, ETriggerEvent::Canceled, this, &ARifleViewCharacter::StopSprint);
    Input->BindAction(ShootAction, ETriggerEvent::Started, this, &ARifleViewCharacter::Fire);
    Input->BindAction(ShootAction, ETriggerEvent::Triggered, this, &ARifleViewCharacter::Fire);
    Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &ARifleViewCharacter::Reload);
}

void ARifleViewCharacter::StartAim()
{
    if (Health <= 0 || !ATriggerMatchState::AllowsCombat(GetWorld())) return;
    bSprintCanceled |= bSprinting;
    bSprinting = false;
    bAiming = true;
    if (auto* Player = Cast<APlayerController>(Controller)) Player->ClientStopCameraShake(SprintShake, true);
    UpdateAimMovement();
    if (AimTimeline) AimTimeline->Play();
}

void ARifleViewCharacter::StopAim()
{
    bAiming = false;
    UpdateAimMovement();
    if (AimTimeline) AimTimeline->Reverse();
}

void ARifleViewCharacter::StartSprint()
{
    if (Health <= 0 || !ATriggerMatchState::AllowsCombat(GetWorld())) return;
    if (bAiming) bSprintCanceled = true;
    if (bAiming || bSprintCanceled || bIsCrouched || GetCharacterMovement()->bWantsToCrouch) return;
    bSprinting = true;
    UpdateAimMovement();
}

void ARifleViewCharacter::StopSprint()
{
    bSprintCanceled = false;
    bSprinting = false;
    UpdateAimMovement();
}

void ARifleViewCharacter::UpdateAimMovement()
{
    if (IsLocallyControlled() && !HasAuthority()) ServerSetStance(bAiming, bSprinting);
    GetCharacterMovement()->MaxWalkSpeed = bSprinting ? RifleSprintSpeed : (bAiming ? 250.f : RifleWalkSpeed);
    // The supplied arm AnimBP and sensitivity graph still read this Blueprint property.
    if (auto* ADS = FindFProperty<FBoolProperty>(GetClass(), TEXT("ADS")))
        ADS->SetPropertyValue_InContainer(this, bAiming);
}

void ARifleViewCharacter::UpdateSprintShake()
{
    if (!bSprinting) return;
    if (auto* Player = Cast<APlayerController>(Controller))
        Player->ClientStartCameraShake(SprintShake);
}

void ARifleViewCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter, bRadioReady, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter, RadioEarnedAt, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION_NOTIFY(ARifleViewCharacter, PilotDrone, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter,bDroneReady,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter, ReconScan, COND_OwnerOnly);
    DOREPLIFETIME(ARifleViewCharacter, Health);
    DOREPLIFETIME(ARifleViewCharacter, MagazineAmmo);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter, LastShotPing, COND_SkipOwner);
    DOREPLIFETIME(ARifleViewCharacter, bReloading);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter, OutOfBoundsDeadline, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter, ProtectionEndsAt, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter, bAiming, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(ARifleViewCharacter, bSprinting, COND_SkipOwner);
}

void ARifleViewCharacter::ServerSetStance_Implementation(bool Aiming, bool Sprinting)
{
    if (!HasAuthority() || Health <= 0 || !ATriggerMatchState::AllowsCombat(GetWorld())) return;
    bAiming = Aiming;
    bSprinting = Sprinting && !Aiming && !bIsCrouched;
    OnRep_Stance();
}

void ARifleViewCharacter::OnRep_Stance()
{
    UpdateAimMovement();
}

void ARifleViewCharacter::Fire()
{
    if (!ATriggerMatchState::AllowsCombat(GetWorld()) || !IsLocallyControlled() || Health <= 0 || bReloading || bSprinting || MagazineAmmo <= 0) return;
    FRotator Aim = GetControlRotation();
    if (bThirdPerson && ViewCamera && ThirdPersonBoom->bUsePawnControlRotation)
    {
        const FVector CameraStart = ViewCamera->GetComponentLocation();
        const FVector CameraEnd = CameraStart + ViewCamera->GetForwardVector() * 20000.f;
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RifleAim), true, this);
        const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, CameraStart, CameraEnd, ECC_Visibility, Query);
        const FVector Origin = GetActorTransform().TransformPosition(FirstPersonCameraTransform.GetLocation());
        Aim = ((bHit ? Hit.ImpactPoint : CameraEnd) - Origin).Rotation();
    }
    ServerFire(Aim);
}

void ARifleViewCharacter::ServerFire_Implementation(FRotator Aim)
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (!ATriggerMatchState::AllowsCombat(GetWorld()) || !HasAuthority() || PilotDrone || !Controller || Health <= 0 || bReloading || bSprinting || MagazineAmmo <= 0 || Aim.ContainsNaN()) return;
    // Allow packet jitter without letting a client exceed the sustained 0.12-second fire interval.
    if (Now + .025 < NextShotTime) return;
    NextShotTime = FMath::Max(Now, NextShotTime) + .12;
    --MagazineAmmo;
    LastShotPing.Location = GetActorLocation();
    LastShotPing.ServerTime = Now;
    SyncMagazineAnimation();
    ForceNetUpdate();

    // Never trust a client-supplied origin, target or damage amount. Walls block this same trace.
    const FVector Start = GetActorTransform().TransformPosition(FirstPersonCameraTransform.GetLocation());
    const FVector Direction = Aim.Vector();
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RifleDamage), true, this);
    Query.bReturnPhysicalMaterial = true;
    if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Direction * 20000.f, ECC_Visibility, Query))
    {
        auto* Target = Cast<ARifleViewCharacter>(Hit.GetActor());
        const bool Headshot = Target && Hit.GetComponent() == Target->GetMesh() && Hit.BoneName == TEXT("head");
        const float Damage = UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Headshot ? 50.f : 25.f,
            Direction, Hit, Controller, this, UDamageType::StaticClass());
        if (Target && Damage > 0.f && IsPlayerControlled())
            ClientConfirmShot(Headshot, Target->Health <= 0.f);
    }
    MulticastFire(bAiming,UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get()),Hit.ImpactPoint);
    if (MagazineAmmo == 0) ServerReload();
}

void ARifleViewCharacter::PlayBodySound(USoundWave* Sound, float Volume)
{
    if (IsPlayerControlled() && IsLocallyControlled()) UGameplayStatics::PlaySound2D(this,Sound,Volume);
    else UGameplayStatics::PlaySoundAtLocation(this,Sound,GetActorLocation(),Volume);
}

void ARifleViewCharacter::ClientConfirmShot_Implementation(bool Headshot, bool Killed)
{
    if (Headshot || !Killed)
        UGameplayStatics::PlaySound2D(this, Headshot ? HeadHitSound.Get() : BodyHitSound.Get(), Headshot ? 2.0f : 2.25f);
    if (Killed)
        UGameplayStatics::PlaySound2D(this, KillSound, 2.15f);
}

void ARifleViewCharacter::ClientHurtGrunt_Implementation(uint8 Variant)
{
    if (IsLocallyControlled() && HurtGrunts.IsValidIndex(Variant))
        UGameplayStatics::PlaySound2D(this, HurtGrunts[Variant], .72f);
}

void ARifleViewCharacter::PlayMuzzleFlash()
{
    const bool bOwnerView = IsPlayerControlled() && IsLocallyControlled() && !bThirdPerson;
    USkeletalMeshComponent* Weapon = bOwnerView ? FirstPersonWeapon.Get() : ThirdPersonWeapon.Get();
    if (Weapon && MuzzleFlash->GetAsset())
    {
        // The AK has no muzzle socket. This is the barrel tip in its animated root bone's space.
        MuzzleFlash->AttachToComponent(Weapon,FAttachmentTransformRules::KeepRelativeTransform,TEXT("root"));
        MuzzleFlash->SetRelativeLocationAndRotation(FVector(60.f,-7.54f,0.f),FRotator(0,0,-90));
        MuzzleFlash->SetRelativeScale3D(FVector(bOwnerView ? .26f : .35f));
        MuzzleFlash->Activate(true);
        GetWorldTimerManager().SetTimer(FlashTimer,MuzzleFlash.Get(),&UNiagaraComponent::DeactivateImmediate,.05f,false);
    }
}

void ARifleViewCharacter::MulticastFire_Implementation(bool Aimed,uint8 ImpactSurface,FVector_NetQuantize ImpactPoint)
{
    if (Health <= 0 || GetNetMode() == NM_DedicatedServer) return;
    if (HasAuthority()) PlayMuzzleFlash();
    PlayBodySound(ShotSound, IsLocallyControlled() && IsPlayerControlled() ? .65f : .78f);
    if (ImpactSurface==SurfaceType1 || ImpactSurface==SurfaceType2)
        UGameplayStatics::PlaySoundAtLocation(this,Impacts[ImpactSurface==SurfaceType1 ? 0 : 1],ImpactPoint,.58f);
    if (FirstPersonHands && FirstPersonHands->GetAnimInstance())
        FirstPersonHands->GetAnimInstance()->Montage_Play(CombatMontages[Aimed ? 1 : 0]);
    if (FirstPersonWeapon && FirstPersonWeapon->GetAnimInstance())
        FirstPersonWeapon->GetAnimInstance()->Montage_Play(CombatMontages[4]);
    if (!IsLocallyControlled()) return;
    URifleImpactLibrary::SpawnRifleImpact(this, MetalImpact, WoodImpact);
    if (auto* Player = Cast<APlayerController>(Controller)) Player->ClientStartCameraShake(ShootShake, .35f);
    PendingRecoil += FVector2D(-.22f, FMath::FRandRange(-.1f, .1f));
}

void ARifleViewCharacter::Reload()
{
    if (IsLocallyControlled() && Health > 0 && !bReloading && MagazineAmmo < 30) ServerReload();
}

void ARifleViewCharacter::ServerReload_Implementation()
{
    if (!ATriggerMatchState::AllowsCombat(GetWorld()) || !HasAuthority() || !Controller || Health <= 0 || bReloading || MagazineAmmo >= 30) return;
    bReloading = true;
    const bool Empty = MagazineAmmo == 0;
    const UAnimMontage* Montage = CombatMontages[Empty ? 3 : 2];
    const float Duration = Montage ? Montage->GetPlayLength() / FMath::Max(Montage->RateScale, .01f) : 3.f;
    GetWorldTimerManager().SetTimer(ReloadTimer, this, &ARifleViewCharacter::FinishReload, Duration, false);
    MulticastReload(Empty);
    ForceNetUpdate();
}

void ARifleViewCharacter::MulticastReload_Implementation(bool Empty)
{
    if (Health <= 0 || GetNetMode() == NM_DedicatedServer) return;
    PlayBodySound(ReloadSound,.55f);
    if (FirstPersonHands && FirstPersonHands->GetAnimInstance())
        FirstPersonHands->GetAnimInstance()->Montage_Play(CombatMontages[Empty ? 3 : 2]);
    if (FirstPersonWeapon && FirstPersonWeapon->GetAnimInstance())
        FirstPersonWeapon->GetAnimInstance()->Montage_Play(CombatMontages[Empty ? 6 : 5]);
}

void ARifleViewCharacter::FinishReload()
{
    if (Health <= 0 || !ATriggerMatchState::AllowsCombat(GetWorld())) return;
    MagazineAmmo = 30;
    bReloading = false;
    SyncMagazineAnimation();
    ForceNetUpdate();
}

void ARifleViewCharacter::OnRep_Magazine(int32 PreviousAmmo)
{
    SyncMagazineAnimation();
    if (HasActorBegunPlay() && Health > 0 && MagazineAmmo < PreviousAmmo) PlayMuzzleFlash();
}

void ARifleViewCharacter::SyncMagazineAnimation()
{
    // Keep the supplied animation Blueprint's legacy variables in sync; it no longer owns ammunition.
    if (auto* Ammo = FindFProperty<FIntProperty>(GetClass(), TEXT("Ammo")))
        Ammo->SetPropertyValue_InContainer(this, MagazineAmmo);
    if (auto* Empty = FindFProperty<FBoolProperty>(GetClass(), TEXT("Empty")))
        Empty->SetPropertyValue_InContainer(this, MagazineAmmo == 0);
}

float ARifleViewCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    if (!ATriggerMatchState::AllowsCombat(GetWorld()) || !HasAuthority() || Health <= 0 || !FMath::IsFinite(DamageAmount) || DamageAmount <= 0) return 0;
    if (!bApplyingBoundaryDamage && GetWorld()->GetTimeSeconds() < ProtectionEndsAt) return 0;
    const float Applied = FMath::Clamp(Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser), 0.f, Health);
    if (Applied <= 0.f) return 0.f;
    Health -= Applied;
    if (Health > 0.f)
    {
        GetWorldTimerManager().SetTimer(HealthRegenTimer, this, &ARifleViewCharacter::RegenerateHealth, .1f, true, 4.1f);
        const float Now = GetWorld()->GetTimeSeconds();
        if (IsPlayerControlled() && Now >= NextHurtGruntTime && !HurtGrunts.IsEmpty())
        {
            NextHurtGruntTime = Now + .85f;
            ClientHurtGrunt(FMath::RandHelper(HurtGrunts.Num()));
        }
    }
    else
        GetWorldTimerManager().ClearTimer(HealthRegenTimer);
    const APawn* Attacker = EventInstigator ? EventInstigator->GetPawn() : nullptr;
    if (Attacker && Attacker != this && IsPlayerControlled())
        ClientShowHit((Attacker->GetActorLocation()-GetActorLocation()).GetSafeNormal2D());
    OnRep_Health();
    ForceNetUpdate();
    if (Health <= 0)
    {
        bRadioReady = false;
        ReconScan = FReconScan();
        GetWorldTimerManager().ClearTimer(ReconTimer);
        if (auto* Victim = GetPlayerState<ATriggerPlayerState>()) { ++Victim->Deaths; Victim->ForceNetUpdate(); }
        ARifleKillFeed::RecordKill(GetWorld(), EventInstigator ? EventInstigator->PlayerState.Get() : nullptr, GetPlayerState(), Cast<APilotDrone>(DamageCauser) != nullptr);
        GetWorldTimerManager().ClearTimer(ReloadTimer);
        bReloading = false;
        if (!PilotDrone)
            GetWorldTimerManager().SetTimer(RespawnTimer, this, &ARifleViewCharacter::Respawn, 3.f, false);
    }
    return Applied;
}

void ARifleViewCharacter::CreditRadioKill()
{
    if (!HasAuthority() || Health <= 0 || PilotDrone || !IsPlayerControlled() || LifeKills >= 5) return;
    ++LifeKills;
    if (LifeKills == 3) GrantRadio();
    if (LifeKills == 5 && !bDroneReady) GrantDrone();
}

void ARifleViewCharacter::GrantDrone()
{
    bDroneReady = true;
    ForceNetUpdate();
    ClientDroneReady();
}

void ARifleViewCharacter::ClientDroneReady_Implementation()
{
    DroneNoticeStart = GetWorld()->GetTimeSeconds();
    UGameplayStatics::PlaySound2D(this, DroneReadySound, .75f);
}

bool ARifleViewCharacter::IsDronePractice() const
{
    const auto* Mode=GetWorld()->GetAuthGameMode();
    return GetNetMode()==NM_Standalone && Mode && !UGameplayStatics::HasOption(Mode->OptionsString,TEXT("Bots"))
        && GetWorld()->GetMapName().EndsWith(TEXT("PostApo_Rifle_Test"));
}
void ARifleViewCharacter::ToggleDrone()
{
    ServerToggleDrone();
}
void ARifleViewCharacter::ServerToggleDrone_Implementation()
{
    if (PilotDrone) { PilotDrone->Destroy(); return; }
    auto* PC = Cast<APlayerController>(Controller);
    if (!PC || Health<=0 || PadLoweredAt >= 0. || (!bDroneReady && !IsDronePractice()) || !ATriggerMatchState::AllowsCombat(GetWorld())) return;
    FActorSpawnParameters Params;
    Params.Owner=PC;
    Params.Instigator=this;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
    const FRotator Look(0,GetActorRotation().Yaw,0);
    const FVector Origin=GetActorLocation();
    const auto* Area=ATriggerCombatArea::Find(GetWorld());
    constexpr float Clearance=100.f;
    const float Ceiling=Area ? Area->MaximumZ-Clearance : Origin.Z+6000.f;
    const FName Profile=TEXT("BlockAllDynamic");
    const auto Shape=FCollisionShape::MakeSphere(Clearance);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(DroneLaunch),false,this);
    // Probe from above so a pilot under a roof gets an exterior launch point.
    for (int32 Slot=0; Slot<17 && !PilotDrone; ++Slot)
    {
        const float Radius=Slot==0 ? 0.f : (Slot<=8 ? 300.f : 650.f);
        const FVector Column=Origin+Look.Vector().RotateAngleAxis(45.f*(Slot-1),FVector::UpVector)*Radius;
        FVector Launch(Column.X,Column.Y,FMath::Min(Origin.Z+380.f,Ceiling));
        if (Launch.Z<Origin.Z+200.f || (Area && !Area->ContainsLocation(Launch))) continue;
        const FVector Top(Column.X,Column.Y,Ceiling);
        FHitResult Roof;
        if (GetWorld()->SweepSingleByProfile(Roof,Top,Launch,FQuat::Identity,Profile,Shape,Query))
        {
            if (Roof.bStartPenetrating) continue;
            Launch.Z=Roof.Location.Z+100.f;
        }
        if (Launch.Z>Ceiling || Launch.Z>Origin.Z+1800.f ||
            GetWorld()->OverlapBlockingTestByProfile(Launch,FQuat::Identity,Profile,Shape,Query)) continue;
        PilotDrone=GetWorld()->SpawnActor<APilotDrone>(Launch,Look,Params);
    }
    if (!PilotDrone) return;
    bDroneReady=false;
    for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        if (auto* Listener = Cast<ATriggerCombatController>(It->Get()))
            Listener->ClientPlayRadio(Listener == PC ? DroneLaunchVoice : EnemyDroneVoice);
    }
    PilotDrone->OnDestroyed.AddDynamic(this,&ARifleViewCharacter::DroneEnded);
    ServerSetStance(false,false);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    OnRep_Drone();
    ForceNetUpdate();
}
void ARifleViewCharacter::DroneEnded(AActor* Actor)
{
    if (const auto* Drone = Cast<APilotDrone>(Actor); Drone && ATriggerMatchState::AllowsCombat(GetWorld()))
        PlayRadioMessage(Drone->Hull <= 0.f ? DroneLostVoice : DroneReturnVoice);
    PilotDrone=nullptr;
    if (Health>0) GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    OnRep_Drone();
    ForceNetUpdate();
    if (Health<=0) Respawn();
}
void ARifleViewCharacter::OnRep_Drone()
{
    LinkFrame=nullptr;
    if (!PilotDrone && Health>0 && PadRaisedAt>=0.)
    {
        PadLoweredAt=GetWorld()->GetTimeSeconds();
        if (auto* PC=Cast<APlayerController>(Controller); PC && PC->IsLocalController() && PC->GetPawn()==this)
        {
            GetMesh()->HideBoneByName(TEXT("head"),EPhysBodyOp::PBO_None);
            PC->SetViewTarget(this);
        }
        return;
    }
    PadLoweredAt=-1.;
    PadRaisedAt=GetWorld()->GetTimeSeconds();
    DataPad->SetHiddenInGame(!PilotDrone || Health<=0);
    ApplyPerspective();
    if (auto* PC=Cast<APlayerController>(Controller); PC && PC->IsLocalController())
    {
        if (PilotDrone)
        {
            LinkFrame=PilotDrone->CaptureLinkFrame();
            GetMesh()->HideBoneByName(TEXT("head"),EPhysBodyOp::PBO_None);
            DisableInput(PC);
            if (ViewCamera)
            {
                ViewCamera->AttachToComponent(GetCapsuleComponent(),FAttachmentTransformRules::KeepRelativeTransform);
                ViewCamera->bUsePawnControlRotation=false;
                ViewCamera->SetRelativeLocationAndRotation(FVector(25,0,68),FRotator(-40,0,0));
            }
        }
        else
        {
            GetMesh()->UnHideBoneByName(TEXT("head"));
            if (PC->GetPawn()==this) PC->SetViewTarget(this);
            if (Health>0) EnableInput(PC);
        }
    }
}
void ARifleViewCharacter::GrantRadio()
{
    bRadioReady = true;
    RadioEarnedAt = GetWorld()->GetTimeSeconds();
    OnRep_RadioEarnedAt();
    ForceNetUpdate();
}

void ARifleViewCharacter::OnRep_RadioEarnedAt()
{
    RadioNoticeStart = GetWorld()->GetTimeSeconds();
    if (IsLocallyControlled() && IsPlayerControlled() && bRadioReady && Health > 0 && ATriggerMatchState::AllowsCombat(GetWorld()))
        UGameplayStatics::PlaySound2D(this, RadioReadySound, .75f);
}

void ARifleViewCharacter::PlayRadioMessage(USoundWave* Sound)
{
    if (auto* Pilot = Cast<ATriggerCombatController>(Controller))
        Pilot->ClientPlayRadio(Sound);
}

void ARifleViewCharacter::ServerRequestRecon_Implementation()
{
    if (!bRadioReady || Health <= 0 || !ATriggerMatchState::AllowsCombat(GetWorld())) return;
    bRadioReady = false;
    ReconScan.EndsAt = GetWorld()->GetTimeSeconds() + 20.0;
    PlayRadioMessage(ReconRequestSound);
    ScanReconContacts();
}

void ARifleViewCharacter::ScanReconContacts()
{
    const double Now = GetWorld()->GetTimeSeconds();
    ReconScan.Contacts.Reset();
    if (Now >= ReconScan.EndsAt || !ATriggerMatchState::AllowsCombat(GetWorld()))
    {
        if (Now >= ReconScan.EndsAt && ATriggerMatchState::AllowsCombat(GetWorld()))
            PlayRadioMessage(ReconCompleteSound);
        GetWorldTimerManager().ClearTimer(ReconTimer);
        ReconScan = FReconScan();
    }
    else
    {
        ReconScan.PulseTime = Now;
        for (TActorIterator<ARifleViewCharacter> It(GetWorld()); It; ++It)
            if (*It != this && It->Health > 0 && It->GetController())
                ReconScan.Contacts.Add(It->GetActorLocation());
        const float NextDelay = FMath::Min<double>(ReconInterval, ReconScan.EndsAt - Now);
        GetWorldTimerManager().SetTimer(ReconTimer, this, &ARifleViewCharacter::ScanReconContacts, NextDelay, false);
    }
    ForceNetUpdate();
}

void ARifleViewCharacter::RegenerateHealth()
{
    if (Health > 0.f && ATriggerMatchState::AllowsCombat(GetWorld()))
        Health = FMath::Min(MaxHealth, Health + 2.f);
    if (Health <= 0.f || Health >= MaxHealth || !ATriggerMatchState::AllowsCombat(GetWorld()))
        GetWorldTimerManager().ClearTimer(HealthRegenTimer);
}

void ARifleViewCharacter::ClientShowHit_Implementation(FVector_NetQuantizeNormal SourceDirection)
{
    LastHitTime = GetWorld()->GetTimeSeconds();
    LastHitDirection = SourceDirection;
}

float ARifleViewCharacter::HitFeedbackOpacity() const
{
    return FMath::Clamp((LastHitTime + .65 - GetWorld()->GetTimeSeconds()) / .50, 0., 1.);
}

void ARifleViewCharacter::OnRep_Health()
{
    if (Health > 0 || bDeathPresented) return;
    bDeathPresented = true;
    if (IsLocallyControlled()) GetMesh()->UnHideBoneByName(TEXT("head"));
    PadLoweredAt=-1.;
    DataPad->SetHiddenInGame(true);
    OutOfBoundsDeadline = 0;
    DeathTime = GetWorld()->GetTimeSeconds();
    bAiming = bSprinting = false;
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    bThirdPerson = true;
    ApplyPerspective();
    GetMesh()->SetOwnerNoSee(false);
    GetMesh()->SetHiddenInGame(false);
    GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
    GetMesh()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    GetMesh()->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);
    GetMesh()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    GetMesh()->SetAllBodiesSimulatePhysics(true);
    GetMesh()->SetSimulatePhysics(true);
    GetMesh()->SetAllBodiesPhysicsBlendWeight(1.f);
    GetMesh()->WakeAllRigidBodies();
    GetMesh()->AddImpulse(GetActorForwardVector()*80.f,TEXT("pelvis"),true);
    // Cosmetic ragdolls simulate locally; gameplay collision and respawn stay server-owned.
    GetMesh()->bPauseAnims = true;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    if (AimTimeline) AimTimeline->Stop();
    for (USkeletalMeshComponent* Part : {FirstPersonHands.Get(), FirstPersonWeapon.Get(), GetMesh()})
        if (Part && Part->GetAnimInstance()) Part->GetAnimInstance()->StopAllMontages(.1f);
    if (IsLocallyControlled())
        if (auto* Player = Cast<APlayerController>(Controller))
        {
            UGameplayStatics::PlaySound2D(this, DeathGroan, .8f);
            DisableInput(Player);
            Player->ClientStopCameraShake(SprintShake, true);
            Player->ClientStopCameraShake(ShootShake, true);
        }
}

void ARifleViewCharacter::UpdateCombatArea(bool Inside)
{
    if (!HasAuthority()) return;
    if (Inside || Health<=0 || !ATriggerMatchState::AllowsCombat(GetWorld()))
    {
        if (OutOfBoundsDeadline!=0) { OutOfBoundsDeadline=0; ForceNetUpdate(); }
        return;
    }
    const float Now=GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    if (OutOfBoundsDeadline==0) { OutOfBoundsDeadline=Now+4.f; ForceNetUpdate(); }
    else if (Now>=OutOfBoundsDeadline)
    {
        TGuardValue<bool> BoundaryDamage(bApplyingBoundaryDamage,true);
        UGameplayStatics::ApplyDamage(this,Health,nullptr,nullptr,UDamageType::StaticClass());
    }
}

void ARifleViewCharacter::Respawn()
{
    if (!ATriggerMatchState::AllowsCombat(GetWorld())) return;
    if (PilotDrone) return;
    AController* Player = Controller;
    AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
    if (!Player || !Mode) { Destroy(); return; }
    Player->UnPossess();
    Mode->RestartPlayer(Player);
    if (!Player->GetPawn())
    {
        // Keep the controller attached so a blocked spawn can be retried instead of losing the player.
        Player->Possess(this);
        GetWorldTimerManager().SetTimer(RespawnTimer, this, &ARifleViewCharacter::Respawn, 1.f, false);
        return;
    }
    if (auto* NewPawn = Cast<ARifleViewCharacter>(Player->GetPawn()))
    {
        if (auto* PC=Cast<APlayerController>(Player)) PC->ClientSetViewTarget(NewPawn);
        NewPawn->ProtectionEndsAt = GetWorld()->GetTimeSeconds() + 5.f;
        NewPawn->ForceNetUpdate();
    }
    SetLifeSpan(FMath::Max(.1f,10.f-(GetWorld()->GetTimeSeconds()-DeathTime)));
}
// [AI] 끝
