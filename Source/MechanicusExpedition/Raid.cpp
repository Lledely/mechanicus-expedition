#include "ExpeditionMode.h"

#include "Engine/World.h"
#include "InputCoreTypes.h"

namespace
{
constexpr double ExitRadius = 450;
constexpr float ShuttleDelay = 25;
constexpr float EvacDelay = 3;
constexpr float RaidLimit = 12 * 60;
constexpr float LootMass[4] = {12, 1, .6f, .4f};

}

void AExpeditionMode::StartRaid()
{
    for (const FUnit& Unit : Squad) { if (Unit.Model) { Unit.Model->Destroy(); } }
    for (const FUnit& Unit : Enemies) { if (Unit.Model) { Unit.Model->Destroy(); } }
    Squad.Reset();
    Enemies.Reset();
    Beams.Reset();
    Squad.SetNum(3);
    const FVector2D Landing[] = {{760, 3130}, {590, 2980}, {570, 3270}};
    for (int32 Index = 0; Index < Squad.Num(); ++Index)
    {
        FUnit& Unit = Squad[Index];
        const FLoadout& Kit = Loadouts[Index];
        Unit.Position = Landing[Index];
        Unit.Health = Unit.MaxHealth = Kit.Health + Upgrades[1] * 25;
        Unit.Ammo = Kit.Magazine;
        Unit.Reserve = Kit.Reserve + Upgrades[2] * Kit.Magazine * 2;
        SpawnUnit(Unit, Index);
    }

    auto Guard = [&](FVector2D Position, bool bElite = false)
    {
        FUnit& Unit = Enemies.AddDefaulted_GetRef();
        Unit.Position = Unit.Home = Position;
        Unit.bElite = bElite;
        Unit.Health = Unit.MaxHealth = bElite ? 255 : 86;
        SpawnUnit(Unit, -1);
    };
    Guard({2220, 3470});
    Guard({3520, 3530});
    Guard({6290, 3730});
    Guard({6480, 3450}, true);
    Guard({4840, 1730});
    Guard({6230, 1920});
    Guard({4460, 5280});
    Guard({7200, 5200});
    Guard({8580, 4580});
    Guard({8650, 2250});
    Guard({8050, 1040});
    for (FSite& Site : Sites) { Site.bUsed = false; }

    Phase = EPhase::Raid;
    bSkillSetup = false;
    TrainingEarned = 0;
    Active = 0;
    Recipient = 1;
    Medkits = 2 + Upgrades[0] * 2;
    TimeLeft = RaidLimit;
    RaidTime = 0;
    ShuttleTime = -1;
    ExtractTime = 0;
    bMap = false;
    bPower = false;
    bSuccess = false;
    CurrentExit = ESite::Count;
    DebriefExit = ESite::Count;
    Shots = Switches = Orders = Kills = Survivors = 0;
    for (int32& Amount : Secured) { Amount = 0; }
    Fog.Init(EFogCell::Unknown, FogColumns * FogRows);
    UntilFogUpdate = 0;
    RefreshVisibility(0);
    CameraFocus = Squad[Active].Position;
    Aim = CameraFocus + FVector2D(560, 0);
    Tell(TEXT("Задача: забрать археотех из архива и эвакуироваться."));
    Play(ECue::Use);
}

void AExpeditionMode::EndRaid(bool bExtracted, ESite Exit, const FString& Reason)
{
    if (Phase != EPhase::Raid) { return; }
    Phase = EPhase::Debrief;
    Result = Reason;
    DebriefExit = Exit;
    for (const FUnit& Unit : Squad)
    {
        if (!Unit.Alive() || !bExtracted) { continue; }
        ++Survivors;
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Secured[Index] += Unit.Loot[Index];
            Stash[Index] += Unit.Loot[Index];
        }
    }
    bSuccess = bExtracted && Secured[0] > 0;
    if (bExtracted && !bSuccess)
    {
        Result = TEXT("Отряд эвакуировался с добычей. Археотех не доставлен.");
    }
    if (bExtracted && (Kills > 0 || Secured[0] + Secured[1] + Secured[2] + Secured[3] > 0))
    {
        TrainingEarned = bSuccess ? 2 : 1;
        Training = FMath::Min(9999, Training + TrainingEarned);
    }
    ++RaidNumber;
    SaveShip();
    UE_LOG(LogTemp, Display, TEXT("EXPEDITION_RESULT raid=%d exit=%d duration=%.1f kills=%d orders=%d switches=%d shots=%d survivors=%d loot=%d/%d/%d/%d"),
        RaidNumber, int32(Exit), RaidTime, Kills, Orders, Switches, Shots,
        Survivors, Secured[0], Secured[1], Secured[2], Secured[3]);
    Play(bExtracted ? ECue::Success : ECue::Failure);
}

void AExpeditionMode::SwapTo(int32 Index)
{
    if (!Squad.IsValidIndex(Index) || Index == Active || !Squad[Index].Alive()) { return; }
    const int32 Previous = Active;
    Active = Index;
    Squad[Active].Order = EOrder::Follow;
    Squad[Active].Path.Reset();
    if (Squad[Previous].Alive())
    {
        Squad[Previous].Order = EOrder::Follow;
        Recipient = Previous;
    }
    else
    {
        Recipient = INDEX_NONE;
        for (int32 Member = 0; Member < Squad.Num(); ++Member)
        {
            if (Member != Active && Squad[Member].Alive()) { Recipient = Member; break; }
        }
    }
    ++Switches;
}

void AExpeditionMode::GiveOrder(EOrder Order, int32 Target)
{
    if (!Squad.IsValidIndex(Recipient) || Recipient == Active || !Squad[Recipient].Alive())
    {
        Tell(TEXT("Нет бойца, который может принять приказ."));
        return;
    }
    if (Order == EOrder::Attack &&
        (!Enemies.IsValidIndex(Target) || !Enemies[Target].Alive() || !CanSeePoint(Enemies[Target].Position)))
    {
        Tell(TEXT("Отряд не видит эту цель."));
        return;
    }
    FUnit& Unit = Squad[Recipient];
    Unit.Order = Order;
    Unit.Target = Target;
    Unit.Path.Reset();
    Unit.Repath = 0;
    ++Orders;
    Tell(FString::Printf(TEXT("%s  /  %s"), Loadouts[Recipient].Name, OrderName(Order)));
}

void AExpeditionMode::TickRaid(AExpeditionController& Controller, float Delta)
{
    if (Controller.WasInputKeyJustPressed(EKeys::One)) { SwapTo(0); }
    if (Controller.WasInputKeyJustPressed(EKeys::Two)) { SwapTo(1); }
    if (Controller.WasInputKeyJustPressed(EKeys::Three)) { SwapTo(2); }

    if (Controller.WasInputKeyJustPressed(EKeys::Tab))
    {
        for (int32 Offset = 1; Offset <= Squad.Num(); ++Offset)
        {
            const int32 Next = (Recipient + Offset) % Squad.Num();
            if (Next != Active && Squad[Next].Alive()) { Recipient = Next; break; }
        }
    }
    if (Controller.WasInputKeyJustPressed(EKeys::M)) { bMap = !bMap; }

    FVector Origin;
    FVector Direction;
    if (Controller.DeprojectMousePositionToWorld(Origin, Direction) && Direction.Z < -.01)
    {
        const FVector Point = Origin + Direction * ((42 - Origin.Z) / Direction.Z);
        Aim = FVector2D(Point.Y, Point.X);
    }

    FUnit& Player = Squad[Active];
    const auto Held = [&](FKey Key) { return Controller.IsInputKeyDown(Key) ? 1 : 0; };
    const FVector2D Movement(Held(EKeys::D) - Held(EKeys::A), Held(EKeys::W) - Held(EKeys::S));
    Move(Player, Movement.GetSafeNormal(), Speed(Player, Active), Delta);
    const FVector2D Facing = (Aim - Player.Position).GetSafeNormal();
    if (!Facing.IsNearlyZero()) { Player.Facing = Facing; }

    if (Controller.WasInputKeyJustPressed(EKeys::F)) { GiveOrder(EOrder::Follow); }
    if (Controller.WasInputKeyJustPressed(EKeys::G)) { GiveOrder(EOrder::Hold); }
    if (Controller.WasInputKeyJustPressed(EKeys::V))
    {
        for (FUnit& Unit : Squad)
        {
            Unit.Order = EOrder::Follow;
            Unit.Path.Reset();
            Unit.Repath = 0;
        }
        ++Orders;
        Tell(TEXT("Весь отряд следует за вами."));
    }
    if (Controller.WasInputKeyJustPressed(EKeys::Q))
    {
        const int32 Target = EnemyUnderAim(145);
        if (Target != INDEX_NONE) { GiveOrder(EOrder::Attack, Target); }
        else { Tell(TEXT("Наведитесь мышью на противника и нажмите Q.")); }
    }
    if (Controller.WasInputKeyJustPressed(EKeys::E))
    {
        int32 Site = SiteUnderAim();
        if (!Sites.IsValidIndex(Site) || FVector2D::Distance(Sites[Site].Position, Player.Position) > UseRange)
        {
            Site = NearbySite(Player.Position);
        }
        if (Site != INDEX_NONE) { TryUse(Active, Site); }
        else { Tell(TEXT("Подойдите к объекту, чтобы взаимодействовать.")); }
    }
    if (Controller.WasInputKeyJustPressed(EKeys::RightMouseButton))
    {
        const int32 Site = SiteUnderAim();
        if (Site != INDEX_NONE) { GiveOrder(EOrder::Use, Site); }
        else { Tell(TEXT("Наведитесь на объект и отдайте приказ ПКМ.")); }
    }

    if (!bMap)
    {
        const bool bOrderSkill = Controller.IsInputKeyDown(EKeys::LeftShift) || Controller.IsInputKeyDown(EKeys::RightShift);
        if (Controller.WasInputKeyJustPressed(EKeys::Z)) { ActivateSkill(bOrderSkill ? Recipient : Active, 0); }
        if (Controller.WasInputKeyJustPressed(EKeys::X)) { ActivateSkill(bOrderSkill ? Recipient : Active, 1); }
    }

    if (Controller.WasInputKeyJustPressed(EKeys::H)) { Heal(); }
    if (Controller.WasInputKeyJustPressed(EKeys::R)) { ReloadUnit(Player, Active); }
    if (Controller.IsInputKeyDown(EKeys::LeftMouseButton) && !bMap) { PlayerFire(); }
    if (Controller.WasInputKeyJustPressed(EKeys::Escape))
    {
        EndRaid(false, ESite::Count, TEXT("Отряд отозван. Добыча рейда потеряна."));
        return;
    }

    RaidTime += Delta;
    TimeLeft = FMath::Max(0.f, TimeLeft - Delta);
    if (TimeLeft == 0)
    {
        EndRaid(false, ESite::Count, TEXT("Окно эвакуации закрылось."));
        return;
    }

    if (ShuttleTime > 0)
    {
        ShuttleTime = FMath::Max(0.f, ShuttleTime - Delta);
        if (ShuttleTime == 0)
        {
            Tell(TEXT("Шаттл на площадке. Соберите отряд в зоне A и нажмите E."));
            Play(ECue::Alarm);
        }
    }

    for (FBeam& Beam : Beams) { Beam.Life -= Delta; }
    Beams.RemoveAll([](const FBeam& Beam) { return Beam.Life <= 0; });
    TickCombat(Delta);
    if (Phase != EPhase::Raid) { return; }
    TickExtraction(Delta);
    for (FUnit& Unit : Squad) { UpdateModel(Unit); }
    for (FUnit& Unit : Enemies) { UpdateModel(Unit); }
    RefreshVisibility(Delta);
}

float AExpeditionMode::Burden(const FUnit& Unit) const
{
    float ResultMass = 0;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        ResultMass += LootMass[Index] * Unit.Loot[Index];
    }
    return ResultMass;
}

float AExpeditionMode::Speed(const FUnit& Unit, int32 RoleIndex) const
{
    const FLoadout& Loadout = Loadouts[RoleIndex];
    return Loadout.Speed * FMath::Clamp(1 - .25f * Burden(Unit) / Loadout.Capacity, .52f, 1.f);
}

int32 AExpeditionMode::SiteUnderAim(double Radius) const
{
    int32 Best = INDEX_NONE;
    double Distance = FMath::Square(Radius);
    for (int32 Index = 0; Index < Sites.Num(); ++Index)
    {
        const double Candidate = FVector2D::DistSquared(Aim, Sites[Index].Position);
        if (!Sites[Index].bUsed && Candidate < Distance)
        {
            Best = Index;
            Distance = Candidate;
        }
    }
    return Best;
}

int32 AExpeditionMode::NearbySite(FVector2D Position) const
{
    int32 Best = INDEX_NONE;
    double Distance = FMath::Square(UseRange);
    for (int32 Index = 0; Index < Sites.Num(); ++Index)
    {
        const FSite& Site = Sites[Index];
        const double Candidate = FVector2D::DistSquared(Position, Site.Position);
        if (!Site.bUsed && Candidate < Distance && Trace(Position, Site.Position) >= 1)
        {
            Best = Index;
            Distance = Candidate;
        }
    }
    return Best;
}

bool AExpeditionMode::IsReady(ESite Exit) const
{
    return Exit == ESite::Airlock || (Exit == ESite::Lift && bPower) ||
        (Exit == ESite::Shuttle && ShuttleTime == 0);
}

void AExpeditionMode::TryUse(int32 UnitIndex, int32 SiteIndex)
{
    if (Phase != EPhase::Raid || !Squad.IsValidIndex(UnitIndex) || !Sites.IsValidIndex(SiteIndex))
    {
        return;
    }
    FUnit& Unit = Squad[UnitIndex];
    FSite& Site = Sites[SiteIndex];
    if (!Unit.Alive() || Site.bUsed || FVector2D::Distance(Unit.Position, Site.Position) > UseRange ||
        Trace(Unit.Position, Site.Position) < 1)
    {
        return;
    }

    switch (Site.Kind)
    {
        case ESite::Key:
            ++Unit.Keys;
            Tell(TEXT("Карта доступа в отряде. Она откроет тайник рядом с архивом."));
            break;
        case ESite::Relic:
            ++Unit.Loot[0];
            Tell(FString::Printf(TEXT("%s несёт археотех. Груз замедляет бойца."), Loadouts[UnitIndex].Name));
            break;
        case ESite::Alloy:
            Unit.Loot[1] += 4;
            Tell(TEXT("+4 сплава и детали. Эвакуируйте их для улучшения корабля."));
            break;
        case ESite::Data:
            ++Unit.Loot[2];
            Tell(TEXT("+1 архив данных. Запись об эксперименте сохранится после эвакуации."));
            break;
        case ESite::Cache:
        {
            FUnit* Carrier = Squad.FindByPredicate([](const FUnit& Member) { return Member.Alive() && Member.Keys > 0; });
            if (!Carrier) { Tell(TEXT("Тайник заперт. Карта доступа лежит в литейном цехе.")); return; }
            --Carrier->Keys;
            Unit.Loot[1] += 4;
            ++Unit.Loot[3];
            Tell(TEXT("Тайник вскрыт. +4 детали, +1 образец."));
            break;
        }
        case ESite::Medkit:
            Medkits += 2;
            Tell(TEXT("+2 комплекта лечения."));
            break;
        case ESite::Power:
            bPower = true;
            Tell(TEXT("Питание подано. Грузовой лифт B доступен."));
            break;
        case ESite::Shuttle:
            if (ShuttleTime < 0)
            {
                ShuttleTime = ShuttleDelay;
                CallReinforcements();
                Tell(TEXT("Шаттл вызван. Держите площадку 25 секунд."));
                Play(ECue::Alarm);
                return;
            }
            if (ShuttleTime > 0) { Tell(TEXT("Шаттл ещё в пути.")); return; }
            break;
        case ESite::Lift:
            if (!bPower) { Tell(TEXT("Лифт обесточен. Включите реле в машинном зале.")); return; }
            break;
        default:
            break;
    }

    Play(ECue::Use);
    if (Site.Kind >= ESite::Shuttle)
    {
        if (CurrentExit != Site.Kind)
        {
            CurrentExit = Site.Kind;
            ExtractTime = 0;
        }
        Tell(TEXT("Соберите всех живых бойцов в зоне выхода. V — общий сбор."));
    }
    else
    {
        Site.bUsed = true;
    }
}

void AExpeditionMode::TickExtraction(float Delta)
{
    if (CurrentExit == ESite::Count || !IsReady(CurrentExit)) { return; }
    const FSite& Site = Sites[static_cast<int32>(CurrentExit)];
    const bool bTogether = !Squad.ContainsByPredicate([&](const FUnit& Unit)
    {
        return Unit.Alive() && FVector2D::Distance(Unit.Position, Site.Position) > ExitRadius;
    });
    ExtractTime = bTogether ? ExtractTime + Delta : 0;
    if (ExtractTime >= EvacDelay)
    {
        EndRaid(true, CurrentExit, TEXT("Эвакуация завершена. Груз выживших доставлен на корабль."));
    }
}

void AExpeditionMode::Heal()
{
    FUnit& Unit = Squad[Active];
    if (Medkits <= 0) { Tell(TEXT("Лечебные припасы закончились.")); return; }
    if (Unit.Health >= Unit.MaxHealth) { Tell(TEXT("Боец полностью здоров.")); return; }
    --Medkits;
    Unit.Health = FMath::Min(Unit.MaxHealth, Unit.Health + 52);
    Play(ECue::Use);
    Tell(TEXT("Боец восстановил здоровье."));
}

void AExpeditionMode::CallReinforcements()
{
    for (const FVector2D Point : {FVector2D(8000, 5830), {7820, 4770}, {9560, 5650}})
    {
        FUnit& Unit = Enemies.AddDefaulted_GetRef();
        Unit.Position = Point;
        Unit.Home = {9060, 5160};
        Unit.Health = Unit.MaxHealth = 75;
        Unit.Alert = 11;
        SpawnUnit(Unit, -1);
    }
}
