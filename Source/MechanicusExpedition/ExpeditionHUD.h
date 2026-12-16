#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ExpeditionHUD.generated.h"

class AExpeditionMode;
enum class ESite : uint8;

UCLASS()
class AExpeditionHUD final : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    float Scale = 1;
    float Width = 1600;
    float Height = 900;

    void Rect(float X, float Y, float W, float H, FLinearColor Color);
    void Line(FVector2D Start, FVector2D End, FLinearColor Color, float Thickness = 1);
    void Label(const FString& Value, float X, float Y, float Size, FLinearColor Color);
    void Center(const FString& Value, float X, float Y, float Size, FLinearColor Color);
    void Frame(float X, float Y, float W, float H);
    bool Locate(FVector Point, FVector2D& Screen) const;
    void Radar(const AExpeditionMode& Game, float X, float Y, float W, float H, bool bLarge);
    void Raid(const AExpeditionMode& Game);
    void DrawWorldFog(const AExpeditionMode& Game);
    void Ship(const AExpeditionMode& Game);
    void SkillSetup(const AExpeditionMode& Game);
    void RaidSkills(const AExpeditionMode& Game, float Y);
    void Debrief(const AExpeditionMode& Game);
};
