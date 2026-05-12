// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ProtoNPC.h — 简易巡逻 NPC（Cube 头 + AIController + Timer 巡逻）

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ProtoNPC.generated.h"

class UStaticMeshComponent;

UCLASS()
class PROTOTYPERUNTIME_API AProtoNPC : public ACharacter
{
    GENERATED_BODY()

public:
    AProtoNPC();

    // 头部标识 Mesh（Sphere）
    UPROPERTY(VisibleAnywhere)
    UStaticMeshComponent* HeadMesh;

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

    // 供 GameMode 检测逻辑读取朝向
    FVector GetFacingDirection() const { return GetActorForwardVector(); }

private:
    TArray<FVector> PatrolPoints;
    int32 CurrentPatrolIndex;

    // Tick 巡逻状态
    bool bWaiting = false;
    float WaitRemaining = 0.f;
    float StuckTimer = 0.f;  // 被建筑阻挡的累计时间

    void GeneratePatrolPoints();
};
