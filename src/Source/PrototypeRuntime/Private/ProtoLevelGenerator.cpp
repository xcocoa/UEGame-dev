// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ProtoLevelGenerator.cpp — 程序化生成 80×80m 场景

#include "ProtoLevelGenerator.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "Components/BrushComponent.h"
#include "EngineUtils.h"
#include "Math/UnrealMathUtility.h"

AProtoLevelGenerator::AProtoLevelGenerator()
{
    PrimaryActorTick.bCanEverTick = false;
}

void AProtoLevelGenerator::BeginPlay()
{
    Super::BeginPlay();
    SpawnGround();
    SpawnBuildings();
    SpawnLights();
    SpawnNavMesh();
}

// ---------- 地面 ----------
void AProtoLevelGenerator::SpawnGround()
{
    UStaticMesh* PlaneMesh = Cast<UStaticMesh>(
        StaticLoadObject(UStaticMesh::StaticClass(), nullptr,
            TEXT("/Engine/BasicShapes/Plane.Plane")));
    if (!PlaneMesh) return;

    AStaticMeshActor* Ground = GetWorld()->SpawnActor<AStaticMeshActor>(
        AStaticMeshActor::StaticClass(),
        FVector(0.f, 0.f, 0.f),
        FRotator::ZeroRotator);
    if (!Ground) return;

    Ground->GetStaticMeshComponent()->SetStaticMesh(PlaneMesh);
    Ground->GetStaticMeshComponent()->SetMobility(EComponentMobility::Static);

    // Plane 默认 1m×1m，缩放 800 → 80m×80m（UE 单位 1cm，100 scale = 1m 的面板）
    // /Engine/BasicShapes/Plane 默认 100cm×100cm，scale 800 = 80000cm = 800m
    // 实际 Plane 是 100cm，scale(80,80,1) = 8000cm = 80m
    Ground->SetActorScale3D(FVector(80.f, 80.f, 1.f));
}

// ---------- 建筑 ----------
bool AProtoLevelGenerator::OverlapsExisting(FVector Center, float HalfExtent) const
{
    for (const FBuildingRecord& B : PlacedBuildings)
    {
        float Dist = FVector::Dist2D(Center, B.Center);
        if (Dist < (HalfExtent + B.HalfExtent + 200.f)) // 2m 间距
            return true;
    }
    return false;
}

void AProtoLevelGenerator::SpawnBuildings()
{
    UStaticMesh* CubeMesh = Cast<UStaticMesh>(
        StaticLoadObject(UStaticMesh::StaticClass(), nullptr,
            TEXT("/Engine/BasicShapes/Cube.Cube")));
    if (!CubeMesh) return;

    // 场景半径（地面 80m，留 5m 边距）
    const float HalfField = 3500.f; // cm
    const int32 NumBuildings = FMath::RandRange(15, 25);
    const int32 MaxAttempts = 200;

    for (int32 i = 0; i < NumBuildings; ++i)
    {
        for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
        {
            float W = FMath::RandRange(300.f, 800.f);   // 宽 3-8m（cm）
            float H = FMath::RandRange(400.f, 1200.f);  // 高 4-12m（cm）
            float X = FMath::RandRange(-HalfField, HalfField);
            float Y = FMath::RandRange(-HalfField, HalfField);
            float HalfExt = W * 0.5f;

            if (OverlapsExisting(FVector(X, Y, 0.f), HalfExt))
                continue;

            // Cube 默认 100cm，scale(W/100, W/100, H/100)
            float ScaleXY = W / 100.f;
            float ScaleZ  = H / 100.f;

            AStaticMeshActor* Building = GetWorld()->SpawnActor<AStaticMeshActor>(
                AStaticMeshActor::StaticClass(),
                FVector(X, Y, H * 0.5f),
                FRotator::ZeroRotator);
            if (!Building) break;

            Building->GetStaticMeshComponent()->SetStaticMesh(CubeMesh);
            Building->GetStaticMeshComponent()->SetMobility(EComponentMobility::Static);
            Building->SetActorScale3D(FVector(ScaleXY, ScaleXY, ScaleZ));

            FBuildingRecord Rec;
            Rec.Center = FVector(X, Y, 0.f);
            Rec.HalfExtent = HalfExt;
            PlacedBuildings.Add(Rec);
            break;
        }
    }
}

// ---------- 点光源 ----------
void AProtoLevelGenerator::SpawnLights()
{
    const FVector Positions[4] = {
        FVector( 2000.f,  2000.f, 600.f),
        FVector(-2000.f,  2000.f, 600.f),
        FVector( 2000.f, -2000.f, 600.f),
        FVector(-2000.f, -2000.f, 600.f)
    };

    for (int32 i = 0; i < 4; ++i)
    {
        APointLight* Light = GetWorld()->SpawnActor<APointLight>(
            APointLight::StaticClass(), Positions[i], FRotator::ZeroRotator);
        if (Light)
        {
            Light->PointLightComponent->SetIntensity(5000.f);
            Light->PointLightComponent->SetAttenuationRadius(4000.f);
        }
    }
}

// ---------- NavMesh ----------
void AProtoLevelGenerator::SpawnNavMesh()
{
    // 在运行时 Spawn NavMeshBoundsVolume 需要后续手动 Build
    // 使用 AVolume 方法：直接在关卡已有的 NavMeshBoundsVolume 上设置 Bounds
    // 若关卡里已有就跳过；若没有则 Spawn 一个
    for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
    {
        // 已存在，直接返回
        return;
    }

    FActorSpawnParameters Params;
    ANavMeshBoundsVolume* NavVol = GetWorld()->SpawnActor<ANavMeshBoundsVolume>(
        ANavMeshBoundsVolume::StaticClass(),
        FVector(0.f, 0.f, 500.f),
        FRotator::ZeroRotator,
        Params);

    if (NavVol)
    {

        // 覆盖 90m×90m×15m 范围
        NavVol->SetActorScale3D(FVector(90.f, 90.f, 15.f));
    }
}
