#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ExpeditionSave.generated.h"

UCLASS()
class UExpeditionSave final : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY()
    TArray<int32> Stash;
    UPROPERTY()
    TArray<int32> Upgrades;
    UPROPERTY()
    int32 Raids = 0;
    UPROPERTY()
    int32 Training = 3;
    UPROPERTY()
    TArray<int32> SkillRanks;
    UPROPERTY()
    TArray<int32> SkillSlots;
};
