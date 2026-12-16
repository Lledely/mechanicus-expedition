#include "ExpeditionMode.h"

#include "ExpeditionHUD.h"
#include "ExpeditionSave.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr TCHAR SaveSlot[] = TEXT("ExpeditionShip");
constexpr int32 Cost[3][4] = { {0, 3, 0, 0}, {0, 4, 0, 0}, {1, 0, 1, 0} };
}

const FLoadout AExpeditionMode::Loadouts[3] = {
    {TEXT("RANGER"), TEXT("РАЗВЕДЧИК"), FColor(84, 210, 223), 85, 440, 1650, 42, .39f, 9, 54, 7},
    {TEXT("SERVITOR"), TEXT("ТЯЖЁЛЫЙ БОЕЦ"), FColor(246, 165, 73), 145, 420, 1230, 26, .21f, 20, 100, 19},
    {TEXT("VANGUARD"), TEXT("ШТУРМОВИК"), FColor(197, 149, 237), 105, 480, 1050, 32, .25f, 13, 65, 10}
};

AExpeditionMode::AExpeditionMode()
{
    PlayerControllerClass = AExpeditionController::StaticClass();
    HUDClass = AExpeditionHUD::StaticClass();
    DefaultPawnClass = nullptr;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeAsset(TEXT("/Engine/BasicShapes/Cone.Cone"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SurfaceAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    SurfaceMaterial = SurfaceAsset.Object;
    Cube = CubeAsset.Object;
    Cylinder = CylinderAsset.Object;
    Cone = ConeAsset.Object;
    Sphere = SphereAsset.Object;
}

FVector AExpeditionMode::WorldPoint(FVector2D Point, float Height)
{
    return FVector(Point.Y, Point.X, Height);
}

const TCHAR* AExpeditionMode::SiteName(ESite Kind)
{
    switch (Kind)
    {
        case ESite::Key: return TEXT("Карта доступа");
        case ESite::Relic: return TEXT("Тяжёлый археотех");
        case ESite::Alloy: return TEXT("Детали и сплавы");
        case ESite::Data: return TEXT("Архив данных");
        case ESite::Cache: return TEXT("Закрытый тайник");
        case ESite::Medkit: return TEXT("Медприпасы");
        case ESite::Power: return TEXT("Реле питания");
        case ESite::Shuttle: return TEXT("A  Шаттл");
        case ESite::Lift: return TEXT("B  Грузовой лифт");
        case ESite::Airlock: return TEXT("C  Сервисный шлюз");
        default: return TEXT("—");
    }
}

const TCHAR* AExpeditionMode::OrderName(EOrder Order)
{
    switch (Order)
    {
        case EOrder::Follow: return TEXT("В строю");
        case EOrder::Hold: return TEXT("Держит позицию");
        case EOrder::Attack: return TEXT("Атакует");
        case EOrder::Use: return TEXT("К объекту");
    }
    return TEXT("—");
}

void AExpeditionMode::BeginPlay()
{
    Super::BeginPlay();
    Sites = {
        {{3060, 3790}, ESite::Key}, {{5440, 3770}, ESite::Relic}, {{2780, 1530}, ESite::Alloy},
        {{5780, 3980}, ESite::Data}, {{6850, 3700}, ESite::Cache}, {{3820, 1020}, ESite::Medkit},
        {{5640, 2130}, ESite::Power}, {{9060, 5160}, ESite::Shuttle}, {{9010, 2200}, ESite::Lift},
        {{7660, 680}, ESite::Airlock}
    };
    LoadShip();
    BuildForge();
    BuildNavGrid();
    Camera = GetWorld()->SpawnActor<ACameraActor>();
    Camera->GetCameraComponent()->SetFieldOfView(46.f);
    // Keep exposure fixed for the small set of lights on the forge deck.
    FPostProcessSettings& Exposure = Camera->GetCameraComponent()->PostProcessSettings;
    Exposure.bOverride_AutoExposureMethod = true;
    Exposure.AutoExposureMethod = AEM_Manual;
    Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Exposure.AutoExposureApplyPhysicalCameraExposure = false;
    Exposure.bOverride_AutoExposureBias = true;
    Exposure.AutoExposureBias = 0.6f;
    Exposure.bOverride_VignetteIntensity = true;
    Exposure.VignetteIntensity = 0.25f;
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("ExpeditionSmoke")))
    {
        RunSmoke();
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("ExpeditionRenderCheck")))
    {
        RunRenderCheck();
    }
#endif
}

void AExpeditionMode::LoadShip()
{
    if (!UGameplayStatics::DoesSaveGameExist(SaveSlot, 0)) { return; }
    const UExpeditionSave* Save = Cast<UExpeditionSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0));
    if (!Save)
    {
        return;
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        Stash[Index] = FMath::Max(0, Save->Stash.IsValidIndex(Index) ? Save->Stash[Index] : 0);
    }
    for (int32 Index = 0; Index < 3; ++Index)
    {
        Upgrades[Index] = Save->Upgrades.IsValidIndex(Index) && Save->Upgrades[Index] > 0;
    }
    RaidNumber = FMath::Max(0, Save->Raids);
    ReadSkillProgress(*Save);
}

void AExpeditionMode::SaveShip() const
{
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("ExpeditionSmoke")))
    {
        return;
    }
#endif
    UExpeditionSave* Save = NewObject<UExpeditionSave>();
    Save->Stash.Append(Stash, 4);
    Save->Upgrades.Append(Upgrades, 3);
    Save->Raids = RaidNumber;
    WriteSkillProgress(*Save);
    if (!UGameplayStatics::SaveGameToSlot(Save, SaveSlot, 0))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to save expedition progress."));
    }
}

bool AExpeditionMode::Buy(int32 Upgrade)
{
    if (Phase != EPhase::Ship || Upgrade < 0 || Upgrade >= 3 || Upgrades[Upgrade])
    {
        return false;
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (Stash[Index] < Cost[Upgrade][Index])
        {
            Tell(TEXT("На складе не хватает ресурсов."));
            return false;
        }
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        Stash[Index] -= Cost[Upgrade][Index];
    }
    Upgrades[Upgrade] = 1;
    SaveShip();
    Tell(TEXT("Модуль установлен. Эффект действует со следующего рейда."));
    Play(ECue::Success);
    return true;
}

AExpeditionController::AExpeditionController()
{
    bAutoManageActiveCameraTarget = false;
    bShowMouseCursor = true;
    DefaultMouseCursor = EMouseCursor::Crosshairs;
}

void AExpeditionController::PlayerTick(float Delta)
{
    Super::PlayerTick(Delta);
    if (!bConfiguredInput && PlayerInput)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        SetInputMode(Mode);
        bConfiguredInput = true;
    }
    if (AExpeditionMode* Game = GetWorld()->GetAuthGameMode<AExpeditionMode>())
    {
        Game->Step(*this, FMath::Min(Delta, .05f));
    }
}

void AExpeditionMode::Step(AExpeditionController& Controller, float Delta)
{
    if (!Camera)
    {
        return;
    }
    if (Controller.GetViewTarget() != Camera)
    {
        Controller.SetViewTarget(Camera);
    }

    NoticeTime = FMath::Max(0.f, NoticeTime - Delta);
    if (Phase == EPhase::Raid)
    {
        TickRaid(Controller, Delta);
    }
    else if (Controller.WasInputKeyJustPressed(EKeys::Enter))
    {
        if (Phase == EPhase::Ship)
        {
            StartRaid();
        }
        else
        {
            Phase = EPhase::Ship;
            NoticeTime = 0;
        }
    }
    else if (Phase == EPhase::Ship)
    {
        TickShip(Controller);
    }

    const bool bInRaid = Phase == EPhase::Raid;
    const FVector2D Focus = bInRaid ? Squad[Active].Position : FVector2D(6400, 3900);
    CameraFocus = FMath::Vector2DInterpTo(CameraFocus, Focus, Delta, 7);
    const FVector FocusPoint = WorldPoint(CameraFocus);
    const FVector Offset = bInRaid ? FVector(-995, 0, 2260) : FVector(-2300, -450, 4130);
    Camera->SetActorLocationAndRotation(FocusPoint + Offset, (-Offset).Rotation());

    if (Controller.WasInputKeyJustPressed(EKeys::F10))
    {
        bMuted = !bMuted;
        Tell(bMuted ? TEXT("Звук выключен.") : TEXT("Звук включен."));
    }
}

void AExpeditionMode::Tell(const FString& Message)
{
    Notice = Message;
    NoticeTime = 4;
}
