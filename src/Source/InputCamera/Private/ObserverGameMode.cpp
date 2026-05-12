// Copyright (c) Claude Code Game Studios. All Rights Reserved.
#include "ObserverGameMode.h"
#include "ObserverPlayerCharacter.h"
#include "ObserverPlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "Engine/World.h"

AObserverGameMode::AObserverGameMode()
{
    DefaultPawnClass = AObserverPlayerCharacter::StaticClass();
    PlayerControllerClass = AObserverPlayerController::StaticClass();
}

AActor* AObserverGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    // 先尝试正常查找 PlayerStart
    AActor* Found = Super::ChoosePlayerStart_Implementation(Player);
    if (Found)
    {
        return Found;
    }

    // 没有 PlayerStart — 在世界原点上方动态创建一个
    UWorld* World = GetWorld();
    if (World)
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.Name = FName(TEXT("AutoPlayerStart"));
        APlayerStart* AutoStart = World->SpawnActor<APlayerStart>(
            APlayerStart::StaticClass(),
            FVector(0.0f, 0.0f, 200.0f),  // 原点上方 200cm
            FRotator::ZeroRotator,
            SpawnParams
        );
        if (AutoStart)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[ObserverGameMode] No PlayerStart found — spawned auto PlayerStart at origin"));
            return AutoStart;
        }
    }

    return nullptr;
}
