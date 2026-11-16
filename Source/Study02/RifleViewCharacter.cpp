#include "RifleViewCharacter.h"
#include "RifleBodyAnimInstance.h"
#include "RifleHUD.h"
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

ARifleViewCharacter::ARifleViewCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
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
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Assets/Characters/Quantum/Mesh/SKM_QuantumCharacter"));
    GetMesh()->SetSkeletalMesh(Body.Object);
    GetMesh()->SetAnimInstanceClass(URifleBodyAnimInstance::StaticClass());
}

void ARifleViewCharacter::BeginPlay()
{
    Super::BeginPlay();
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
    if (ViewCamera) FirstPersonCameraTransform = ViewCamera->GetRelativeTransform();
    GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0, -90, 0));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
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
}

void ARifleViewCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindKey(EKeys::V, IE_Pressed, this, &ARifleViewCharacter::TogglePerspective);
}

void ARifleViewCharacter::TogglePerspective()
{
    if (!IsLocallyControlled() || !ViewCamera) return;
    bThirdPerson = !bThirdPerson;
    ApplyPerspective();
}

void ARifleViewCharacter::ApplyPerspective()
{
    const bool bFirstPerson = IsLocallyControlled() && !bThirdPerson;
    GetMesh()->SetOwnerNoSee(bFirstPerson);
    ThirdPersonWeapon->SetOwnerNoSee(bFirstPerson);
    for (USkeletalMeshComponent* Component : {FirstPersonHands.Get(), FirstPersonWeapon.Get(), FirstPersonGloves.Get()})
        // Keep perspective hiding independent of the Blueprint equip visibility callbacks.
        if (Component) Component->SetHiddenInGame(!bFirstPerson);
    if (!ViewCamera || !IsLocallyControlled()) return;
    ViewCamera->AttachToComponent(bThirdPerson ? static_cast<USceneComponent*>(ThirdPersonBoom) : GetCapsuleComponent(),
        FAttachmentTransformRules::KeepRelativeTransform, bThirdPerson ? USpringArmComponent::SocketName : NAME_None);
    ViewCamera->SetRelativeTransform(bThirdPerson ? FTransform::Identity : FirstPersonCameraTransform);
}

void ARifleViewCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!IsLocallyControlled()) return;
    // The existing ADS timeline continues to control this camera's FOV in either view.
    if (ViewCamera && bThirdPerson)
    {

        ThirdPersonBoom->TargetArmLength = FMath::FInterpTo(ThirdPersonBoom->TargetArmLength, bAiming ? 160.f : 270.f, DeltaSeconds, 10.f);
    }
}

void ARifleViewCharacter::PawnClientRestart()
{
    Super::PawnClientRestart();
    if (auto* Player = Cast<APlayerController>(Controller))
        if (!Cast<ARifleHUD>(Player->GetHUD())) Player->ClientSetHUD(ARifleHUD::StaticClass());
    auto* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (!Input) return;
    // Replace the pack's separate ADS/speed handlers after Blueprint input delegates are installed.
    const auto& Bindings = Input->GetActionEventBindings();
    for (int32 I = Bindings.Num() - 1; I >= 0; --I)
    {
        const auto* Action = Bindings[I]->GetAction();
        if (Action == AimAction || Action == SprintAction)
            Input->RemoveBindingByHandle(Bindings[I]->GetHandle());
    }
    Input->BindAction(AimAction, ETriggerEvent::Started, this, &ARifleViewCharacter::StartAim);
    Input->BindAction(AimAction, ETriggerEvent::Completed, this, &ARifleViewCharacter::StopAim);
    Input->BindAction(AimAction, ETriggerEvent::Canceled, this, &ARifleViewCharacter::StopAim);
    Input->BindAction(SprintAction, ETriggerEvent::Triggered, this, &ARifleViewCharacter::UpdateSprintShake);
    Input->BindAction(SprintAction, ETriggerEvent::Started, this, &ARifleViewCharacter::StartSprint);
    Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &ARifleViewCharacter::StopSprint);
    Input->BindAction(SprintAction, ETriggerEvent::Canceled, this, &ARifleViewCharacter::StopSprint);
}

void ARifleViewCharacter::StartAim()
{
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
    if (bAiming) bSprintCanceled = true;
    if (bAiming || bSprintCanceled) return;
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
    GetCharacterMovement()->MaxWalkSpeed = bSprinting ? 960.f : (bAiming ? 300.f : 600.f);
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
