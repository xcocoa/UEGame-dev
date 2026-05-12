// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ProtoGameMode.h — 游戏流程管理 + 检测逻辑

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ProtoGameMode.generated.h"

class AProtoNPC;
class AProtoHUD;

UCLASS()
class PROTOTYPERUNTIME_API AProtoGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AProtoGameMode();

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

private:
    // ---- 场景引用 ----
    UPROPERTY()
    AProtoNPC* NPC;

    // ---- 游戏状态 ----
    float DetectionLevel  = 0.f;   // 0-1，到 1 = 失败
    float TrackingTime    = 0.f;   // 成功跟踪秒数（距离 5-30m 时累加）
    float LostTimer       = 0.f;   // 距离 >30m 丢失计时
    bool  bGameOver       = false;

    // ---- 按 R / 触摸重启 ----
    void OnRestartPressed();
    void BindRestartKey();
    void OnTouchRestart(ETouchIndex::Type FingerIndex, FVector Location);

    // ---- 内部辅助 ----
    float CalcDetectionRate(float DistanceCm, bool bInFrontCone) const;
    void  UpdateHUD(float DistanceCm);
    void  TriggerGameOver(bool bWin);
};
