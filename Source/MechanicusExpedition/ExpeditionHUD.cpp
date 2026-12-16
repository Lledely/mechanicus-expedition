#include "ExpeditionHUD.h"

#include "ExpeditionMode.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "RenderUtils.h"
#include "SceneView.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

namespace
{
const FLinearColor Ink(.031f, .046f, .051f, .97f);
const FLinearColor Trim(.18f, .24f, .23f, 1);
const FLinearColor White(.89f, .92f, .89f);
const FLinearColor Ash(.58f, .66f, .65f);
const FLinearColor Gold(.98f, .67f, .34f);
const FLinearColor Mint(.37f, .88f, .72f);
const FLinearColor Red(.99f, .34f, .29f);
const FLinearColor Slate(.087f, .129f, .134f, 1);

FString Clock(float Seconds)
{
    const int32 T = FMath::CeilToInt(Seconds);
    return FString::Printf(TEXT("%02d:%02d"), T / 60, T % 60);
}

const TCHAR* LootNames[] = { TEXT("Археотех"), TEXT("Детали"), TEXT("Данные"), TEXT("Образцы") };
}

void AExpeditionHUD::Rect(float X, float Y, float W, float H, FLinearColor Color)
{
    DrawRect(Color, X * Scale, Y * Scale, W * Scale, H * Scale);
}

void AExpeditionHUD::Line(FVector2D Start, FVector2D End, FLinearColor Color, float Thickness)
{
    DrawLine(Start.X * Scale, Start.Y * Scale, End.X * Scale, End.Y * Scale, Color, Thickness * Scale);
}

void AExpeditionHUD::Label(const FString& Value, float X, float Y, float Size, FLinearColor Color)
{
    UFont* Font = GEngine->GetMediumFont();
    FCanvasTextItem Item(FVector2D(X, Y) * Scale, FText::FromString(Value), Font, Color);
    Item.Scale = FVector2D(Size * Scale);
    Item.EnableShadow(FLinearColor(0, 0, 0, .76f));
    Canvas->DrawItem(Item);
}

void AExpeditionHUD::Center(const FString& Value, float X, float Y, float Size, FLinearColor Color)
{
    float TextWidth;
    float TextHeight;
    GetTextSize(Value, TextWidth, TextHeight, GEngine->GetMediumFont(), Size * Scale);
    Label(Value, X - TextWidth / (2 * Scale), Y, Size, Color);
}

void AExpeditionHUD::Frame(float X, float Y, float W, float H)
{
    Rect(X, Y, W, H, Ink);
    Rect(X, Y, W, 1, Trim);
    Rect(X, Y + H - 1, W, 1, Trim);
    Rect(X, Y, 1, H, Trim);
    Rect(X + W - 1, Y, 1, H, Trim);
}

bool AExpeditionHUD::Locate(FVector Point, FVector2D& Screen) const
{
    if (!PlayerOwner->ProjectWorldLocationToScreen(Point, Screen)) { return false; }
    Screen /= Scale;
    return Screen.X >= -40 && Screen.Y >= -40 && Screen.X <= Width + 40 && Screen.Y <= Height + 40;
}

void AExpeditionHUD::DrawHUD()
{
    Super::DrawHUD();
    const AExpeditionMode* Game = GetWorld()->GetAuthGameMode<AExpeditionMode>();
    if (!Game || !Canvas || !PlayerOwner) { return; }
    Scale = FMath::Min(Canvas->SizeX / 1600.f, Canvas->SizeY / 900.f);
    Width = Canvas->SizeX / Scale;
    Height = Canvas->SizeY / Scale;

    switch (Game->Phase)
    {
        case EPhase::Ship:
            if (Game->bSkillSetup) { SkillSetup(*Game); }
            else { Ship(*Game); }
            break;
        case EPhase::Raid: Raid(*Game); break;
        case EPhase::Debrief: Debrief(*Game); break;
    }
}

void AExpeditionHUD::Radar(const AExpeditionMode& Game, float X, float Y, float W, float H, bool bLarge)
{
    Frame(X, Y, W, H + 38);
    Label(bLarge ? TEXT("КАРТА КОМПЛЕКСА") : TEXT("МИНИКАРТА  [M]"), X + 13, Y + 9, .8f, Ash);
    X += 13;
    Y += 32;
    W -= 26;
    H -= 5;
    const auto Plot = [&](FVector2D Point) { return FVector2D(X + Point.X * W / 10000, Y + H - Point.Y * H / 6200); };
    const auto GridLine = [&](double X1, double Y1, double X2, double Y2, FLinearColor Color, float Weight)
    {
        Line(Plot({X1, Y1}), Plot({X2, Y2}), Color, Weight);
    };
    Rect(X, Y, W, H, FLinearColor(.047f, .072f, .077f));
    for (int32 Grid = 1000; Grid < 10000; Grid += 1000) { GridLine(Grid, 0, Grid, 6200, Slate, 1); }
    for (int32 Grid = 1000; Grid < 6200; Grid += 1000) { GridLine(0, Grid, 10000, Grid, Slate, 1); }
    for (const int32 Lane : {750, 3150, 5210})
    {
        GridLine(360, Lane, 9660, Lane, FLinearColor(.15f, .20f, .19f), bLarge ? 4 : 2);
    }
    for (const FBarrier& Barrier : Game.Barriers)
    {
        const FVector2D Corner = Plot(Barrier.Position + FVector2D(-Barrier.HalfSize.X, Barrier.HalfSize.Y));
        Rect(Corner.X, Corner.Y, Barrier.HalfSize.X * W / 5000., Barrier.HalfSize.Y * H / 3100.,
             FLinearColor(.27f, .32f, .31f));
    }

    const bool bInRaid = Game.Phase == EPhase::Raid;
    if (bInRaid)
    {
        const float CellWidth = W / Game.FogColumns;
        const float CellHeight = H / Game.FogRows;
        for (int32 Row = 0; Row < Game.FogRows; ++Row)
        {
            int32 Column = 0;
            while (Column < Game.FogColumns)
            {
                const int32 First = Column;
                const EFogCell Fog = Game.Fog[Row * Game.FogColumns + Column];
                do { ++Column; }
                while (Column < Game.FogColumns && Game.Fog[Row * Game.FogColumns + Column] == Fog);
                if (Fog == EFogCell::Visible) { continue; }
                const FLinearColor Shade = Fog == EFogCell::Unknown
                    ? FLinearColor(.013f, .021f, .025f, 1)
                    : FLinearColor(.015f, .023f, .028f, .68f);
                Rect(X + First * CellWidth, Y + H - (Row + 1) * CellHeight,
                     (Column - First) * CellWidth, CellHeight, Shade);
            }
        }
    }

    if (bLarge)
    {
        const auto Zone = [&](const TCHAR* Name, FVector2D Point)
        {
            if (bInRaid && Game.FogAt(Point) == EFogCell::Unknown) { return; }
            const FVector2D At = Plot(Point);
            Center(Name, At.X, At.Y, .82f, Ash);
        };
        Zone(TEXT("ЭСТАКАДА"), {2940, 5640});
        Zone(TEXT("ЛИТЕЙНЫЙ ЦЕХ"), {2970, 4680});
        Zone(TEXT("АРХИВ"), {5520, 4120});
        Zone(TEXT("МАШИННЫЙ ЗАЛ"), {5520, 2530});
        Zone(TEXT("СКЛАД ЗАПЧАСТЕЙ"), {2700, 2020});
        Zone(TEXT("СЕРВИСНЫЙ ОБХОД"), {4860, 585});
        Zone(TEXT("ВЫСАДКА"), {890, 3870});
    }
    for (const FSite& Site : Game.Sites)
    {
        if (Site.bUsed || (bInRaid && Site.Kind < ESite::Shuttle && Game.FogAt(Site.Position) == EFogCell::Unknown &&
            !Game.CanSeePoint(Site.Position))) { continue; }
        const FVector2D At = Plot(Site.Position);
        if (Site.Kind >= ESite::Shuttle)
        {
            const FLinearColor Color = Game.IsReady(Site.Kind) ? Mint : Gold;
            const TCHAR Letter = TEXT("ABC")[static_cast<int32>(Site.Kind) - static_cast<int32>(ESite::Shuttle)];
            Rect(At.X - 8, At.Y - 8, 16, 16, Color);
            Center(FString::Chr(Letter), At.X, At.Y - 8, .8f, Ink);
        }
        else
        {
            const float Radius = Site.Kind == ESite::Relic || Site.Kind == ESite::Power ? 4 : 2;
            Rect(At.X - Radius, At.Y - Radius, Radius * 2, Radius * 2, Site.Kind == ESite::Power ? Mint : Gold);
        }
    }
    for (int32 Index = 0; Index < Game.Squad.Num(); ++Index)
    {
        const FUnit& Unit = Game.Squad[Index];
        if (!Unit.Alive()) { continue; }
        const FVector2D At = Plot(Unit.Position);
        const float Radius = Index == Game.Active ? 5 : 3;
        const FLinearColor Color = Game.Loadouts[Index].Color;
        Rect(At.X - Radius, At.Y - Radius, Radius * 2, Radius * 2, Color);
        if (Index == Game.Active)
        {
            const FVector2D Facing(Unit.Facing.X, -Unit.Facing.Y);
            Line(At + Facing * 5, At + Facing * 12, Color, 2);
        }
    }
    for (const FUnit& Enemy : Game.Enemies)
    {
        if (!bInRaid || !Enemy.Alive() || !Game.CanSeePoint(Enemy.Position)) { continue; }
        const FVector2D At = Plot(Enemy.Position);
        Rect(At.X - 3, At.Y - 3, 6, 6, Red);
    }
    if (bLarge)
    {
        Label(TEXT("A   вызов шаттла, ожидание 25 с      B   питание из машинного зала      C   всегда доступен"), X, Y + H + 5, .82f, White);
    }
}

void AExpeditionHUD::DrawWorldFog(const AExpeditionMode& Game)
{
    const ULocalPlayer* LocalPlayer = PlayerOwner->GetLocalPlayer();
    FSceneViewProjectionData Projection;
    if (!LocalPlayer || !LocalPlayer->ViewportClient ||
        !LocalPlayer->GetProjectionData(LocalPlayer->ViewportClient->Viewport, Projection))
    {
        return;
    }
    const FIntRect View = Projection.GetConstrainedViewRect();
    const FMatrix ViewProjection = Projection.ComputeViewProjectionMatrix();
    const int32 Stride = Game.FogColumns + 1;
    TArray<FVector2D> Corners;
    TBitArray<> Projectable(false, Stride * (Game.FogRows + 1));
    Corners.SetNumUninitialized(Projectable.Num());
    for (int32 Row = 0; Row <= Game.FogRows; ++Row)
    {
        for (int32 Column = 0; Column <= Game.FogColumns; ++Column)
        {
            const int32 Index = Row * Stride + Column;
            const FVector Ground = Game.WorldPoint({Column * Game.FogCellSize, Row * Game.FogCellSize});
            Projectable[Index] = FSceneView::ProjectWorldToScreen(Ground, View, ViewProjection, Corners[Index], true);
        }
    }

    TArray<FCanvasUVTri> Triangles;
    Triangles.Reserve(Game.Fog.Num());
    for (int32 Row = 0; Row < Game.FogRows; ++Row)
    {
        for (int32 Column = 0; Column < Game.FogColumns; ++Column)
        {
            const EFogCell Cell = Game.Fog[Row * Game.FogColumns + Column];
            if (Cell == EFogCell::Visible) { continue; }
            const int32 A = Row * Stride + Column;
            const int32 B = A + 1;
            const int32 C = A + Stride + 1;
            const int32 D = A + Stride;
            if (!Projectable[A] || !Projectable[B] || !Projectable[C] || !Projectable[D]) { continue; }

            FBox2D Bounds(ForceInit);
            Bounds += Corners[A];
            Bounds += Corners[B];
            Bounds += Corners[C];
            Bounds += Corners[D];
            if (Bounds.Max.X < View.Min.X || Bounds.Min.X > View.Max.X ||
                Bounds.Max.Y < View.Min.Y || Bounds.Min.Y > View.Max.Y) { continue; }
            const FLinearColor Shade(.008f, .015f, .022f, Cell == EFogCell::Unknown ? .91f : .57f);
            const auto Triangle = [&](int32 First, int32 Second, int32 Third)
            {
                FCanvasUVTri& Tri = Triangles.AddDefaulted_GetRef();
                Tri.V0_Pos = Corners[First];
                Tri.V1_Pos = Corners[Second];
                Tri.V2_Pos = Corners[Third];
                Tri.V0_UV = Tri.V1_UV = Tri.V2_UV = FVector2D::ZeroVector;
                Tri.V0_Color = Tri.V1_Color = Tri.V2_Color = Shade;
            };
            Triangle(A, B, C);
            Triangle(A, C, D);
        }
    }
    if (!Triangles.IsEmpty())
    {
        FCanvasTriangleItem Item(Triangles, GWhiteTexture);
        Item.BlendMode = SE_BLEND_Translucent;
        Canvas->DrawItem(Item);
    }
}

void AExpeditionHUD::Raid(const AExpeditionMode& Game)
{
    DrawWorldFog(Game);
    for (const FBeam& Beam : Game.Beams)
    {
        if (!Game.CanSeePoint(Beam.Start)) { continue; }
        FVector2D Start, End;
        if (Locate(Game.WorldPoint(Beam.Start, 76), Start) && Locate(Game.WorldPoint(Beam.End, 70), End))
        {
            FLinearColor Faint = Beam.Color;
            Faint.A = .34f;
            Line(Start, End, Faint, 7);
            Line(Start, End, Beam.Color, 2);
        }
    }
    for (int32 Index = 0; Index < Game.Sites.Num(); ++Index)
    {
        const FSite& Site = Game.Sites[Index];
        if (Site.bUsed || !Game.CanSeePoint(Site.Position)) { continue; }
        FVector2D At;
        if (!Locate(Game.WorldPoint(Site.Position, 133), At)) { continue; }

        const bool bExit = Site.Kind >= ESite::Shuttle;
        const FLinearColor Color = bExit && Game.IsReady(Site.Kind) ? Mint : Gold;
        const bool bFocus = Game.SiteUnderAim() == Index || Game.NearbySite(Game.Squad[Game.Active].Position) == Index;
        if (bFocus || bExit || Site.Kind == ESite::Relic || Site.Kind == ESite::Power)
        {
            const FString Title = FString::Printf(TEXT("%s%s"), bFocus ? TEXT("[E]  ") : TEXT(""), Game.SiteName(Site.Kind));
            float TextW, TextH;
            GetTextSize(Title, TextW, TextH, GEngine->GetMediumFont(), .72f * Scale);
            Rect(At.X - TextW / (2 * Scale) - 6, At.Y - 17, TextW / Scale + 12, 20, Ink);
            Center(Title, At.X, At.Y - 17, .72f, Color);
        }
        else
        {
            Rect(At.X - 3, At.Y - 3, 6, 6, Color);
        }
        if (bExit && Game.CurrentExit == Site.Kind)
        {
            for (int32 Side = 0; Side < 24; ++Side)
            {
                const double A = Side * UE_DOUBLE_PI / 12;
                const double B = (Side + 1) * UE_DOUBLE_PI / 12;
                FVector2D Start, End;
                if (Locate(Game.WorldPoint(Site.Position + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 450, 15), Start) &&
                    Locate(Game.WorldPoint(Site.Position + FVector2D(FMath::Cos(B), FMath::Sin(B)) * 450, 15), End))
                {
                    Line(Start, End, Color, 2);
                }
            }
        }
    }
    for (int32 Index = 0; Index < Game.Squad.Num(); ++Index)
    {
        const FUnit& Unit = Game.Squad[Index];
        FVector2D At, Feet;
        if (!Unit.Alive() || !Locate(Game.WorldPoint(Unit.Position, 151), At) ||
            !Locate(Game.WorldPoint(Unit.Position, 8), Feet)) { continue; }
        const bool bActive = Index == Game.Active;
        const FLinearColor Color = Unit.HitFlash > 0 ? Red : FLinearColor(Game.Loadouts[Index].Color);
        Rect(At.X - 15, At.Y - 4, 30, 4, Ink);
        Rect(At.X - 15, At.Y - 4, 30 * Unit.Health / Unit.MaxHealth, 4, Color);
        if (bActive || Index == Game.Recipient)
        {
            const float R = bActive ? 26 : 20;
            Line(Feet + FVector2D(-R, 1), Feet + FVector2D(-R, 10), Color, 2);
            Line(Feet + FVector2D(-R, 10), Feet + FVector2D(-R / 2, 10), Color, 2);
            Line(Feet + FVector2D(R, 1), Feet + FVector2D(R, 10), Color, 2);
            Line(Feet + FVector2D(R / 2, 10), Feet + FVector2D(R, 10), Color, 2);
        }
        Center(FString::FromInt(Index + 1), At.X, At.Y - 23, .72f, Color);
    }
    for (const FUnit& Enemy : Game.Enemies)
    {
        if (!Enemy.Alive() || !Game.CanSeePoint(Enemy.Position)) { continue; }
        FVector2D At;
        if (Locate(Game.WorldPoint(Enemy.Position, 142), At))
        {
            Rect(At.X - 20, At.Y, 40, 4, Ink);
            Rect(At.X - 20, At.Y, 40 * Enemy.Health / Enemy.MaxHealth, 4, Red);
            if (Enemy.bElite) { Center(TEXT("ПРЕТОРИАНЕЦ"), At.X, At.Y - 18, .64f, Gold); }
        }
    }

    const float Left = 26;
    const bool bRelic = Game.Squad.ContainsByPredicate([](const FUnit& Unit) { return Unit.Alive() && Unit.Loot[0] > 0; });
    Frame(Left, 23, 424, 79);
    Rect(Left, 23, 3, 79, Gold);
    Label(TEXT("МИССИЯ  /  УТРАЧЕННЫЙ АРХИВ"), Left + 14, 33, .84f, Gold);
    Label(bRelic ? TEXT("Археотех в отряде. Выберите выход.") : TEXT("Заберите археотех из архива."), Left + 14, 59, .98f, White);
    Frame(Width - 180, 23, 154, 79);
    Label(TEXT("ОКНО ВЫХОДА"), Width - 163, 32, .75f, Ash);
    Label(Clock(Game.TimeLeft), Width - 163, 54, 1.52f, Game.TimeLeft < 90 ? Red : White);

    if (Game.ShuttleTime > 0)
    {
        Frame(Width - 252, 112, 226, 43);
        Label(FString::Printf(TEXT("Шаттл прибудет через %d с"), FMath::CeilToInt(Game.ShuttleTime)),
              Width - 238, 123, .88f, Gold);
    }
    if (Game.CurrentExit != ESite::Count)
    {
        const FString Status = Game.ExtractTime > 0
            ? FString::Printf(TEXT("ЭВАКУАЦИЯ  %d"), FMath::CeilToInt(3.f - Game.ExtractTime))
            : TEXT("Соберите отряд в зоне  /  V — общий сбор");
        Frame(Width / 2 - 200, 30, 400, 44);
        Center(Status, Width / 2, 40, .9f, Mint);
    }

    const float Bottom = Height - 148;
    for (int32 Index = 0; Index < Game.Squad.Num(); ++Index)
    {
        const FUnit& Unit = Game.Squad[Index];
        const float X = 26 + Index * 211;
        const bool bActive = Index == Game.Active;
        const FLinearColor Color = Unit.Alive() ? FLinearColor(Game.Loadouts[Index].Color) : Ash;
        Frame(X, Bottom, 199, 101);
        Rect(X, Bottom, 199, bActive ? 4 : 2, Color);
        Label(FString::Printf(TEXT("[%d]  %s"), Index + 1, Game.Loadouts[Index].Name), X + 11, Bottom + 11, .96f, White);
        const TCHAR* Status = !Unit.Alive() ? TEXT("ПОГИБ")
            : bActive ? TEXT("УПРАВЛЕНИЕ") : Unit.SupportTime > 0 ? TEXT("АВТООГОНЬ") : Game.OrderName(Unit.Order);
        Label(Status, X + 11, Bottom + 36, .76f, Color);
        if (Index == Game.Recipient && Unit.Alive()) { Label(TEXT("TAB"), X + 155, Bottom + 37, .72f, Color); }
        Rect(X + 11, Bottom + 64, 177, 6, Slate);
        Rect(X + 11, Bottom + 64, 177 * Unit.Health / Unit.MaxHealth, 6, Color);
        Label(FString::Printf(TEXT("%d HP   %.1f кг"), FMath::CeilToInt(Unit.Health), Game.Burden(Unit)), X + 11, Bottom + 76, .75f, Ash);
    }

    const FUnit& Player = Game.Squad[Game.Active];
    Frame(668, Bottom, 192, 101);
    Label(TEXT("БОЕПРИПАСЫ"), 680, Bottom + 9, .75f, Ash);
    Label(Player.Reload > 0 ? TEXT("ПЕРЕЗАРЯДКА") :
          FString::Printf(TEXT("%02d / %02d"), Player.Ammo, Player.Reserve), 680, Bottom + 31,
          Player.Reload > 0 ? .9f : 1.31f, Player.Ammo == 0 ? Gold : White);
    Label(FString::Printf(TEXT("[H] Медприпасы  %d"), Game.Medkits), 680, Bottom + 72, .79f, Mint);

    RaidSkills(Game, Bottom);

    Frame(26, Height - 37, Width - 52, 23);
    Label(TEXT("WASD  Движение    ЛКМ  Огонь    R  Перезарядка    E  Взаимодействие    TAB  Адресат    F  Следовать    G  Стоять    Q  Атаковать    ПКМ  К объекту    V  Сбор    M  Карта"),
          34, Height - 34, .71f, Ash);
    Radar(Game, Width - 304, Height - 219, 278, 172, false);

    if (Game.NoticeTime > 0)
    {
        Frame(26, Bottom - 46, 834, 34);
        Label(Game.Notice, 38, Bottom - 39, .87f, Gold);
    }
    if (Game.bMap)
    {
        Rect(0, 0, Width, Height, FLinearColor(0, 0, 0, .58f));
        Radar(Game, Width / 2 - 410, Height / 2 - 260, 820, 490, true);
        Center(TEXT("[M]  Закрыть карту"), Width / 2, Height / 2 + 276, .9f, White);
    }
}

void AExpeditionHUD::Ship(const AExpeditionMode& Game)
{
    Rect(0, 0, Width, Height, FLinearColor(.016f, .024f, .026f, .57f));
    const float X = 48;
    Frame(X, 42, 749, Height - 84);
    Rect(X, 42, 4, Height - 84, Gold);
    Label(TEXT("МЕХАНИКУС"), X + 33, 75, 1.17f, Gold);
    Label(TEXT("EXPEDITION"), X + 30, 104, 3.36f, White);
    Label(TEXT("КОРАБЛЬ  /  ПОДГОТОВКА К ВЫЛАЗКЕ"), X + 34, 185, .91f, Mint);
    Label(TEXT("Заберите археотех из архива мира-кузницы."), X + 34, 243, 1.18f, White);
    Label(TEXT("Вынесенные находки можно потратить на корабле."), X + 34, 274, 1.02f, Ash);
    Rect(X + 34, 322, 680, 1, Trim);

    for (int32 Index = 0; Index < 4; ++Index)
    {
        const float At = X + 34 + Index * 167;
        Label(LootNames[Index], At, 338, .89f, Ash);
        Label(FString::FromInt(Game.Stash[Index]), At, 364, 1.55f, White);
    }

    const TCHAR* Upgrades[] = {TEXT("Медстанция"), TEXT("Броневой отсек"), TEXT("Арсенал")};
    const TCHAR* Effects[] = {TEXT("+2 комплекта лечения"), TEXT("+25 HP каждому бойцу"), TEXT("+2 магазина каждому бойцу")};
    const TCHAR* Prices[] = {TEXT("3 детали"), TEXT("4 детали"), TEXT("1 археотех + 1 данные")};
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const float At = 427 + Index * 62;
        Frame(X + 34, At, 680, 52);
        Label(FString::Printf(TEXT("[%d]  %s"), Index + 1, Upgrades[Index]), X + 46, At + 4, .94f, White);
        Label(Effects[Index], X + 46, At + 27, .78f, Ash);
        Label(Game.Upgrades[Index] ? TEXT("Установлен") : Prices[Index], X + 469, At + 17, .82f,
              Game.Upgrades[Index] ? Mint : Gold);
    }

    if (Game.NoticeTime > 0) { Label(Game.Notice, X + 34, 620, .95f, Gold); }
    Label(TEXT("1 / 2 / 3  Переключение бойца    TAB  Выбор адресата приказа"), X + 34, 666, .84f, Ash);
    Label(FString::Printf(TEXT("[T]  СПОСОБНОСТИ ОТРЯДА     Очки обучения  %d"), Game.Training),
          X + 34, 693, 1.08f, Mint);
    Rect(X + 34, Height - 135, 308, 56, Gold);
    Label(TEXT("[ENTER]  НАЧАТЬ ВЫЛАЗКУ"), X + 51, Height - 119, 1.06f, Ink);
    Label(FString::Printf(TEXT("Вылазка %02d"), Game.RaidNumber + 1), X + 366, Height - 112, .9f, Ash);

    Radar(Game, Width - 741, Height - 483, 693, 370, true);
}

void AExpeditionHUD::RaidSkills(const AExpeditionMode& Game, float Y)
{
    const float X = 872;
    Frame(X, Y, 411, 101);
    const auto Row = [&](int32 Member, float At, bool bCompanion)
    {
        if (!Game.Squad.IsValidIndex(Member) || !Game.Squad[Member].Alive()) { return; }
        const FUnit& Unit = Game.Squad[Member];
        Label(bCompanion ? TEXT("НАПАРНИК  /  SHIFT") : TEXT("АКТИВНЫЙ БОЕЦ"), X + 12, At, .73f,
              FLinearColor(Game.Loadouts[Member].Color));
        for (int32 Slot = 0; Slot < 2; ++Slot)
        {
            const int32 Skill = Game.SkillSlots[Member * 2 + Slot];
            const float Pos = X + 12 + Slot * 198;
            const float Cooldown = Unit.SkillCooldown[Slot];
            const FString Title = Skill == INDEX_NONE ? TEXT("—") : Game.Abilities[Skill].Name;
            const FString Status = Cooldown > 0 ? FString::Printf(TEXT("  %dс"), FMath::CeilToInt(Cooldown)) : TEXT("");
            Label(FString::Printf(TEXT("[%s] %s%s"), Slot == 0 ? TEXT("Z") : TEXT("X"), *Title, *Status),
                  Pos, At + 18, .79f, Skill == INDEX_NONE || Cooldown > 0 ? Ash : White);
        }
    };
    Row(Game.Active, Y + 8, false);
    Rect(X + 12, Y + 48, 385, 1, Trim);
    Row(Game.Recipient, Y + 56, true);
}

void AExpeditionHUD::SkillSetup(const AExpeditionMode& Game)
{
    Rect(0, 0, Width, Height, FLinearColor(.012f, .018f, .022f, .78f));
    const float X = Width / 2 - 578;
    const float Y = Height / 2 - 359;
    Frame(X, Y, 1156, 718);
    Rect(X, Y, 1156, 3, Mint);
    Label(TEXT("СПОСОБНОСТИ ОТРЯДА"), X + 27, Y + 24, 2.25f, White);
    Label(FString::Printf(TEXT("ОЧКИ ОБУЧЕНИЯ  %d"), Game.Training), X + 847, Y + 42, 1.08f, Gold);

    for (int32 Index = 0; Index < 3; ++Index)
    {
        const float At = X + 27 + Index * 369;
        const bool bSelected = Index == Game.SetupMember;
        const FLinearColor Color = bSelected ? FLinearColor(Game.Loadouts[Index].Color) : Trim;
        Frame(At, Y + 100, 352, 54);
        Rect(At, Y + 100, 352, 3, Color);
        Label(FString::Printf(TEXT("[%d]  %s"), Index + 1, Game.Loadouts[Index].Name), At + 15, Y + 115, 1.12f,
              bSelected ? White : Ash);
    }

    for (int32 Index = 0; Index < 3; ++Index)
    {
        const int32 Skill = Game.SetupMember * 3 + Index;
        const int32 Rank = Game.SkillRanks[Skill];
        const float At = Y + 182 + Index * 105;
        const bool bSelected = Index == Game.SetupSelection;
        Frame(X + 27, At, 701, 92);
        Rect(X + 27, At, 3, 92, bSelected ? Mint : Trim);
        if (bSelected) { Rect(X + 30, At + 1, 697, 90, Slate); }
        Label(Game.Abilities[Skill].Name, X + 44, At + 10, 1.15f, White);
        Label(Game.Abilities[Skill].Summary, X + 44, At + 40, .91f, Ash);
        const FString Status = Rank == 0 ? TEXT("Закрыта") : FString::Printf(TEXT("Ранг %d / 3"), Rank);
        Label(Status, X + 578, At + 13, .87f, Rank == 0 ? Gold : Mint);
        Label(FString::Printf(TEXT("Перезарядка  %.0f с"), Game.Abilities[Skill].Cooldown), X + 44, At + 64, .78f, Ash);
    }

    const float Right = X + 752;
    Frame(Right, Y + 182, 378, 303);
    Label(TEXT("КОМПЛЕКТ НА ВЫЛАЗКУ"), Right + 15, Y + 197, .98f, Mint);
    for (int32 Slot = 0; Slot < 2; ++Slot)
    {
        const int32 Equipped = Game.SkillSlots[Game.SetupMember * 2 + Slot];
        const float At = Y + 238 + Slot * 63;
        Label(Slot == 0 ? TEXT("[Z]") : TEXT("[X]"), Right + 15, At, 1.12f, Gold);
        Label(Equipped == INDEX_NONE ? TEXT("Свободный слот") : Game.Abilities[Equipped].Name,
              Right + 70, At, 1.06f, Equipped == INDEX_NONE ? Ash : White);
    }

    const int32 SelectedRank = Game.SkillRanks[Game.SetupMember * 3 + Game.SetupSelection];
    const int32 Cost = Game.TrainingCost(SelectedRank);
    const FString Train = Cost == 0 ? TEXT("Максимальный ранг") :
        FString::Printf(TEXT("[U]  %s  /  %d очк."), SelectedRank == 0 ? TEXT("Открыть") : TEXT("Повысить ранг"), Cost);
    Label(Train, Right + 15, Y + 370, 1.05f, Cost > 0 && Cost <= Game.Training ? Mint : Ash);
    Label(TEXT("[Z / X]  Назначить в слот"), Right + 15, Y + 420, .94f, White);

    Label(TEXT("СТРЕЛКИ ВВЕРХ / ВНИЗ   Выбрать способность"), X + 27, Y + 521, .97f, Ash);
    if (Game.NoticeTime > 0) { Label(Game.Notice, X + 27, Y + 560, .94f, Gold); }
    Rect(X + 27, Y + 627, 275, 52, Gold);
    Label(TEXT("[ENTER]  НАЧАТЬ ВЫЛАЗКУ"), X + 43, Y + 642, 1.03f, Ink);
    Label(TEXT("[T / ESC]  Назад на корабль"), X + 334, Y + 644, 1.04f, White);
}

void AExpeditionHUD::Debrief(const AExpeditionMode& Game)
{
    Rect(0, 0, Width, Height, FLinearColor(.012f, .018f, .022f, .76f));
    const float X = Width / 2 - 407;
    const float Y = Height / 2 - 278;
    const bool bEvacuated = Game.DebriefExit != ESite::Count;
    const FLinearColor Signal = Game.bSuccess ? Mint : bEvacuated ? Gold : Red;
    Frame(X, Y, 814, 556);
    Rect(X, Y, 814, 4, Signal);
    Label(TEXT("ИТОГ ВЫЛАЗКИ"), X + 32, Y + 28, .96f, Signal);
    const TCHAR* Headline = Game.bSuccess ? TEXT("МИССИЯ ВЫПОЛНЕНА") :
        bEvacuated ? TEXT("ЦЕЛЬ НЕ ВЫПОЛНЕНА") : TEXT("ВЫЛАЗКА ПРОВАЛЕНА");
    Label(Headline, X + 29, Y + 65, 2.45f, White);
    Label(Game.Result, X + 32, Y + 130, 1.02f, Ash);

    Rect(X + 32, Y + 181, 750, 1, Trim);
    Label(FString::Printf(TEXT("Выход  %s"), Game.SiteName(Game.DebriefExit)), X + 32, Y + 199, 1.03f, White);
    Label(FString::Printf(TEXT("Время  %s"), *Clock(Game.RaidTime)), X + 370, Y + 199, 1.03f, White);
    Label(FString::Printf(TEXT("Вернулось  %d / 3"), Game.Survivors), X + 595, Y + 199, 1.03f, White);
    Label(FString::Printf(TEXT("Уничтожено  %d     Приказов  %d     Переключений  %d"), Game.Kills, Game.Orders, Game.Switches),
          X + 32, Y + 238, .93f, Ash);
    Label(TEXT("ДОСТАВЛЕНО НА КОРАБЛЬ"), X + 32, Y + 295, .89f, Signal);
    if (Game.TrainingEarned > 0)
    {
        Label(FString::Printf(TEXT("+%d к обучению"), Game.TrainingEarned), X + 603, Y + 295, .93f, Mint);
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const float At = X + 32 + Index * 188;
        Frame(At, Y + 328, 175, 90);
        Label(LootNames[Index], At + 13, Y + 337, .88f, Ash);
        Label(FString::FromInt(Game.Secured[Index]), At + 12, Y + 366, 1.48f, White);
    }
    Rect(X + 32, Y + 466, 308, 56, Signal);
    Label(TEXT("[ENTER]  НА КОРАБЛЬ"), X + 49, Y + 481, 1.04f, Ink);
}
