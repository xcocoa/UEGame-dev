// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-007 — UObserverSaveGame 完整数据结构和 CRC32 校验
// File:  SaveSystem/Private/ObserverSaveGame.cpp
//
// 实现 CalculateChecksum（CRC32）、ValidateChecksum、ResetToNewGame。
//
// 序列化策略:
//   FObjectAndNameAsStringProxyArchive(ArInner, true) 可将 UObject 的全部
//   UPROPERTY(SaveGame) 字段序列化为字节流，与 UE4 内置存档管道保持一致。
//   "true" 参数开启 bLoadIfFindFails，确保字节输出稳定（写模式下无副作用）。
//
// CRC32 选型理由:
//   · FCrc::MemCrc32 是 UE4 内置、零依赖的实现
//   · 32 位足以检测意外损坏（非加密需求，不需要更强算法）
//   · 与序列化字节流直接对接，无需额外转换

#include "ObserverSaveGame.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Misc/Crc.h"

// ============================================================
// CalculateChecksum [S-007 AC-4]
// ============================================================

void UObserverSaveGame::CalculateChecksum()
{
    // Step 1: 置零 Checksum 消除循环依赖
    //   若不清零，序列化字节流中包含旧 Checksum 值，
    //   导致每次计算结果都不同，幂等性被破坏。
    Checksum = 0;

    // Step 2: 将全部 UPROPERTY(SaveGame) 字段序列化为字节流
    TArray<uint8> Bytes;
    FMemoryWriter MemWriter(Bytes, /*bAllowResize=*/true);
    FObjectAndNameAsStringProxyArchive Ar(MemWriter, /*bLoadIfFindFails=*/true);
    // ArIsSaveGame = true 确保只序列化带 SaveGame 标记的属性，
    // 与 UGameplayStatics::SaveGameToSlot 的序列化范围完全一致。
    Ar.ArIsSaveGame = true;
    Serialize(Ar);

    // Step 3: 对字节流计算 CRC32 并写入字段
    // FCrc::MemCrc32 返回 uint32，Checksum 为 int32（UE4 UPROPERTY 不支持 uint32），
    // 通过 static_cast 进行位保持转换（符号位用作数据位，不影响校验正确性）。
    Checksum = static_cast<int32>(FCrc::MemCrc32(Bytes.GetData(), Bytes.Num()));
}

// ============================================================
// ValidateChecksum [S-007 AC-5]
// ============================================================

bool UObserverSaveGame::ValidateChecksum() const
{
    // 保存调用者存储的校验值
    const int32 StoredChecksum = Checksum;

    // 通过 const_cast 借用 CalculateChecksum() 重新计算
    // 注意: 这是此函数唯一允许修改成员的场合；
    //       函数结束前将 Checksum 恢复，对外仍表现为 const。
    UObserverSaveGame* MutableThis = const_cast<UObserverSaveGame*>(this);
    MutableThis->CalculateChecksum();
    const int32 RecalculatedChecksum = MutableThis->Checksum;

    // 恢复原值（无论校验是否通过）
    MutableThis->Checksum = StoredChecksum;

    return RecalculatedChecksum == StoredChecksum;
}

// ============================================================
// ResetToNewGame
// ============================================================

void UObserverSaveGame::ResetToNewGame()
{
    // 重置所有数据区为默认构造状态
    ProgressData  = FProgressSaveData();
    NarrativeData = FNarrativeSaveData();

    // 重置元数据
    SaveVersion    = CURRENT_SAVE_VERSION;
    bRunInProgress = false;
    SaveTimestamp  = FDateTime::UtcNow();

    // 重新计算校验值；调用结束后 ValidateChecksum() == true
    CalculateChecksum();
}
