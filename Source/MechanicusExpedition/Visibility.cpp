#include "ExpeditionMode.h"

namespace
{
constexpr double SightRange = 1750;
constexpr double AuspexSightRange = 2600;
constexpr float FogRefresh = .10f;
}

bool AExpeditionMode::CanSeePoint(FVector2D Point) const
{
    for (const FUnit& Unit : Squad)
    {
        if (!Unit.Alive()) { continue; }
        const double Range = Unit.ScanTime > 0 ? AuspexSightRange : SightRange;
        if (FVector2D::DistSquared(Unit.Position, Point) <= FMath::Square(Range) &&
            Trace(Unit.Position, Point) >= 1)
        {
            return true;
        }
    }
    return false;
}

EFogCell AExpeditionMode::FogAt(FVector2D Point) const
{
    const int32 X = FMath::FloorToInt(Point.X / FogCellSize);
    const int32 Y = FMath::FloorToInt(Point.Y / FogCellSize);
    if (X < 0 || X >= FogColumns || Y < 0 || Y >= FogRows || Fog.IsEmpty())
    {
        return EFogCell::Unknown;
    }
    return Fog[Y * FogColumns + X];
}

void AExpeditionMode::RefreshVisibility(float Delta)
{
    // Actor visibility follows current sight lines, independently of the fog grid refresh.
    for (FUnit& Enemy : Enemies)
    {
        const bool bHideEnemy = !CanSeePoint(Enemy.Position);
        if (Enemy.Model && Enemy.Model->IsHidden() != bHideEnemy)
        {
            Enemy.Model->SetActorHiddenInGame(bHideEnemy);
        }
    }

    UntilFogUpdate -= Delta;
    if (UntilFogUpdate > 0) { return; }
    UntilFogUpdate = FogRefresh;
    for (int32 Y = 0; Y < FogRows; ++Y)
    {
        for (int32 X = 0; X < FogColumns; ++X)
        {
            const FVector2D Center((X + .5) * FogCellSize, (Y + .5) * FogCellSize);
            EFogCell& Cell = Fog[Y * FogColumns + X];
            if (CanSeePoint(Center))
            {
                Cell = EFogCell::Visible;
            }
            else if (Cell == EFogCell::Visible)
            {
                Cell = EFogCell::Explored;
            }
        }
    }
}
