#include "ExpeditionMode.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
void TickUnit(FUnit& Unit, float Delta, int32 Magazine)
{
    Unit.Cooldown = FMath::Max(0.f, Unit.Cooldown - Delta);
    Unit.Repath = FMath::Max(0.f, Unit.Repath - Delta);
    Unit.HitFlash = FMath::Max(0.f, Unit.HitFlash - Delta);
    Unit.SupportTime = FMath::Max(0.f, Unit.SupportTime - Delta);
    Unit.ShieldTime = FMath::Max(0.f, Unit.ShieldTime - Delta);
    Unit.ScanTime = FMath::Max(0.f, Unit.ScanTime - Delta);
    Unit.StunTime = FMath::Max(0.f, Unit.StunTime - Delta);
    Unit.RapidTime = FMath::Max(0.f, Unit.RapidTime - Delta);
    for (float& Cooldown : Unit.SkillCooldown) { Cooldown = FMath::Max(0.f, Cooldown - Delta); }
    if (Unit.Reload > 0)
    {
        Unit.Reload -= Delta;
        if (Unit.Reload <= 0)
        {
            const int32 Transfer = FMath::Min(Magazine - Unit.Ammo, Unit.Reserve);
            Unit.Ammo += Transfer;
            Unit.Reserve -= Transfer;
            Unit.Reload = 0;
        }
    }
}
}

int32 AExpeditionMode::EnemyUnderAim(double Radius) const
{
    int32 Best = INDEX_NONE;
    double Distance = FMath::Square(Radius);
    for (int32 Index = 0; Index < Enemies.Num(); ++Index)
    {
        const double Candidate = FVector2D::DistSquared(Aim, Enemies[Index].Position);
        if (Enemies[Index].Alive() && Candidate < Distance && CanSeePoint(Enemies[Index].Position))
        {
            Distance = Candidate;
            Best = Index;
        }
    }
    return Best;
}

int32 AExpeditionMode::NearestOpponent(const FUnit& Unit, const TArray<FUnit>& Opponents, double Range) const
{
    int32 Best = INDEX_NONE;
    double Distance = FMath::Square(Range);
    for (int32 Index = 0; Index < Opponents.Num(); ++Index)
    {
        const FUnit& Target = Opponents[Index];
        const double Candidate = FVector2D::DistSquared(Unit.Position, Target.Position);
        if (Target.Alive() && Candidate < Distance && Trace(Unit.Position, Target.Position) >= 1)
        {
            Distance = Candidate;
            Best = Index;
        }
    }
    return Best;
}

void AExpeditionMode::ReloadUnit(FUnit& Unit, int32 RoleIndex)
{
    if (Unit.Reload > 0 || Unit.Ammo == Loadouts[RoleIndex].Magazine || Unit.Reserve <= 0) { return; }
    Unit.Reload = RoleIndex == 1 ? 1.65f : 1.25f;
    if (&Unit == &Squad[Active]) { Play(ECue::Reload); }
}

void AExpeditionMode::PlayerFire()
{
    FUnit& Unit = Squad[Active];
    if (Unit.Cooldown > 0 || Unit.Reload > 0) { return; }
    if (Unit.Ammo <= 0) { ReloadUnit(Unit, Active); return; }

    const FVector2D Direction = (Aim - Unit.Position).GetSafeNormal();
    if (Direction.IsNearlyZero()) { return; }
    const double Range = Loadouts[Active].Range;
    const FVector2D End = Unit.Position + Direction * Range;
    double Hit = Trace(Unit.Position, End) * Range;
    FUnit* Victim = nullptr;
    for (FUnit& Enemy : Enemies)
    {
        if (!Enemy.Alive()) { continue; }
        const FVector2D Offset = Enemy.Position - Unit.Position;
        const double Along = FVector2D::DotProduct(Offset, Direction);
        const double Radius = Enemy.bElite ? 64 : 48;
        if (Along > 0 && Along < Hit && (Offset - Direction * Along).SizeSquared() <= FMath::Square(Radius))
        {
            Hit = Along;
            Victim = &Enemy;
        }
    }
    ++Shots;
    FireAt(Unit, Active, Unit.Position + Direction * Hit, Victim);
}

void AExpeditionMode::FireAt(FUnit& Shooter, int32 RoleIndex, FVector2D Target, FUnit* Victim, float SkillDamage)
{
    if (Shooter.Cooldown > 0 || Shooter.Reload > 0) { return; }
    const bool bHostile = RoleIndex < 0;
    if (!bHostile && Shooter.Ammo <= 0) { ReloadUnit(Shooter, RoleIndex); return; }
    Shooter.Facing = (Target - Shooter.Position).GetSafeNormal();
    const bool bCompanion = !bHostile && &Shooter != &Squad[Active];
    const float Interval = bHostile ? (Shooter.bElite ? .72f : .98f) : Loadouts[RoleIndex].Interval;
    Shooter.Cooldown = Interval * (bCompanion ? 1.65f : 1.f) * (Shooter.RapidTime > 0 ? .62f : 1.f);
    const FLinearColor Color = bHostile ? FLinearColor(1, .19f, .08f) : FLinearColor(1, .68f, .29f);
    Beams.Add({Shooter.Position, Target, Color});
    if (Victim)
    {
        const float DamageAmount = bHostile ? (Shooter.bElite ? 24.f : 16.f) : Loadouts[RoleIndex].Damage;
        Damage(*Victim, DamageAmount * (bCompanion ? .55f : 1.f) * SkillDamage);
    }
    if (!bHostile) { --Shooter.Ammo; }
    if ((Shooter.Position - Squad[Active].Position).SizeSquared() < FMath::Square(1550.0))
    {
        Play(bHostile ? ECue::Hostile : RoleIndex == 1 ? ECue::Heavy : ECue::Shot);
    }
}

void AExpeditionMode::Damage(FUnit& Victim, float Amount)
{
    Victim.Health = FMath::Max(0.f, Victim.Health - Amount * (Victim.ShieldTime > 0 ? .55f : 1.f));
    Victim.HitFlash = .18f;
    Victim.Alert = 8;
}

void AExpeditionMode::TickCombat(float Delta)
{
    // Only attack orders and active fire-support skills authorize a companion to shoot.
    for (int32 Index = 0; Index < Squad.Num(); ++Index)
    {
        FUnit& Unit = Squad[Index];
        if (!Unit.Alive()) { continue; }
        TickUnit(Unit, Delta, Loadouts[Index].Magazine);
        if (Index == Active) { continue; }

        const float Range = Loadouts[Index].Range * .85f;
        int32 Target = INDEX_NONE;
        if (Unit.SupportTime > 0 && (Unit.Order == EOrder::Follow || Unit.Order == EOrder::Hold))
        {
            Target = NearestOpponent(Unit, Enemies, Range * .8f);
        }
        if (Unit.Order == EOrder::Attack)
        {
            if (!Enemies.IsValidIndex(Unit.Target) || !Enemies[Unit.Target].Alive() ||
                !CanSeePoint(Enemies[Unit.Target].Position))
            {
                Unit.Order = EOrder::Hold;
            }
            else
            {
                const FUnit& Enemy = Enemies[Unit.Target];
                if (FVector2D::Distance(Unit.Position, Enemy.Position) > Range * .90 ||
                    Trace(Unit.Position, Enemy.Position) < 1)
                {
                    Advance(Unit, Enemy.Position, Speed(Unit, Index), Delta);
                }
                else
                {
                    Target = Unit.Target;
                }
            }
        }
        else if (Unit.Order == EOrder::Use)
        {
            if (Sites.IsValidIndex(Unit.Target) && !Sites[Unit.Target].bUsed)
            {
                const FVector2D Point = Sites[Unit.Target].Position;
                if (FVector2D::Distance(Unit.Position, Point) > UseRange * .85 || Trace(Unit.Position, Point) < 1)
                {
                    Advance(Unit, Point, Speed(Unit, Index), Delta);
                }
                else
                {
                    TryUse(Index, Unit.Target);
                    Unit.Order = EOrder::Hold;
                }
            }
            else
            {
                Unit.Order = EOrder::Hold;
            }
        }
        else if (Unit.Order == EOrder::Follow)
        {
            const FUnit& Leader = Squad[Active];
            const FVector2D Spread = Index == (Active + 1) % Squad.Num()
                ? FVector2D(-172, -127) : FVector2D(163, 132);
            const FVector2D Desired = Leader.Position + Spread;
            const FVector2D Goal = Free(Desired, 48) ? Desired : Leader.Position;
            const float Distance = FVector2D::Distance(Unit.Position, Goal);
            if (Distance > 74)
            {
                const float CatchUp = Distance > 660 ? 1.38f : 1.10f;
                Advance(Unit, Goal, Speed(Unit, Index) * CatchUp, Delta);
            }
        }

        if (Enemies.IsValidIndex(Target) && Enemies[Target].Alive())
        {
            FireAt(Unit, Index, Enemies[Target].Position, &Enemies[Target]);
        }
    }

    for (FUnit& Enemy : Enemies)
    {
        if (!Enemy.Alive()) { continue; }
        TickUnit(Enemy, Delta, 0);
        if (Enemy.StunTime > 0) { continue; }
        const int32 Target = NearestOpponent(Enemy, Squad, Enemy.bElite ? 1170 : 930);
        if (Target != INDEX_NONE)
        {
            if (Enemy.Alert == 0) { Enemy.Cooldown = FMath::Max(Enemy.Cooldown, .36f); }
            Enemy.Alert = 7;
            FireAt(Enemy, -1, Squad[Target].Position, &Squad[Target]);
            continue;
        }

        if (NearestOpponent(Enemy, Squad, Enemy.bElite ? 1550 : 1280) != INDEX_NONE)
        {
            Enemy.Alert = 7;
        }
        Enemy.Alert = FMath::Max(0.f, Enemy.Alert - Delta);
        if (Enemy.Alert > 0)
        {
            const FUnit* Closest = nullptr;
            double Distance = FMath::Square(1860.0);
            for (const FUnit& Candidate : Squad)
            {
                const double Next = FVector2D::DistSquared(Candidate.Position, Enemy.Position);
                if (Candidate.Alive() && Next < Distance) { Closest = &Candidate; Distance = Next; }
            }
            if (Closest)
            {
                Advance(Enemy, Closest->Position, Enemy.bElite ? 290 : 255, Delta);
                continue;
            }
        }
        if (!Enemy.bElite)
        {
            const FVector2D DeltaPath = Enemy.Home.X > 4200 && Enemy.Home.Y > 4500
                ? FVector2D(370, 0) : FVector2D(0, 170);
            const FVector2D Candidate = Enemy.Home + DeltaPath * (Enemy.Patrol == 0 ? 1 : -1);
            const FVector2D Goal = Free(Candidate, 52) ? Candidate : Enemy.Home;
            if (FVector2D::Distance(Enemy.Position, Goal) < 55) { Enemy.Patrol = 1 - Enemy.Patrol; }
            Advance(Enemy, Goal, 117, Delta);
        }
    }

    Kills = 0;
    for (const FUnit& Enemy : Enemies) { if (!Enemy.Alive()) { ++Kills; } }
    if (!Squad[Active].Alive())
    {
        for (int32 Index = 0; Index < Squad.Num(); ++Index)
        {
            if (Squad[Index].Alive())
            {
                SwapTo(Index);
                Tell(TEXT("Боец погиб. Передано управление выжившему."));
                break;
            }
        }
        if (!Squad[Active].Alive())
        {
            EndRaid(false, ESite::Count, TEXT("Отряд уничтожен. Добыча рейда потеряна."));
        }
    }
    if (Squad.IsValidIndex(Recipient) && !Squad[Recipient].Alive())
    {
        Recipient = INDEX_NONE;
        for (int32 Index = 0; Index < Squad.Num(); ++Index)
        {
            if (Index != Active && Squad[Index].Alive()) { Recipient = Index; break; }
        }
    }
}

void AExpeditionMode::Play(ECue Cue)
{
    if (bMuted) { return; }
    constexpr int32 Rate = 22050;
    struct FTone { float Seconds; float Low; float High; float Noise; float Gain; };
    static const FTone Tones[] = {
        {.105f, 160, 410, .75f, .22f}, {.15f, 95, 250, .85f, .25f},
        {.11f, 185, 302, .62f, .14f}, {.22f, 565, 168, .51f, .17f},
        {.22f, 360, 723, .08f, .15f}, {.56f, 300, 540, .09f, .19f},
        {.73f, 240, 680, .04f, .20f}, {.71f, 290, 92, .17f, .23f}
    };
    const FTone& Tone = Tones[static_cast<int32>(Cue)];
    TArray<int16> Samples;
    Samples.SetNumUninitialized(FMath::RoundToInt(Rate * Tone.Seconds));
    FRandomStream Noise(Samples.Num());
    double PhaseAngle = 0;
    for (int32 Index = 0; Index < Samples.Num(); ++Index)
    {
        const float T = static_cast<float>(Index) / Samples.Num();
        const float Hertz = FMath::Lerp(Tone.Low, Tone.High, T);
        PhaseAngle += 2 * UE_DOUBLE_PI * Hertz / Rate;
        const double Envelope = FMath::Min(1.f, T * 90.f) * FMath::Pow(1.f - T, 2.5f);
        const double Pulse = (Cue == ECue::Alarm || Cue == ECue::Reload) && T > .38f && T < .52f ? .09 : 1;
        const double Sample = (FMath::Sin(PhaseAngle) * (1 - Tone.Noise) + Noise.FRandRange(-1, 1) * Tone.Noise);
        Samples[Index] = static_cast<int16>(Sample * Envelope * Pulse * Tone.Gain * 32767);
    }

    USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    Wave->Duration = Tone.Seconds;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));
    if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(this, Wave))
    {
        Audio->StopDelayed(Tone.Seconds + .08f);
    }
}
