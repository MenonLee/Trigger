// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "TriggerCombatArea.h"
#include "Components/SplineComponent.h"
#include "EngineUtils.h"

ATriggerCombatArea::ATriggerCombatArea()
{
    Boundary = CreateDefaultSubobject<USplineComponent>(TEXT("Boundary"));
    SetRootComponent(Boundary);
    Boundary->SetClosedLoop(true);
    Boundary->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
ATriggerCombatArea* ATriggerCombatArea::Find(UWorld* World)
{
    for (TActorIterator<ATriggerCombatArea> It(World); It; ++It) return *It;
    return nullptr;
}
bool ATriggerCombatArea::ContainsLocation(FVector Location) const
{
    if (Location.Z < MinimumZ || Location.Z > MaximumZ) return false;
    TArray<FVector2D> Polygon;
    for (int32 I=0; I<Boundary->GetNumberOfSplinePoints(); ++I)
        Polygon.Add(FVector2D(Boundary->GetLocationAtSplinePoint(I,ESplineCoordinateSpace::World)));
    return ContainsPolygon(Polygon,FVector2D(Location));
}
bool ATriggerCombatArea::ContainsPolygon(const TArray<FVector2D>& Polygon, FVector2D Point)
{
    if (Polygon.Num()<3) return false;
    bool Inside = false;
    for (int32 I=0,J=Polygon.Num()-1; I<Polygon.Num(); J=I++)
    {
        const FVector2D A=Polygon[J], B=Polygon[I], Edge=B-A;
        const double T=FMath::Clamp(FVector2D::DotProduct(Point-A,Edge)/FMath::Max(Edge.SizeSquared(),.0001),0.,1.);
        if ((Point-(A+T*Edge)).SizeSquared()<=1.) return true;
        if ((A.Y>Point.Y)!=(B.Y>Point.Y) && Point.X<(B.X-A.X)*(Point.Y-A.Y)/(B.Y-A.Y)+A.X) Inside=!Inside;
    }
    return Inside;
}
// [AI] 끝
