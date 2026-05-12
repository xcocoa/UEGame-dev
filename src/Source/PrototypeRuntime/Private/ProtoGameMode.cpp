// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ProtoGameMode.cpp — 检测逻辑 + 胜负判定

#include "ProtoGameMode.h"
#include "ProtoNPC.h"
#include "ProtoHUD.h"
#include "ProtoLevelGenerator.h"
#include "ObserverPlayerCharacter.h"      // InputCamera 模块
#include "ObserverPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Math/UnrealMathUtility.h"
#include "TimerManager.h"

AProtoGameMode::AProtoGameMode()
{
    PrimaryActorTick.bCanEverTick = true;

    DefaultPawnClass      = AObserverPlayerCharacter::StaticClass();
    PlayerControllerClass = AObserverPlayerController::StaticClass();
    HUDClass              = AProtoHUD::StaticClass();
}

void AProtoGameMode::BeginPlay()
{
    Super::BeginPlay();

    // Spawn 场景生成器
    GetWorld()->SpawnActor<AProtoLevelGenerator>(
        AProtoLevelGenerator::StaticClass(),
        FVector::ZeroVector, FRotator::ZeroRotator);

    // Spawn NPC
    FVector NPCStart(500.f, 500.f, 90.f);
    NPC = GetWorld()->SpawnActor<AProtoNPC>(
        AProtoNPC::StaticClass(), NPCStart, FRotator::ZeroRotator);

    // 强制解除 UI 输入阻断 + 设置 InputMode 为纯游戏模式
    FTimerHandle UnblockTimer;
    GetWorldTimerManager().SetTimer(UnblockTimer, [this]()
    {
        APlayerController* PC = GetWorld()->GetFirstPlayerController();
        if (PC)
        {
            // 设置输入模式为纯游戏（捕获键鼠，隐藏光标）
            FInputModeGameOnly InputMode;
            PC->SetInputMode(InputMode);
            PC->bShowMouseCursor = false;

            if (AObserverPlayerCharacter* Char = Cast<AObserverPlayerCharacter>(PC->GetPawn()))
            {
                Char->OnUIStateChanged(false);
            }
        }
    }, 0.5f, false);

    BindRestartKey();
}

// ---- 检测速率计算 ----
float AProtoGameMode::CalcDetectionRate(float DistanceCm, bool bInFrontCone) const
{
    float Rate = 0.f;
    float DistM = DistanceCm / 100.f;

    if (DistM < 5.f)
        Rate = 0.5f;       // 极近：2 秒被发现
    else if (DistM < 12.f)
        Rate = 0.12f;      // 近距：高风险高回报区
    else if (DistM < 22.f)
        Rate = 0.04f;      // 中距：适度风险
    else if (DistM <= 30.f)
        Rate = 0.01f;      // 远距：微小但存在的风险
    // >30m 不增加检测，但 LostTimer 单独处理

    if (bInFrontCone)
        Rate *= 2.f;

    return Rate;
}

void AProtoGameMode::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (bGameOver) return;
    if (!NPC) return;

    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;

    APawn* PlayerPawn = PC->GetPawn();
    if (!PlayerPawn) return;

    // ---- 距离 ----
    float DistCm = FVector::Dist(PlayerPawn->GetActorLocation(), NPC->GetActorLocation());
    float DistM  = DistCm / 100.f;

    // ---- 视锥判断：NPC 正前方 60° ----
    FVector ToPlayer    = (PlayerPawn->GetActorLocation() - NPC->GetActorLocation()).GetSafeNormal();
    FVector NPCForward  = NPC->GetFacingDirection();
    float   DotProduct  = FVector::DotProduct(NPCForward, ToPlayer);
    bool    bInCone     = DotProduct > FMath::Cos(FMath::DegreesToRadians(45.f)); // ±45°

    // ---- 检测累积 / 衰减 ----
    float Rate = CalcDetectionRate(DistCm, bInCone);
    if (Rate > 0.f)
    {
        DetectionLevel = FMath::Clamp(DetectionLevel + Rate * DeltaTime, 0.f, 1.f);
    }
    else if (DistM >= 5.f)
    {
        // 安全距离时警觉值衰减（0.1/秒）
        DetectionLevel = FMath::Clamp(DetectionLevel - 0.1f * DeltaTime, 0.f, 1.f);
    }

    if (DetectionLevel >= 1.f)
    {
        TriggerGameOver(false);
        return;
    }

    // ---- 跟踪计时（5-30m 才算有效跟踪，按距离加权）----
    if (DistM >= 5.f && DistM <= 30.f)
    {
        // 距离越近效率越高：5-12m → ×2.0，12-22m → ×1.3，22-30m → ×0.8
        float TrackMultiplier = 1.0f;
        if (DistM < 12.f)
            TrackMultiplier = 2.0f;
        else if (DistM < 22.f)
            TrackMultiplier = 1.3f;
        else
            TrackMultiplier = 0.8f;

        TrackingTime += DeltaTime * TrackMultiplier;
        LostTimer = 0.f;

        if (TrackingTime >= 60.f)
        {
            TriggerGameOver(true);
            return;
        }
    }
    else if (DistM > 30.f)
    {
        // 丢失计时（15 秒容错）
        LostTimer += DeltaTime;
        if (LostTimer >= 15.f)
        {
            TriggerGameOver(false);
            return;
        }
    }
    else
    {
        // <5m 范围：危险，不计跟踪时间，检测在加
        LostTimer = 0.f;
    }

    UpdateHUD(DistCm);
}

void AProtoGameMode::UpdateHUD(float DistanceCm)
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;

    AProtoHUD* HUD = Cast<AProtoHUD>(PC->GetHUD());
    if (!HUD) return;

    HUD->DetectionLevel = DetectionLevel;
    HUD->DistanceToNPC  = DistanceCm;
    HUD->TrackingTime   = TrackingTime;
    HUD->LostTimer      = LostTimer;
    HUD->bGameOver      = bGameOver;
    HUD->bSuccess       = false;
}

void AProtoGameMode::TriggerGameOver(bool bWin)
{
    bGameOver = true;

    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;

    AProtoHUD* HUD = Cast<AProtoHUD>(PC->GetHUD());
    if (HUD)
    {
        HUD->bGameOver = true;
        HUD->bSuccess  = bWin;
    }
}

void AProtoGameMode::BindRestartKey()
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->InputComponent) return;

    PC->InputComponent->BindAction(
        "Restart", IE_Pressed, this, &AProtoGameMode::OnRestartPressed);

    // 触摸重启：游戏结束后点击屏幕任意位置重启
    PC->InputComponent->BindTouch(
        IE_Pressed, this, &AProtoGameMode::OnTouchRestart);
}

void AProtoGameMode::OnRestartPressed()
{
    if (!bGameOver) return;
    UGameplayStatics::OpenLevel(this, FName(*GetWorld()->GetName()), true);
}

void AProtoGameMode::OnTouchRestart(ETouchIndex::Type FingerIndex, FVector Location)
{
    if (!bGameOver) return;
    UGameplayStatics::OpenLevel(this, FName(*GetWorld()->GetName()), true);
}
