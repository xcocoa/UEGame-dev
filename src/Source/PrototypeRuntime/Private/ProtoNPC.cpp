// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ProtoNPC.cpp — 巡逻 NPC 实现

#include "ProtoNPC.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "AIController.h"
#include "Engine/World.h"
#include "Math/UnrealMathUtility.h"
#include "UObject/ConstructorHelpers.h"

AProtoNPC::AProtoNPC()
    : CurrentPatrolIndex(0)
{
    PrimaryActorTick.bCanEverTick = true;

    // 胶囊体已由 ACharacter 创建，设置尺寸
    GetCapsuleComponent()->SetCapsuleSize(34.f, 88.f);

    // 头部标识：Sphere
    HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
    HeadMesh->SetupAttachment(GetRootComponent());
    HeadMesh->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
    HeadMesh->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.5f));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(
        TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (SphereMesh.Succeeded())
    {
        HeadMesh->SetStaticMesh(SphereMesh.Object);
    }

    // 使用默认 AIController
    AIControllerClass = AAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AProtoNPC::BeginPlay()
{
    Super::BeginPlay();
    GeneratePatrolPoints();
    WaitRemaining = 1.0f;  // 等 1 秒后开始巡逻
    bWaiting = true;
}

void AProtoNPC::GeneratePatrolPoints()
{
    const float HalfField = 3000.f;
    const int32 Count = FMath::RandRange(4, 6);
    const int32 MaxAttempts = 20;  // 每个点最多尝试 20 次

    for (int32 i = 0; i < Count; ++i)
    {
        for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
        {
            float X = FMath::RandRange(-HalfField, HalfField);
            float Y = FMath::RandRange(-HalfField, HalfField);
            FVector Candidate(X, Y, 90.f);

            // 从上方向下做射线检测，确保该位置没有建筑阻挡
            FHitResult Hit;
            FVector Start = Candidate + FVector(0.f, 0.f, 500.f);
            FVector End = Candidate;
            FCollisionQueryParams Params;
            Params.AddIgnoredActor(this);

            bool bHit = GetWorld()->LineTraceSingleByChannel(
                Hit, Start, End, ECC_WorldStatic, Params);

            // 如果没命中 或 命中的是地面（Z 接近 0），则有效
            if (!bHit || Hit.ImpactPoint.Z < 10.f)
            {
                PatrolPoints.Add(FVector(X, Y, 0.f));
                break;
            }
            // 否则该位置在建筑下方，重试
        }
    }

    // 至少保证有 2 个巡逻点
    if (PatrolPoints.Num() < 2)
    {
        PatrolPoints.Add(FVector(500.f, 500.f, 0.f));
        PatrolPoints.Add(FVector(-500.f, -500.f, 0.f));
    }
}

void AProtoNPC::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (PatrolPoints.Num() == 0) return;

    // 等待状态：在当前点停留一会
    if (bWaiting)
    {
        WaitRemaining -= DeltaTime;
        if (WaitRemaining <= 0.f)
        {
            bWaiting = false;
            CurrentPatrolIndex = (CurrentPatrolIndex + 1) % PatrolPoints.Num();
        }
        return;
    }

    // 移动到目标点
    FVector Target = PatrolPoints[CurrentPatrolIndex];
    Target.Z = GetActorLocation().Z;  // 保持相同高度

    FVector ToTarget = Target - GetActorLocation();
    float DistToTarget = ToTarget.Size2D();

    if (DistToTarget < 100.f)  // 到达（1m 容差）
    {
        bWaiting = true;
        WaitRemaining = FMath::RandRange(1.5f, 3.5f);
        return;
    }

    // 朝目标方向移动
    FVector Dir = ToTarget.GetSafeNormal2D();
    float Speed = 200.f;  // 2 m/s 步行速度

    FVector NewLoc = GetActorLocation() + Dir * Speed * DeltaTime;

    // Sweep 碰撞检测：如果前方有障碍物则跳过当前巡逻点
    FHitResult Hit;
    bool bBlocked = SetActorLocation(NewLoc, true, &Hit);

    if (Hit.bBlockingHit)
    {
        // 被阻挡 → 累加卡住计时
        StuckTimer += DeltaTime;
        if (StuckTimer > 1.0f)
        {
            // 卡住超过 1 秒 → 跳过当前点，走下一个
            CurrentPatrolIndex = (CurrentPatrolIndex + 1) % PatrolPoints.Num();
            StuckTimer = 0.f;
        }
    }
    else
    {
        StuckTimer = 0.f;
    }

    // 面朝移动方向
    FRotator LookRot = Dir.Rotation();
    SetActorRotation(FRotator(0.f, LookRot.Yaw, 0.f));
}
