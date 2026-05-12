// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ProtoHUD.h — Canvas HUD：检测条 + 距离 + 成功/失败提示

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ProtoHUD.generated.h"

UCLASS()
class PROTOTYPERUNTIME_API AProtoHUD : public AHUD
{
    GENERATED_BODY()

public:
    // 由 GameMode 每帧写入，HUD 读取并绘制
    float DetectionLevel = 0.f;     // 0-1
    float DistanceToNPC  = 0.f;     // cm
    float TrackingTime   = 0.f;     // 已跟踪秒数
    float LostTimer      = 0.f;     // 丢失计时（>30m 时累加）
    bool  bGameOver      = false;
    bool  bSuccess       = false;

    virtual void DrawHUD() override;
};
