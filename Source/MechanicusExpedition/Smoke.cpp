#include "ExpeditionMode.h"

#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "ExpeditionSave.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

void AExpeditionMode::RunRenderCheck()
{
    bMuted = true;
    bSkillSetup = true;
    FTimerHandle Setup;
    GetWorldTimerManager().SetTimer(Setup, FTimerDelegate::CreateWeakLambda(this, []()
    {
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("RenderCheck/Skills.png"));
        FScreenshotRequest::RequestScreenshot(Path, true, false);
    }), .8f, false);

    FTimerHandle Deploy;
    GetWorldTimerManager().SetTimer(Deploy, FTimerDelegate::CreateWeakLambda(this, [this]() { StartRaid(); }), 1.4f, false);
    FTimerHandle Capture;
    GetWorldTimerManager().SetTimer(Capture, FTimerDelegate::CreateWeakLambda(this, []()
    {
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("RenderCheck/Raid.png"));
        FScreenshotRequest::RequestScreenshot(Path, true, false);
    }), 2.8f, false);

    FTimerHandle Map;
    GetWorldTimerManager().SetTimer(Map, FTimerDelegate::CreateWeakLambda(this, [this]() { bMap = true; }), 3.1f, false);
    FTimerHandle CaptureMap;
    GetWorldTimerManager().SetTimer(CaptureMap, FTimerDelegate::CreateWeakLambda(this, []()
    {
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("RenderCheck/FogMap.png"));
        FScreenshotRequest::RequestScreenshot(Path, true, false);
    }), 3.6f, false);
    FTimerHandle Exit;
    GetWorldTimerManager().SetTimer(Exit, FTimerDelegate::CreateWeakLambda(this, []()
    {
        FPlatformMisc::RequestExit(false);
    }), 4.f, false);
}

void AExpeditionMode::RunSmoke()
{
    bool bPassed = true;
    const auto Expect = [&bPassed](bool bCondition, const TCHAR* Description)
    {
        bPassed &= bCondition;
        UE_LOG(LogTemp, Display, TEXT("EXPEDITION_SMOKE %s %s"), bCondition ? TEXT("PASS") : TEXT("FAIL"), Description);
    };
    const auto Use = [this](int32 Member, ESite Kind)
    {
        const int32 Index = static_cast<int32>(Kind);
        Squad[Member].Position = Sites[Index].Position;
        TryUse(Member, Index);
    };

    for (int32& Amount : Stash) { Amount = 0; }
    for (int32& Upgrade : Upgrades) { Upgrade = 0; }
    bMuted = true;
    StartRaid();
    Expect(Squad.Num() == 3 && Enemies.Num() == 11, TEXT("raid spawns three squadmates and the forge patrols"));
    for (const FSite& Site : Sites)
    {
        Expect(Free(Site.Position, 46) && !Route(Squad[0].Position, Site.Position).IsEmpty(), SiteName(Site.Kind));
    }
    const FVector2D Spawn = Squad[1].Position;
    Recipient = 1;
    GiveOrder(EOrder::Hold);
    Expect(Squad[1].Order == EOrder::Hold, TEXT("hold order"));
    GiveOrder(EOrder::Attack, 0);
    Expect(Squad[1].Order == EOrder::Attack && Squad[1].Target == 0, TEXT("attack order"));
    GiveOrder(EOrder::Follow);
    Expect(Squad[1].Order == EOrder::Follow, TEXT("follow order"));
    const int32 Relic = static_cast<int32>(ESite::Relic);
    GiveOrder(EOrder::Use, Relic);
    for (int32 Step = 0; Step < 900 && Squad[1].Order == EOrder::Use; ++Step)
    {
        // Keep this pathfinding and interaction check independent of enemy fire.
        for (FUnit& Enemy : Enemies) { Enemy.Health = 0; }
        TickCombat(.05f);
    }
    Expect(Squad[1].Loot[0] == 1 && Squad[1].Order == EOrder::Hold &&
           FVector2D::Distance(Squad[1].Position, Spawn) > 4000, TEXT("ordered squadmate navigates to the archive and collects relic"));
    Expect(Speed(Squad[1], 1) < Loadouts[1].Speed, TEXT("heavy loot slows its carrier"));
    SwapTo(2);
    Expect(Active == 2 && Switches == 1, TEXT("direct control switch"));
    Squad[2].Health = 20;
    Heal();
    Expect(Squad[2].Health == 72 && Medkits == 1, TEXT("healing consumes one medkit"));
    Squad[2].Ammo = 2;
    const int32 Reserve = Squad[2].Reserve;
    ReloadUnit(Squad[2], 2);
    TickCombat(1.3f);
    Expect(Squad[2].Ammo == Loadouts[2].Magazine && Squad[2].Reserve == Reserve - 11, TEXT("reload transfers reserve ammo"));

    Use(2, ESite::Cache);
    Expect(!Sites[static_cast<int32>(ESite::Cache)].bUsed, TEXT("locked cache requires a key"));
    Use(0, ESite::Key);
    Use(2, ESite::Cache);
    Use(2, ESite::Data);
    Expect(Squad[0].Keys == 0 && Squad[2].Loot[1] == 4 && Squad[2].Loot[2] == 1, TEXT("shared access card opens cache"));
    Use(0, ESite::Lift);
    Expect(!IsReady(ESite::Lift) && CurrentExit == ESite::Count, TEXT("lift refuses extraction without power"));
    Use(2, ESite::Power);
    Use(0, ESite::Lift);
    TickExtraction(4);
    Expect(Phase == EPhase::Raid, TEXT("split squad cannot extract"));
    for (FUnit& Unit : Squad) { Unit.Position = Sites[static_cast<int32>(ESite::Lift)].Position; }
    TickExtraction(3.1f);
    Expect(Phase == EPhase::Debrief && bSuccess && Survivors == 3 && Stash[0] == 1 && Stash[1] == 4 && TrainingEarned == 2,
           TEXT("powered lift extracts the squad and banks loot"));
    Phase = EPhase::Ship;
    Expect(Buy(1) && Upgrades[1] == 1 && Stash[1] == 0, TEXT("ship upgrade consumes saved alloys"));

    StartRaid();
    Expect(Squad[0].MaxHealth == Loadouts[0].Health + 25, TEXT("installed upgrade applies on next deployment"));
    Squad[0].Position = {900, 3130};
    Enemies[0].Position = {1160, 3130};
    Aim = Enemies[0].Position;
    PlayerFire();
    Expect(Enemies[0].Health == 44 && Squad[0].Ammo == 8, TEXT("hitscan damages the guard and consumes a round"));
    Use(0, ESite::Shuttle);
    Expect(ShuttleTime == 25 && Enemies.Num() == 14 && !IsReady(ESite::Shuttle), TEXT("shuttle wait and reinforcement wave"));
    ShuttleTime = 0;
    Use(0, ESite::Shuttle);
    for (FUnit& Unit : Squad) { Unit.Position = Sites[static_cast<int32>(ESite::Shuttle)].Position; }
    TickExtraction(4);
    Expect(Phase == EPhase::Debrief && DebriefExit == ESite::Shuttle && !bSuccess && TrainingEarned == 0,
           TEXT("empty shuttle extraction does not complete the mission or earn training"));

    StartRaid();
    Use(1, ESite::Alloy);
    Damage(Squad[1], 500);
    Use(0, ESite::Airlock);
    Squad[2].Position = Squad[0].Position;
    TickExtraction(4);
    Expect(Phase == EPhase::Debrief && Survivors == 2 && Secured[1] == 0 && DebriefExit == ESite::Airlock,
           TEXT("airlock extracts living squadmates and leaves dead carrier loot behind"));

    StartRaid();
    Use(1, ESite::Alloy);
    for (FUnit& Unit : Squad) { Damage(Unit, 500); }
    TickCombat(.05f);
    Expect(Phase == EPhase::Debrief && !bSuccess && Stash[1] == 0 && Upgrades[1] == 1,
           TEXT("wipe discards raid loot and retains ship upgrades"));
    Phase = EPhase::Ship;
    const UExpeditionSave* Legacy = NewObject<UExpeditionSave>();
    ReadSkillProgress(*Legacy);
    Expect(Training == 3 && SkillRanks[3] == 1 && SkillSlots[2] == 3 && SkillSlots[3] == INDEX_NONE,
           TEXT("old saves get starter skills, equipment and training"));
    Expect(!EquipSkill(1, 1, 4) && !EquipSkill(0, 0, 3), TEXT("locked and wrong-role skills cannot be equipped"));
    Expect(TrainSkill(4) && TrainSkill(4) && SkillRanks[4] == 2 && Training == 0 && !TrainSkill(4),
           TEXT("unlock and upgrade spend points and reject insufficient training"));
    Expect(EquipSkill(1, 1, 4) && EquipSkill(1, 0, 4) && SkillSlots[2] == 4 && SkillSlots[3] == 3 &&
           EquipSkill(1, 1, 4) && SkillSlots[2] == 3 && SkillSlots[3] == 4,
           TEXT("equipping a skill in another slot swaps it instead of duplicating it"));

    UExpeditionSave* Progress = NewObject<UExpeditionSave>();
    WriteSkillProgress(*Progress);
    TArray<uint8> Encoded;
    const bool bEncoded = UGameplayStatics::SaveGameToMemory(Progress, Encoded);
    const UExpeditionSave* Restored = Cast<UExpeditionSave>(UGameplayStatics::LoadGameFromMemory(Encoded));
    ReadSkillProgress(*Legacy);
    if (Restored) { ReadSkillProgress(*Restored); }
    Expect(bEncoded && Restored && Training == 0 && SkillRanks[4] == 2 && SkillSlots[3] == 4,
           TEXT("ability ranks, points and equipment survive save serialization"));

    StartRaid();
    for (FUnit& Enemy : Enemies) { Enemy.Health = 0; }
    FUnit& Guard = Enemies[0];
    Guard.Health = 180;
    Guard.Position = {1300, 3100};
    FUnit& Servitor = Squad[1];
    const int32 StartingAmmo = Servitor.Ammo;
    TickCombat(.05f);
    GiveOrder(EOrder::Hold);
    TickCombat(.05f);
    Expect(Servitor.Ammo == StartingAmmo && Guard.Health == 180, TEXT("follow and hold do not fire by default"));
    GiveOrder(EOrder::Attack, 0);
    TickCombat(.05f);
    Expect(Servitor.Ammo == StartingAmmo - 1 && Guard.Health < 180 && Guard.Health > 180 - Loadouts[1].Damage,
           TEXT("attack order fires at the specified target with reduced damage"));
    GiveOrder(EOrder::Hold);
    Servitor.Cooldown = 0;
    Expect(ActivateSkill(1, 1) && Servitor.SupportTime == 7 && !ActivateSkill(1, 1),
           TEXT("upgraded fire support lasts seven seconds and has a cooldown"));
    TickCombat(.05f);
    Expect(Servitor.Ammo == StartingAmmo - 2, TEXT("equipped and activated support permits automatic fire"));
    TickCombat(7.1f);
    Expect(Servitor.Ammo == StartingAmmo - 2 && Servitor.SupportTime == 0,
           TEXT("auto fire stops when support expires"));
    Expect(ActivateSkill(1, 0), TEXT("starter shield can be triggered on the companion"));
    const float BeforeDamage = Servitor.Health;
    Damage(Servitor, 20);
    Expect(FMath::IsNearlyEqual(BeforeDamage - Servitor.Health, 11.f), TEXT("shield mitigates damage without immunity"));

    StartRaid();
    Use(0, ESite::Alloy);
    Use(0, ESite::Airlock);
    for (FUnit& Unit : Squad) { Unit.Position = Squad[0].Position; }
    TickExtraction(4);
    Expect(Phase == EPhase::Debrief && !bSuccess && Survivors == 3 &&
           Secured[1] == 4 && TrainingEarned == 1, TEXT("retreat with salvage saves cargo and awards training but fails the objective"));

    StartRaid();
    const int32 PreviousRaid = RaidNumber;
    // Keep the formation stationary so the guard attacks the controlled Ranger first.
    for (FUnit& Unit : Squad) { Unit.Order = EOrder::Hold; }
    for (FUnit& Enemy : Enemies) { Enemy.Health = 0; }
    Enemies[0].Health = 255;
    Enemies[0].Position = {1120, 3090};
    Enemies[0].bElite = true;
    for (int32 Step = 0; Step < 600 && Phase == EPhase::Raid; ++Step)
    {
        TickCombat(.05f);
    }
    Expect(Phase == EPhase::Debrief && !bSuccess && RaidNumber == PreviousRaid + 1 &&
           Survivors == 0 && Switches == 2, TEXT("live enemy fire kills all three, transfers control, and ends the raid"));

    StartRaid();
    const FVector2D NorthOfWall(2800, 2800);
    const FVector2D SouthOfWall(2800, 2300);
    for (FUnit& Unit : Squad)
    {
        Unit.Position = NorthOfWall;
        Unit.Order = EOrder::Hold;
    }
    Enemies[0].Position = SouthOfWall;
    Aim = SouthOfWall;
    RefreshVisibility(.11f);
    Expect(!CanSeePoint(SouthOfWall) && Enemies[0].Model->IsHidden() && FogAt(SouthOfWall) == EFogCell::Unknown,
           TEXT("wall hides the enemy model and leaves the far side unexplored"));
    GiveOrder(EOrder::Attack, 0);
    Expect(EnemyUnderAim() == INDEX_NONE && Squad[1].Order == EOrder::Hold,
           TEXT("an enemy in fog cannot be targeted by cursor or by an attack order"));
    Squad[0].ScanTime = 6;
    Expect(!CanSeePoint(SouthOfWall), TEXT("Auspex does not see through solid cover"));

    Squad[1].Position = {3840, 2280};
    RefreshVisibility(.11f);
    Expect(CanSeePoint(SouthOfWall) && !Enemies[0].Model->IsHidden() && EnemyUnderAim() == 0 &&
           FogAt(SouthOfWall) == EFogCell::Visible, TEXT("an ally peeking around the wall shares enemy visibility"));
    GiveOrder(EOrder::Attack, 0);
    Squad[1].Position = NorthOfWall;
    RefreshVisibility(.11f);
    TickCombat(.05f);
    Expect(FogAt(SouthOfWall) == EFogCell::Explored && Enemies[0].Model->IsHidden() &&
           EnemyUnderAim() == INDEX_NONE && Squad[1].Order == EOrder::Hold,
           TEXT("losing visual contact keeps terrain memory but clears the enemy and tracking order"));

    for (FUnit& Unit : Squad) { Unit.Position = {800, 3140}; }
    const FVector2D DistantLane(2820, 3140);
    Squad[0].ScanTime = 0;
    Expect(!CanSeePoint(DistantLane), TEXT("normal squad vision has a range limit"));
    Squad[0].ScanTime = 6;
    Expect(CanSeePoint(DistantLane), TEXT("Auspex extends unobstructed vision"));
    StartRaid();
    Expect(FogAt(SouthOfWall) == EFogCell::Unknown && Squad[0].ScanTime == 0,
           TEXT("exploration and scan buffs reset on a new raid"));

    UE_LOG(LogTemp, Display, TEXT("EXPEDITION_SMOKE %s"), bPassed ? TEXT("ALL PASSED") : TEXT("FAILED"));
    FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
}
#endif
