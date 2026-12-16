#include "ExpeditionMode.h"

#include "ExpeditionSave.h"
#include "InputCoreTypes.h"

namespace
{
constexpr int32 SkillCount = static_cast<int32>(EAbility::Count);
constexpr int32 SkillsPerMember = 3;
constexpr int32 SlotsPerMember = 2;
constexpr int32 MaxRank = 3;
constexpr double ScanRange = 1900;
}

const FAbility AExpeditionMode::Abilities[SkillCount] = {
    {TEXT("Точный выстрел"), TEXT("Выстрел по цели под курсором. Ранг повышает урон."), 14},
    {TEXT("Дозор"), TEXT("Напарник временно стреляет сам. Ранг продлевает огонь."), 25},
    {TEXT("Ауспекс"), TEXT("Показывает врагов сквозь стены. Ранг продлевает сканирование."), 23},
    {TEXT("Укрепление"), TEXT("Получает на 45% меньше урона. Ранг продлевает защиту."), 24},
    {TEXT("Огневое прикрытие"), TEXT("Напарник временно стреляет сам. Ранг продлевает огонь."), 25},
    {TEXT("Саморемонт"), TEXT("Восстанавливает корпус. Ранг увеличивает восстановление."), 42},
    {TEXT("Рывок"), TEXT("Бросок к курсору до препятствия. Ранг увеличивает дальность."), 12},
    {TEXT("Помеха"), TEXT("Оглушает видимых врагов рядом. Ранг увеличивает радиус."), 21},
    {TEXT("Форсаж"), TEXT("Стреляет чаще. Ранг продлевает ускорение."), 25}
};

int32 AExpeditionMode::TrainingCost(int32 Rank)
{
    return Rank >= MaxRank ? 0 : Rank + 1;
}

bool AExpeditionMode::CanEquipSkill(int32 Member, int32 Skill) const
{
    return Skill >= 0 && Skill < SkillCount && Skill / SkillsPerMember == Member && SkillRanks[Skill] > 0;
}

void AExpeditionMode::ReadSkillProgress(const UExpeditionSave& Save)
{
    Training = FMath::Clamp(Save.Training, 0, 9999);
    for (int32 Skill = 0; Skill < SkillCount; ++Skill)
    {
        const int32 Floor = (Skill % SkillsPerMember == 0) ? 1 : 0;
        const int32 Rank = Save.SkillRanks.IsValidIndex(Skill) ? Save.SkillRanks[Skill] : Floor;
        SkillRanks[Skill] = FMath::Clamp(Rank, Floor, MaxRank);
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(SkillSlots); ++Index)
    {
        const int32 Member = Index / SlotsPerMember;
        const int32 Starter = Index % SlotsPerMember == 0 ? Member * SkillsPerMember : INDEX_NONE;
        const int32 Skill = Save.SkillSlots.IsValidIndex(Index) ? Save.SkillSlots[Index] : Starter;
        SkillSlots[Index] = CanEquipSkill(Member, Skill) ? Skill : INDEX_NONE;
        if (Index % SlotsPerMember == 1 && SkillSlots[Index] == SkillSlots[Index - 1])
        {
            SkillSlots[Index] = INDEX_NONE;
        }
    }
}

void AExpeditionMode::WriteSkillProgress(UExpeditionSave& Save) const
{
    Save.Training = Training;
    Save.SkillRanks.Reset();
    Save.SkillRanks.Append(SkillRanks, UE_ARRAY_COUNT(SkillRanks));
    Save.SkillSlots.Reset();
    Save.SkillSlots.Append(SkillSlots, UE_ARRAY_COUNT(SkillSlots));
}

bool AExpeditionMode::TrainSkill(int32 Skill)
{
    if (Phase != EPhase::Ship || Skill < 0 || Skill >= SkillCount) { return false; }
    int32& Rank = SkillRanks[Skill];
    const int32 Cost = TrainingCost(Rank);
    if (Cost == 0)
    {
        Tell(TEXT("Способность уже достигла максимального ранга."));
        return false;
    }
    if (Cost > Training)
    {
        Tell(TEXT("Не хватает очков обучения."));
        return false;
    }
    Training -= Cost;
    ++Rank;
    SaveShip();
    Tell(FString::Printf(TEXT("%s / ранг %d"), Abilities[Skill].Name, Rank));
    return true;
}

bool AExpeditionMode::EquipSkill(int32 Member, int32 Slot, int32 Skill)
{
    if (Phase != EPhase::Ship || Slot < 0 || Slot >= SlotsPerMember || !CanEquipSkill(Member, Skill))
    {
        Tell(TEXT("Сначала откройте способность этого бойца."));
        return false;
    }
    int32& Selected = SkillSlots[Member * SlotsPerMember + Slot];
    int32& Other = SkillSlots[Member * SlotsPerMember + (1 - Slot)];
    if (Selected == Skill)
    {
        Selected = INDEX_NONE;
    }
    else if (Other == Skill)
    {
        Swap(Selected, Other);
    }
    else
    {
        Selected = Skill;
    }
    SaveShip();
    return true;
}

void AExpeditionMode::TickShip(AExpeditionController& Controller)
{
    const auto Pressed = [&](FKey Key) { return Controller.WasInputKeyJustPressed(Key); };
    if (Pressed(EKeys::T) || (bSkillSetup && Pressed(EKeys::Escape)))
    {
        bSkillSetup = !bSkillSetup;
        NoticeTime = 0;
        return;
    }
    const FKey MemberKeys[] = {EKeys::One, EKeys::Two, EKeys::Three};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(MemberKeys); ++Index)
    {
        if (!Pressed(MemberKeys[Index])) { continue; }
        if (bSkillSetup)
        {
            SetupMember = Index;
            SetupSelection = 0;
            NoticeTime = 0;
        }
        else
        {
            Buy(Index);
        }
    }
    if (!bSkillSetup) { return; }

    if (Pressed(EKeys::Up)) { SetupSelection = (SetupSelection + 2) % SkillsPerMember; }
    if (Pressed(EKeys::Down)) { SetupSelection = (SetupSelection + 1) % SkillsPerMember; }
    const int32 Skill = SetupMember * SkillsPerMember + SetupSelection;
    if (Pressed(EKeys::U)) { TrainSkill(Skill); }
    if (Pressed(EKeys::Z)) { EquipSkill(SetupMember, 0, Skill); }
    if (Pressed(EKeys::X)) { EquipSkill(SetupMember, 1, Skill); }
}

bool AExpeditionMode::ActivateSkill(int32 Member, int32 Slot)
{
    if (Phase != EPhase::Raid || Slot < 0 || Slot >= SlotsPerMember || !Squad.IsValidIndex(Member) ||
        !Squad[Member].Alive())
    {
        Tell(TEXT("Боец недоступен."));
        return false;
    }
    FUnit& Unit = Squad[Member];
    const int32 Skill = SkillSlots[Member * SlotsPerMember + Slot];
    if (!CanEquipSkill(Member, Skill))
    {
        Tell(TEXT("Этот слот пуст. Настройте комплект на корабле."));
        return false;
    }
    if (Unit.SkillCooldown[Slot] > 0)
    {
        Tell(FString::Printf(TEXT("%s / ещё %d с"), Abilities[Skill].Name, FMath::CeilToInt(Unit.SkillCooldown[Slot])));
        return false;
    }

    const int32 Rank = SkillRanks[Skill];
    switch (static_cast<EAbility>(Skill))
    {
        case EAbility::Precision:
        {
            const int32 Target = EnemyUnderAim(110);
            if (!Enemies.IsValidIndex(Target) || Unit.Ammo == 0 || Unit.Reload > 0 || Unit.Cooldown > 0 ||
                FVector2D::Distance(Unit.Position, Enemies[Target].Position) > Loadouts[Member].Range * 1.15 ||
                Trace(Unit.Position, Enemies[Target].Position) < 1)
            {
                Tell(TEXT("Нужны видимая цель в пределах дальности и готовое оружие."));
                return false;
            }
            FUnit& Enemy = Enemies[Target];
            FireAt(Unit, Member, Enemy.Position, &Enemy, 1.35f + .3f * Rank);
            if (Member == Active) { ++Shots; }
            break;
        }
        case EAbility::Watch:
        case EAbility::Suppression:
            Unit.SupportTime = 3 + Rank * 2;
            break;
        case EAbility::Scan:
            Unit.ScanTime = 2 + Rank * 3;
            break;
        case EAbility::Fortify:
            Unit.ShieldTime = 2 + Rank * 2;
            break;
        case EAbility::Repair:
            if (Unit.Health >= Unit.MaxHealth)
            {
                Tell(TEXT("Корпус уже полностью исправен."));
                return false;
            }
            Unit.Health = FMath::Min(Unit.MaxHealth, Unit.Health + 16 + 12 * Rank);
            break;
        case EAbility::Dash:
        {
            const FVector2D Direction = (Aim - Unit.Position).GetSafeNormal();
            const double Wanted = FMath::Min(FVector2D::Distance(Aim, Unit.Position), 230.0 + 90.0 * Rank);
            const FVector2D End = Unit.Position + Direction * Wanted;
            const double Travel = Trace(Unit.Position, End, 46) * Wanted - 3;
            const FVector2D Destination = Unit.Position + Direction * Travel;
            if (Travel < 60 || !Free(Destination, 46))
            {
                Tell(TEXT("Для рывка нужен свободный проход."));
                return false;
            }
            Unit.Position = Destination;
            Unit.Path.Reset();
            Unit.Repath = 0;
            break;
        }
        case EAbility::Jam:
        {
            bool bHit = false;
            for (FUnit& Enemy : Enemies)
            {
                if (Enemy.Alive() && FVector2D::Distance(Unit.Position, Enemy.Position) <= 345 + 80 * Rank &&
                    Trace(Unit.Position, Enemy.Position) >= 1)
                {
                    Enemy.StunTime = 1.8f;
                    bHit = true;
                }
            }
            if (!bHit)
            {
                Tell(TEXT("В радиусе помехи нет видимых врагов."));
                return false;
            }
            break;
        }
        case EAbility::RapidFire:
            Unit.RapidTime = 2 + Rank * 2;
            break;
        default:
            return false;
    }

    Unit.SkillCooldown[Slot] = Abilities[Skill].Cooldown;
    Tell(FString::Printf(TEXT("%s / %s%s"), Loadouts[Member].Name, Abilities[Skill].Name,
        Unit.SupportTime > 0 && Member == Active ? TEXT(" действует, пока боец в роли напарника.") : TEXT("")));
    Play(ECue::Use);
    return true;
}

bool AExpeditionMode::IsScanned(const FUnit& Enemy) const
{
    return Squad.ContainsByPredicate([&](const FUnit& Unit)
    {
        return Unit.Alive() && Unit.ScanTime > 0 && FVector2D::DistSquared(Unit.Position, Enemy.Position) < FMath::Square(ScanRange);
    });
}
