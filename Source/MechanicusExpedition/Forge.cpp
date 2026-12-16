#include "ExpeditionMode.h"
#include "Algo/Reverse.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
const FColor Steel(53, 65, 69);
const FColor Iron(33, 38, 42);
const FColor Edge(100, 103, 95);
const FColor Brass(173, 113, 53);
const FColor Rust(126, 57, 43);
const FColor Black(20, 25, 30);
const FColor Pale(216, 167, 107);
constexpr double MapWidth = 10000;
constexpr double MapHeight = 6200;
constexpr int32 Cols = 41;
constexpr int32 Rows = 25;
constexpr double Cell = 240;
constexpr double Body = 46;

FVector2D CellPoint(int32 Node)
{
    return FVector2D((Node % Cols + .5) * Cell, (Node / Cols + .5) * Cell);
}

int32 CellNode(FVector2D Point)
{
    const int32 X = FMath::Clamp(FMath::FloorToInt(Point.X / Cell), 0, Cols - 1);
    const int32 Y = FMath::Clamp(FMath::FloorToInt(Point.Y / Cell), 0, Rows - 1);
    return Y * Cols + X;
}
}

AActor* AExpeditionMode::Prop()
{
    AActor* Actor = GetWorld()->SpawnActor<AActor>();
    USceneComponent* Root = NewObject<USceneComponent>(Actor);
    Actor->SetRootComponent(Root);
    Actor->AddInstanceComponent(Root);
    Root->RegisterComponent();
    return Actor;
}

void AExpeditionMode::Piece(AActor& Actor, UStaticMesh* Mesh, FVector Position, FVector Size,
                            FColor Color, float Yaw, bool bShadow)
{
    UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Actor);
    Part->SetupAttachment(Actor.GetRootComponent());
    Part->SetStaticMesh(Mesh);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->SetRelativeLocation(Position);
    Part->SetRelativeRotation(FRotator(0, Yaw, 0));
    Part->SetRelativeScale3D(Size / 100);
    Part->SetCastShadow(bShadow);
    if (!Materials.Contains(Color))
    {
        UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(SurfaceMaterial, this);
        Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(Color));
        Materials.Add(Color, Material);
    }
    Part->SetMaterial(0, Materials.FindRef(Color));
    Actor.AddInstanceComponent(Part);
    Part->RegisterComponent();
}

void AExpeditionMode::BuildForge()
{
    AActor* Forge = Prop();
    FRandomStream Random(821064);
    auto Box = [&](double X, double Y, double Z, double W, double L, double H,
                   FColor Color, float Yaw = 0, bool bShadow = true)
    {
        Piece(*Forge, Cube, WorldPoint({X, Y}, Z), FVector(L, W, H), Color, Yaw, bShadow);
    };
    auto Round = [&](double X, double Y, double Z, double D, double H, FColor Color)
    {
        Piece(*Forge, Cylinder, WorldPoint({X, Y}, Z), FVector(D, D, H), Color);
    };
    auto Wall = [&](double X, double Y, double W, double L, double H, FColor Color)
    {
        Barriers.Add({{X, Y}, {W / 2, L / 2}});
        Box(X, Y, H / 2, W, L, H, Color);
        Box(X, Y, H + 7, W + 16, L + 16, 14, Edge, 0, false);
        Box(X, Y, 20, W + 30, L + 30, 40, Iron, 0, false);
    };
    auto Lamp = [this](double X, double Y, double Z, FColor Color, float Intensity, float Radius)
    {
        APointLight* Light = GetWorld()->SpawnActor<APointLight>(WorldPoint({X, Y}, Z), FRotator::ZeroRotator);
        UPointLightComponent* Glow = Light->PointLightComponent;
        Glow->SetMobility(EComponentMobility::Movable);
        Glow->SetLightColor(FLinearColor(Color));
        Glow->SetIntensity(Intensity);
        Glow->SetAttenuationRadius(Radius);
        Glow->SetCastShadows(false);
    };

    ADirectionalLight* Sun = GetWorld()->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-50, -42, 0));
    CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent())->SetForwardShadingPriority(1);
    Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    Sun->GetLightComponent()->SetIntensity(3.8f);
    Sun->GetLightComponent()->SetLightColor(FLinearColor(FColor(255, 227, 199)));
    ADirectionalLight* Fill = GetWorld()->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-68, 140, 0));
    Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
    Fill->GetLightComponent()->SetIntensity(1.7f);
    Fill->GetLightComponent()->SetLightColor(FLinearColor(FColor(174, 206, 245)));
    Fill->GetLightComponent()->SetCastShadows(false);

    Box(5000, 3100, -180, 12200, 8400, 315, Black, 0, false);
    for (int32 X = 0; X < 20; ++X)
    {
        for (int32 Y = 0; Y < 13; ++Y)
        {
            const uint8 Tone = Random.RandRange(45, 59);
            const bool bWalkway = Y == 1 || Y == 6 || Y == 10;
            const FColor Color = bWalkway ? FColor(Tone + 13, Tone + 14, Tone + 12) : FColor(Tone, Tone + 3, Tone + 4);
            Box(250 + X * 500, 238 + Y * 477, -14, 493, 470, 24, Color, 0, false);
        }
    }
    for (const int32 Y : {580, 910, 3020, 3390, 4880, 5440})
    {
        Box(5000, Y, 1, 9740, 14, 5, Y < 1000 ? Rust : Brass, 0, false);
    }
    for (int32 X = 420; X < 9900; X += 490)
    {
        for (const int32 Y : {540, 3130, 5280})
        {
            Box(X, Y, 2, 112, 16, 5, Edge, 0, false);
        }
    }

    Wall(80, 3100, 160, 6200, 225, Iron);
    Wall(9920, 3100, 160, 6200, 225, Iron);
    Wall(5000, 80, 10000, 160, 225, Iron);
    Wall(5000, 6110, 10000, 180, 225, Iron);
    for (int32 X = 340; X < 9800; X += 590)
    {
        for (const int32 Y : {175, 6010})
        {
            Box(X, Y, 128, 100, 82, 255, Steel);
            Box(X, Y, 196, 60, 98, 21, Brass);
        }
    }

    // Long partitions leave openings onto the gantry, archive passage and service bypass.
    Wall(2120, 4350, 1150, 190, 185, Steel);
    Wall(3890, 4350, 1150, 190, 240, Steel);
    Wall(4180, 3660, 170, 770, 210, Iron);
    Wall(2830, 2550, 2030, 180, 180, Steel);
    Wall(4850, 2720, 160, 1050, 205, Steel);
    Wall(5660, 2850, 740, 165, 165, Steel);
    Wall(6190, 4480, 1680, 165, 240, Iron);
    Wall(7330, 4210, 155, 480, 190, Steel);
    Wall(6650, 2560, 155, 920, 180, Steel);
    Wall(7590, 2670, 980, 175, 170, Steel);
    Wall(8430, 3970, 150, 1280, 225, Steel);
    Wall(8950, 3770, 940, 170, 180, Iron);

    // Low cover along the central lanes. The service airlock has a clear approach.
    for (const FVector2D Point : {FVector2D(1590, 3500), {3400, 2940}, {3660, 2140}, {2240, 1680},
         {4530, 4930}, {6480, 5020}, {7820, 5070}, {8000, 3350}, {7200, 3130}, {6000, 1680},
         {9230, 2900}, {8160, 1690}, {1340, 2120}, {4720, 1090}})
    {
        Wall(Point.X, Point.Y, 220, 137, 104, Rust);
        Box(Point.X - 65, Point.Y, 100, 16, 158, 23, Brass);
        Box(Point.X + 65, Point.Y, 100, 16, 158, 23, Brass);
    }

    // Furnace banks, heat vents, and ribbed pipework.
    for (const int32 X : {2310, 2680, 3600})
    {
        Wall(X, 4050, 240, 160, 200, Iron);
        Box(X, 3960, 145, 174, 16, 48, FColor(232, 94, 31));
        Box(X, 4050, 202, 180, 114, 18, Rust);
        Lamp(X, 3890, 170, FColor(255, 108, 40), 3700, 670);
    }
    for (const int32 X : {4930, 6100, 7140})
    {
        Round(X, 4210, 95, 155, 190, Iron);
        Round(X, 4210, 182, 180, 25, Brass);
    }
    for (const int32 X : {4690, 5090, 6050, 6420})
    {
        Box(X, 2390, 55, 152, 74, 108, Steel);
        for (int32 Rib = -2; Rib <= 2; ++Rib)
        {
            Box(X + Rib * 26, 2390, 115, 10, 92, 12, Brass, 0, false);
        }
    }
    for (const int32 Y : {4700, 4770, 5620})
    {
        Box(5110, Y, 25, 6900, 36, 47, Y == 4770 ? Rust : Steel, 0, false);
        for (int32 X = 1840; X < 8500; X += 340)
        {
            Box(X, Y, 35, 40, 61, 58, Edge, 0, false);
        }
    }

    for (const FSite& Site : Sites)
    {
        const double X = Site.Position.X;
        const double Y = Site.Position.Y;
        const bool bExit = Site.Kind >= ESite::Shuttle;
        const FColor Color = bExit ? FColor(86, 207, 183)
            : Site.Kind == ESite::Relic || Site.Kind == ESite::Cache ? Pale
            : FColor(101, 190, 215);
        if (bExit)
        {
            Round(X, Y, 5, 550, 12, Iron);
            Round(X, Y, 11, 460, 9, Color);
            Round(X, Y, 18, 409, 15, Steel);
            for (int32 Corner = 0; Corner < 8; ++Corner)
            {
                const double Angle = Corner * UE_DOUBLE_PI / 4;
                const double CX = X + FMath::Cos(Angle) * 302;
                const double CY = Y + FMath::Sin(Angle) * 302;
                Box(CX, CY, 21, 64, 34, 30, Brass, Corner * 45);
            }
            Box(X, Y + 330, 125, 480, 45, 250, Iron);
            Box(X, Y + 302, 209, 328, 18, 26, Color);
            Lamp(X, Y + 100, 240, Color, 7800, 980);
        }
        else
        {
            const bool bConsole = Site.Kind == ESite::Relic || Site.Kind == ESite::Power;
            Box(X, Y, 12, bConsole ? 265 : 156, 140, 30, Iron);
            Box(X, Y, 52, bConsole ? 205 : 100, 85, 82, bConsole ? Rust : Steel);
            Box(X, Y - 3, 98, bConsole ? 105 : 57, 48, 16, Color);
            Lamp(X, Y, 165, Color, 3900, 570);
        }
    }

    for (const FVector2D Point : {FVector2D(730, 3170), {1880, 4960}, {4600, 3190},
         {5900, 2130}, {3010, 1450}, {7300, 3760}, {8440, 960}})
    {
        Lamp(Point.X, Point.Y, 490, FColor(242, 151, 75), 9500, 1100);
    }
    Lamp(5490, 3860, 320, FColor(103, 186, 255), 12500, 1150);

    // Recesses outside the playable deck frame the industrial floor.
    for (int32 X = 350; X < 9900; X += 530)
    {
        for (const int32 Y : {-430, 6590})
        {
            Box(X, Y, -20, 145, 330, 290, Iron);
            Box(X, Y, 128, 95, 290, 19, Steel);
            Box(X, Y, -45, 45, 345, 62, Rust);
        }
    }
}

void AExpeditionMode::SpawnUnit(FUnit& Unit, int32 RoleIndex)
{
    Unit.Model = Prop();
    const bool bHostile = RoleIndex < 0;
    const bool bHeavy = RoleIndex == 1 || Unit.bElite;
    const FColor Signal = bHostile ? FColor(249, 62, 49) : Loadouts[RoleIndex].Color.ToFColorSRGB();
    const FColor Armor = bHostile ? Steel : FColor(121, 34, 36);
    AActor& Actor = *Unit.Model;
    const double Width = bHeavy ? 90 : 68;
    auto Block = [&](double X, double Y, double Z, double L, double W, double H, FColor Color)
    {
        Piece(Actor, Cube, FVector(X, Y, Z), FVector(L, W, H), Color);
    };

    // +X faces the target. Move and aim rotate the whole silhouette.
    for (const int32 Side : {-1, 1})
    {
        Block(10, Side * 19, 12, bHeavy ? 49 : 34, bHeavy ? 29 : 23, 23, Iron);
        Block(-2, Side * 19, 39, 24, 21, 45, bHeavy ? Edge : Armor);
        Block(-6, Side * Width * .48, 89, 49, 26, 31, bHeavy ? Brass : Armor);
    }
    Block(0, 0, 77, 51, Width * .73, 52, Armor);
    Block(-32, 0, 86, 27, Width * .62, 58, Iron);
    Block(-39, 0, 107, 12, Width * .49, 12, Signal);
    Piece(Actor, Sphere, FVector(4, 0, 117), FVector(43, 42, 43), bHeavy ? Steel : Armor);
    Block(18, 0, 118, 19, bHeavy ? 34 : 24, 10, Signal);
    Block(43, 31, 77, bHeavy ? 84 : 62, 18, 20, Iron);
    Block(bHeavy ? 81 : 65, 31, 77, 21, 23, 24, Edge);
    if (!bHostile && RoleIndex != 1)
    {
        Block(-26, 0, 43, 13, 57, 58, Armor);
    }
    UpdateModel(Unit);
}

void AExpeditionMode::UpdateModel(FUnit& Unit) const
{
    if (!Unit.Model)
    {
        return;
    }
    const FVector Direction = WorldPoint(Unit.Facing);
    FRotator Rotation = Direction.Rotation();
    if (!Unit.Alive())
    {
        Rotation.Roll = 86;
    }
    Unit.Model->SetActorLocationAndRotation(WorldPoint(Unit.Position, Unit.Alive() ? 0 : 16), Rotation);
}

bool AExpeditionMode::Free(FVector2D Point, double Margin) const
{
    if (Point.X < Margin || Point.Y < Margin || Point.X > MapWidth - Margin || Point.Y > MapHeight - Margin)
    {
        return false;
    }
    for (const FBarrier& Barrier : Barriers)
    {
        const FVector2D Offset = Point - Barrier.Position;
        if (FMath::Abs(Offset.X) <= Barrier.HalfSize.X + Margin &&
            FMath::Abs(Offset.Y) <= Barrier.HalfSize.Y + Margin)
        {
            return false;
        }
    }
    return true;
}

double AExpeditionMode::Trace(FVector2D Start, FVector2D End, double Margin) const
{
    const FVector2D Direction = End - Start;
    double Hit = 1;
    for (const FBarrier& Barrier : Barriers)
    {
        double Near = 0;
        double Far = Hit;
        for (int32 Axis = 0; Axis < 2; ++Axis)
        {
            const double Offset = Start[Axis] - Barrier.Position[Axis];
            const double Half = Barrier.HalfSize[Axis] + Margin;
            const double Speed = Direction[Axis];
            if (FMath::IsNearlyZero(Speed))
            {
                if (FMath::Abs(Offset) > Half)
                {
                    Near = 2;
                    break;
                }
                continue;
            }
            const double A = (-Half - Offset) / Speed;
            const double B = (Half - Offset) / Speed;
            Near = FMath::Max(Near, FMath::Min(A, B));
            Far = FMath::Min(Far, FMath::Max(A, B));
        }
        if (Near <= Far)
        {
            Hit = Near;
        }
    }
    return Hit;
}

void AExpeditionMode::BuildNavGrid()
{
    NavGrid.SetNum(Cols * Rows);
    for (int32 Node = 0; Node < NavGrid.Num(); ++Node)
    {
        NavGrid[Node] = Free(CellPoint(Node), Body + 8);
    }
}

TArray<FVector2D> AExpeditionMode::Route(FVector2D Start, FVector2D End) const
{
    if (Trace(Start, End, Body) >= 1 && Free(End, Body))
    {
        return {End};
    }

    auto Anchor = [&](FVector2D Point, bool bFromStart)
    {
        const int32 Center = CellNode(Point);
        int32 Best = INDEX_NONE;
        double BestDistance = MAX_dbl;
        for (int32 Y = FMath::Max(0, Center / Cols - 3); Y <= FMath::Min(Rows - 1, Center / Cols + 3); ++Y)
        {
            for (int32 X = FMath::Max(0, Center % Cols - 3); X <= FMath::Min(Cols - 1, Center % Cols + 3); ++X)
            {
                const int32 Node = Y * Cols + X;
                const FVector2D Tile = CellPoint(Node);
                const double Distance = FVector2D::DistSquared(Tile, Point);
                if (NavGrid[Node] && Distance < BestDistance && (!bFromStart || Trace(Point, Tile, Body) >= 1))
                {
                    Best = Node;
                    BestDistance = Distance;
                }
            }
        }
        return Best;
    };
    const int32 First = Anchor(Start, true);
    const int32 Last = Anchor(End, false);
    if (First == INDEX_NONE || Last == INDEX_NONE)
    {
        return {};
    }

    TArray<int32> Cost;
    TArray<int32> Previous;
    TArray<int32> Open = {First};
    Cost.Init(MAX_int32, NavGrid.Num());
    Previous.Init(INDEX_NONE, NavGrid.Num());
    Cost[First] = 0;
    auto Estimate = [&](int32 Node)
    {
        return Cost[Node] + FMath::Abs(Node % Cols - Last % Cols) + FMath::Abs(Node / Cols - Last / Cols);
    };
    while (!Open.IsEmpty())
    {
        int32 Best = 0;
        for (int32 Index = 1; Index < Open.Num(); ++Index)
        {
            if (Estimate(Open[Index]) < Estimate(Open[Best])) { Best = Index; }
        }
        const int32 Node = Open[Best];
        Open.RemoveAtSwap(Best, 1, EAllowShrinking::No);
        if (Node == Last)
        {
            TArray<FVector2D> Waypoints;
            if (Free(End, Body) && Trace(CellPoint(Node), End, Body) >= 1)
            {
                Waypoints.Add(End);
            }
            for (int32 Link = Node; Link != INDEX_NONE; Link = Previous[Link])
            {
                Waypoints.Add(CellPoint(Link));
            }
            Algo::Reverse(Waypoints);
            return Waypoints;
        }
        const int32 X = Node % Cols;
        const int32 Y = Node / Cols;
        for (const FIntPoint Offset : {FIntPoint(1, 0), {-1, 0}, {0, 1}, {0, -1}})
        {
            const int32 NX = X + Offset.X;
            const int32 NY = Y + Offset.Y;
            if (NX < 0 || NX >= Cols || NY < 0 || NY >= Rows) { continue; }
            const int32 Next = NY * Cols + NX;
            if (!NavGrid[Next] || Cost[Next] <= Cost[Node] + 1 ||
                Trace(CellPoint(Node), CellPoint(Next), Body) < 1)
            {
                continue;
            }
            Previous[Next] = Node;
            Cost[Next] = Cost[Node] + 1;
            Open.AddUnique(Next);
        }
    }
    return {};
}

void AExpeditionMode::Move(FUnit& Unit, FVector2D Direction, float MoveSpeed, float Delta)
{
    const FVector2D Offset = Direction * MoveSpeed * Delta;
    const FVector2D Horizontal = Unit.Position + FVector2D(Offset.X, 0);
    if (Free(Horizontal, Body)) { Unit.Position = Horizontal; }
    const FVector2D Vertical = Unit.Position + FVector2D(0, Offset.Y);
    if (Free(Vertical, Body)) { Unit.Position = Vertical; }
}

void AExpeditionMode::Advance(FUnit& Unit, FVector2D Goal, float MoveSpeed, float Delta)
{
    if (FVector2D::DistSquared(Unit.Position, Goal) < FMath::Square(32.0))
    {
        return;
    }
    FVector2D Target = Goal;
    if (!Free(Goal, Body) || Trace(Unit.Position, Goal, Body) < 1)
    {
        if (Unit.Repath <= 0 && (Unit.Path.IsEmpty() || FVector2D::Distance(Goal, Unit.PathGoal) > 160))
        {
            Unit.Path = Route(Unit.Position, Goal);
            Unit.PathGoal = Goal;
            Unit.Repath = .25f;
        }
        while (!Unit.Path.IsEmpty() &&
               (FVector2D::DistSquared(Unit.Position, Unit.Path[0]) < FMath::Square(35.0) ||
                (Unit.Path.Num() > 1 && Trace(Unit.Position, Unit.Path[1], Body) >= 1)))
        {
            Unit.Path.RemoveAt(0, 1, EAllowShrinking::No);
        }
        if (Unit.Path.IsEmpty()) { return; }
        Target = Unit.Path[0];
    }
    else
    {
        Unit.Path.Reset();
    }
    const FVector2D Direction = (Target - Unit.Position).GetSafeNormal();
    Unit.Facing = Direction;
    Move(Unit, Direction, MoveSpeed, Delta);
}
