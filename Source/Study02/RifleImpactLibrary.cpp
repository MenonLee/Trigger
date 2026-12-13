// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "RifleImpactLibrary.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

UDecalComponent* URifleImpactLibrary::SpawnRifleImpact(APawn* Shooter, UMaterialInterface* MetalDecal, UMaterialInterface* WoodDecal)
{
    if (!IsValid(Shooter) || !Shooter->IsLocallyControlled()) return nullptr;
    APlayerController* Controller = Cast<APlayerController>(Shooter->GetController());
    if (!Controller) return nullptr;

    FVector Start;
    FRotator Aim;
    Controller->GetPlayerViewPoint(Start, Aim);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RifleImpact), true, Shooter);
    Query.bReturnPhysicalMaterial = true;
    FHitResult Hit;
    if (!Shooter->GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Aim.Vector() * 20000.f, ECC_Visibility, Query)) return nullptr;

    const EPhysicalSurface Surface = UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get());
    UMaterialInterface* Material = Surface == SurfaceType1 ? MetalDecal : Surface == SurfaceType2 ? WoodDecal : nullptr;
    if (!IsValid(Material) || !Hit.GetComponent()) return nullptr;

    const int32 Grid = Surface == SurfaceType1 ? 8 : 4;
    const int32 Tile = FMath::RandRange(0, Grid * Grid - 1);
    FRotator Rotation = Hit.ImpactNormal.Rotation();
    Rotation.Roll = FMath::FRandRange(-180.f, 180.f);
    const float Radius = Surface == SurfaceType1 ? 3.9f : 5.85f;
    // shortcut: cosmetic local impacts only; replicate confirmed hits when server shooting is added.
    UDecalComponent* Decal = UGameplayStatics::SpawnDecalAttached(Material, FVector(2.f, Radius, Radius), Hit.GetComponent(), Hit.BoneName,
        Hit.ImpactPoint, Rotation, EAttachLocation::KeepWorldPosition, 12.f);
    if (Decal)
    {
        Decal->SetFadeScreenSize(0.001f);
        Decal->SetFadeOut(10.f, 2.f, false);
        if (UMaterialInstanceDynamic* MID = Decal->CreateDynamicMaterialInstance())
            MID->SetVectorParameterValue(TEXT("AtlasOffset"), FLinearColor(float(Tile % Grid) / Grid, float(Tile / Grid) / Grid, 0.f, 0.f));
    }
    return Decal;
}
// [AI] 끝
