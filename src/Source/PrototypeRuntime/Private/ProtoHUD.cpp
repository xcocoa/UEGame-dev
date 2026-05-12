// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// ProtoHUD.cpp

#include "ProtoHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

void AProtoHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) return;

    const float W = Canvas->SizeX;
    const float H = Canvas->SizeY;

    // ---- 左上：任务提示 ----
    FString Mission = TEXT("任务：跟踪目标 60 秒，保持 5-30m 范围内");
    DrawText(Mission, FLinearColor::White, 20.f, 20.f, GEngine->GetSmallFont(), 1.2f);

    // ---- 中上：检测条（200px 宽，20px 高）----
    const float BarW = 200.f;
    const float BarH = 20.f;
    const float BarX = (W - BarW) * 0.5f;
    const float BarY = 20.f;

    // 背景
    DrawRect(FLinearColor(0.2f, 0.2f, 0.2f, 0.8f), BarX - 2.f, BarY - 2.f, BarW + 4.f, BarH + 4.f);

    // 检测条颜色：绿→黄→红
    FLinearColor BarColor;
    if (DetectionLevel < 0.5f)
        BarColor = FLinearColor::LerpUsingHSV(FLinearColor::Green, FLinearColor::Yellow, DetectionLevel * 2.f);
    else
        BarColor = FLinearColor::LerpUsingHSV(FLinearColor::Yellow, FLinearColor::Red, (DetectionLevel - 0.5f) * 2.f);

    DrawRect(BarColor, BarX, BarY, BarW * DetectionLevel, BarH);

    // 检测条标签
    DrawText(FString(TEXT("警觉")), FLinearColor::White, BarX, BarY + BarH + 4.f, GEngine->GetSmallFont(), 1.0f);

    // ---- 中央：距离数字 ----
    float DistM = DistanceToNPC / 100.f;
    FString DistStr = FString::Printf(TEXT("距离: %.1f m"), DistM);
    DrawText(DistStr, FLinearColor::White, W * 0.5f - 60.f, H * 0.5f - 10.f,
             GEngine->GetSmallFont(), 1.5f);

    // ---- 跟踪计时 ----
    FString TimeStr = FString::Printf(TEXT("跟踪: %.1f / 60 s"), TrackingTime);
    DrawText(TimeStr, FLinearColor(0.f, 1.f, 1.f), W - 220.f, 20.f, GEngine->GetSmallFont(), 1.2f);

    // ---- 丢失警告（距离 > 30m 时显示倒计时）----
    if (LostTimer > 0.f)
    {
        float Remaining = 15.f - LostTimer;
        FString LostStr = FString::Printf(TEXT("目标丢失! %.0f 秒"), Remaining);
        // 颜色从黄色渐变到红色
        float Urgency = FMath::Clamp(LostTimer / 15.f, 0.f, 1.f);
        FLinearColor LostColor = FLinearColor::LerpUsingHSV(
            FLinearColor::Yellow, FLinearColor::Red, Urgency);
        DrawText(LostStr, LostColor, W * 0.5f - 80.f, H * 0.35f,
                 GEngine->GetMediumFont(), 2.0f);
    }

    // ---- 成功/失败 ----
    if (bGameOver)
    {
        // 半透明遮罩
        DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0.f, 0.f, W, H);

        FString Msg = bSuccess ? TEXT("任务完成！") : TEXT("任务失败");
        FLinearColor MsgColor = bSuccess ? FLinearColor::Green : FLinearColor::Red;
        DrawText(Msg, MsgColor, W * 0.5f - 80.f, H * 0.5f - 40.f,
                 GEngine->GetMediumFont(), 3.0f);
        DrawText(TEXT("点击屏幕重新开始"), FLinearColor::White, W * 0.5f - 100.f, H * 0.5f + 30.f,
                 GEngine->GetSmallFont(), 1.5f);
    }
}
