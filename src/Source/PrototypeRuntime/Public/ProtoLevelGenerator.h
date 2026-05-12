// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ProtoLevelGenerator.h — BeginPlay 程序化生成场景

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProtoLevelGenerator.generated.h"

class UStaticMesh;

UCLASS()
class PROTOTYPERUNTIME_API AProtoLevelGenerator : public AActor
{
    GENERATED_BODY()

public:
    AProtoLevelGenerator();

protected:
    virtual void BeginPlay() override;

private:
    void SpawnGround();
    void SpawnBuildings();
    void SpawnLights();
    void SpawnNavMesh();

    // 建筑占位信息（简单碰撞检测用）
    struct FBuildingRecord
    {
        FVector Center;
        float HalfExtent; // 最大半边长
    };
    TArray<FBuildingRecord> PlacedBuildings;

    bool OverlapsExisting(FVector Center, float HalfExtent) const;
};
