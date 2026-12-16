#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "ExpeditionMode.generated.h"

class ACameraActor;
class AExpeditionController;
class AExpeditionHUD;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;

enum class EFogCell : uint8 { Unknown, Explored, Visible };

enum class EPhase : uint8 { Ship, Raid, Debrief };
enum class EOrder : uint8 { Follow, Hold, Attack, Use };
enum class ESite : uint8 { Key, Relic, Alloy, Data, Cache, Medkit, Power, Shuttle, Lift, Airlock, Count };
enum class EAbility : uint8
{
    Precision, Watch, Scan,
    Fortify, Suppression, Repair,
    Dash, Jam, RapidFire,
    Count
};

struct FAbility
{
    const TCHAR* Name;
    const TCHAR* Summary;
    float Cooldown;
};

enum class ECue : uint8 { Shot, Heavy, Hostile, Reload, Use, Alarm, Success, Failure };

struct FUnit
{
    FVector2D Position = FVector2D::ZeroVector;
    FVector2D Home = FVector2D::ZeroVector;
    FVector2D Facing = FVector2D(1, 0);
    TArray<FVector2D> Path;
    FVector2D PathGoal = FVector2D::ZeroVector;
    AActor* Model = nullptr;
    float Health = 100;
    float MaxHealth = 100;
    float Cooldown = 0;
    float Reload = 0;
    float HitFlash = 0;
    float Repath = 0;
    float Alert = 0;
    float SkillCooldown[2] = {};
    float SupportTime = 0;
    float ShieldTime = 0;
    float ScanTime = 0;
    float StunTime = 0;
    float RapidTime = 0;
    int32 Ammo = 0;
    int32 Reserve = 0;
    int32 Loot[4] = {};
    int32 Keys = 0;
    int32 Target = INDEX_NONE;
    int32 Patrol = 0;
    EOrder Order = EOrder::Follow;
    bool bElite = false;
    bool Alive() const { return Health > 0; }
};

struct FSite
{
    FVector2D Position;
    ESite Kind;
    bool bUsed = false;
};

struct FBarrier
{
    FVector2D Position;
    FVector2D HalfSize;
};

struct FBeam
{
    FVector2D Start;
    FVector2D End;
    FLinearColor Color;
    float Life = 0.12f;
};

struct FLoadout
{
    const TCHAR* Name;
    const TCHAR* Role;
    FLinearColor Color;
    float Health;
    float Speed;
    float Range;
    float Damage;
    float Interval;
    int32 Magazine;
    int32 Reserve;
    float Capacity;
};

UCLASS()
class AExpeditionMode final : public AGameModeBase
{
    GENERATED_BODY()

public:
    AExpeditionMode();
    virtual void BeginPlay() override;
    void Step(AExpeditionController& Controller, float Delta);
    static FVector WorldPoint(FVector2D Point, float Height = 0);
    static const FLoadout Loadouts[3];
    static const FAbility Abilities[static_cast<int32>(EAbility::Count)];
    static const TCHAR* SiteName(ESite Kind);
    static const TCHAR* OrderName(EOrder Order);

private:
    friend class AExpeditionHUD;

    static constexpr double UseRange = 245;
    EPhase Phase = EPhase::Ship;
    TArray<FUnit> Squad;
    TArray<FUnit> Enemies;
    TArray<FSite> Sites;
    TArray<FBarrier> Barriers;
    TArray<FBeam> Beams;
    TArray<uint8> NavGrid;

    static constexpr int32 FogColumns = 50;
    static constexpr int32 FogRows = 31;
    static constexpr double FogCellSize = 200;
    TArray<EFogCell> Fog;
    float UntilFogUpdate = 0;

    UPROPERTY()
    TObjectPtr<ACameraActor> Camera;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cylinder;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cone;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> SurfaceMaterial;
    UPROPERTY()
    TMap<FColor, TObjectPtr<UMaterialInstanceDynamic>> Materials;

    FVector2D Aim = FVector2D(1000, 3100);
    FVector2D CameraFocus = FVector2D(5200, 3100);
    int32 Active = 0;
    int32 Recipient = 1;
    int32 Medkits = 2;
    int32 Training = 3;
    int32 TrainingEarned = 0;
    int32 SkillRanks[9] = {1, 0, 0, 1, 0, 0, 1, 0, 0};
    int32 SkillSlots[6] = {0, INDEX_NONE, 3, INDEX_NONE, 6, INDEX_NONE};
    int32 SetupMember = 0;
    int32 SetupSelection = 0;
    bool bSkillSetup = false;
    int32 Stash[4] = {};
    int32 Secured[4] = {};
    int32 Upgrades[3] = {};
    int32 Survivors = 0;
    float TimeLeft = 720;
    float ShuttleTime = -1;
    float ExtractTime = 0;
    float NoticeTime = 0;
    float RaidTime = 0;
    int32 Shots = 0;
    int32 Switches = 0;
    int32 Orders = 0;
    int32 RaidNumber = 0;
    int32 Kills = 0;
    ESite DebriefExit = ESite::Count;
    ESite CurrentExit = ESite::Count;
    FString Notice;
    FString Result;
    bool bPower = false;
    bool bMap = false;
    bool bSuccess = false;
    bool bMuted = false;

    void BuildForge();
    void BuildNavGrid();
    void SpawnUnit(FUnit& Unit, int32 RoleIndex);
    void UpdateModel(FUnit& Unit) const;
    void Piece(AActor& Actor, UStaticMesh* Mesh, FVector Position, FVector Size,
               FColor Color, float Yaw = 0, bool bShadow = true);
    AActor* Prop();
    void Play(ECue Cue);

    void LoadShip();
    void ReadSkillProgress(const class UExpeditionSave& Save);
    void WriteSkillProgress(UExpeditionSave& Save) const;
    bool TrainSkill(int32 Skill);
    bool EquipSkill(int32 Member, int32 Slot, int32 Skill);
    bool ActivateSkill(int32 Member, int32 Slot);
    bool CanEquipSkill(int32 Member, int32 Skill) const;
    bool CanSeePoint(FVector2D Point) const;
    EFogCell FogAt(FVector2D Point) const;
    void RefreshVisibility(float Delta);
    void TickShip(AExpeditionController& Controller);
    static int32 TrainingCost(int32 Rank);
    void SaveShip() const;
    bool Buy(int32 Upgrade);
    void StartRaid();
    void EndRaid(bool bExtracted, ESite Exit, const FString& Reason);
    void TickRaid(AExpeditionController& Controller, float Delta);
    void TickCombat(float Delta);
    void TickExtraction(float Delta);
    void SwapTo(int32 Index);
    void GiveOrder(EOrder Order, int32 Target = INDEX_NONE);
    void Tell(const FString& Message);
    void ReloadUnit(FUnit& Unit, int32 RoleIndex);
    void PlayerFire();
    void FireAt(FUnit& Shooter, int32 RoleIndex, FVector2D Target, FUnit* Victim, float SkillDamage = 1);
    void Damage(FUnit& Victim, float Amount);
    void TryUse(int32 UnitIndex, int32 SiteIndex);
    void Heal();
    void CallReinforcements();
    float Burden(const FUnit& Unit) const;
    float Speed(const FUnit& Unit, int32 RoleIndex) const;
    bool IsReady(ESite Exit) const;
    int32 SiteUnderAim(double Radius = 330) const;
    int32 NearbySite(FVector2D Position) const;
    int32 EnemyUnderAim(double Radius = 95) const;
    int32 NearestOpponent(const FUnit& Unit, const TArray<FUnit>& Opponents, double Range) const;

    bool Free(FVector2D Point, double Margin) const;
    double Trace(FVector2D Start, FVector2D End, double Margin = 0) const;
    TArray<FVector2D> Route(FVector2D Start, FVector2D End) const;
    void Move(FUnit& Unit, FVector2D Direction, float Speed, float Delta);
    void Advance(FUnit& Unit, FVector2D Goal, float Speed, float Delta);

#if !UE_BUILD_SHIPPING
    void RunSmoke();
    void RunRenderCheck();
#endif
};

UCLASS()
class AExpeditionController final : public APlayerController
{
    GENERATED_BODY()

public:
    AExpeditionController();
    virtual void PlayerTick(float Delta) override;

private:
    bool bConfiguredInput = false;
};
