// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ObserverGameMode — 项目默认 GameMode
// 指定 DefaultPawnClass = AObserverPlayerCharacter
// 指定 PlayerControllerClass = AObserverPlayerController
// 支持无 PlayerStart 的空关卡直接 Play（fallback 到世界原点）

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ObserverGameMode.generated.h"

UCLASS()
class INPUTCAMERA_API AObserverGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AObserverGameMode();

    /** 当关卡没有 PlayerStart 时，fallback 到世界原点上方 */
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
};
