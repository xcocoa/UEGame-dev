# S-007: 实现 UObserverSaveGame 数据结构和 CRC32 校验

## Meta
- **Epic**: E-002 存档系统 (Save System)
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S11-001: UObserverSaveGame 继承 USaveGame，含 CRC32 校验和验证
- TR-S11-006: 版本迁移 — 顺序 v1->v2->v3 迁移链
- TR-S11-007: 损坏处理 — 重命名为 _corrupted_[timestamp].sav，重置为新游戏
- Save System GDD Section 3.3: 完整存档数据结构（元数据 + S05/S03/S04/S10 数据块）
- Save System GDD Section 4.1: Checksum = CRC32(serialize(SaveData excluding Checksum field))
- Save System GDD Section 4.4: 版本迁移判断公式
- Save System GDD EC-01: 存档文件损坏处理流程
- Save System GDD EC-02: 高版本存档拒绝加载
- Save System GDD EC-03: 低版本存档顺序迁移

## ADR Guidance
- ADR-003: 存档参数（AutoSaveInterval, MaxRetryCount）可调，存储在 DataAsset 或配置中
- ADR-004: UObserverSaveGame 使用 ObserverCore 中定义的枚举类型
- ADR-005: S11 PostInit 加载存档、校验 CRC32、检测崩溃恢复标记

## Control Manifest Rules
- G-09: AutoSaveIntervalSeconds 等可调值必须存储在 DataAsset 或配置中
- S11-03: 存档文件格式和版本管理配置必须来自 DataAsset
- N-15: 禁止在 C++ 中硬编码游戏数值常量（存档间隔等应可配置）

## Description
完整实现 UObserverSaveGame 的数据结构、CRC32 校验逻辑、以及版本迁移框架。

### 1. UObserverSaveGame 完整实现
补充 S-006 骨架中的 UObserverSaveGame 类：
- 实现所有子结构体: FCharacterProgressSaveData, FCharacterStorySaveData, FPlayerChoiceRecord, FAppearanceConfigSaveData
- 确保所有字段有正确的 `UPROPERTY(SaveGame)` 标记和默认值

### 2. CRC32 校验
- `CalculateChecksum()`: 将 Checksum 字段置零 -> FObjectWriter 序列化为字节数组 -> FCrc::MemCrc32 -> 存入 Checksum 字段
- `ValidateChecksum()`: 加载后重新计算 CRC32 并与存储值比对
- 校验不匹配时: 触发 OnSaveCorrupted 事件，重命名损坏文件为 `[SlotID]_corrupted_[timestamp].sav`

### 3. 版本迁移框架 (SaveMigrator)
- `MigrateIfNeeded(UObserverSaveGame*)`: 检查 SaveVersion，逐版本迁移
- v1 -> v2 示例迁移函数（按 GDD Section 4.4）
- 迁移失败时降级为损坏处理流程
- 高版本存档拒绝加载（EC-02）

### 4. 损坏处理
- 重命名损坏文件（不删除）
- 广播 OnSaveCorrupted
- 创建空的新游戏状态

## Acceptance Criteria
- [ ] AC-1: UObserverSaveGame 包含 GDD Section 3.3 定义的全部字段，所有子结构体正确定义
- [ ] AC-2: CalculateChecksum() 使用 FCrc::MemCrc32 计算校验和，计算前将 Checksum 字段置零
- [ ] AC-3: ValidateChecksum() 返回 true 当校验一致，返回 false 当不一致
- [ ] AC-4: 对同一份 SaveGame 对象，CalculateChecksum() 后 ValidateChecksum() 始终返回 true（幂等性）
- [ ] AC-5: 修改任意一个 SaveGame 字段后，ValidateChecksum() 返回 false（完整性检测）
- [ ] AC-6: MigrateIfNeeded() 对 SaveVersion < CurrentSaveVersion 的存档执行顺序迁移
- [ ] AC-7: SaveVersion > CurrentSaveVersion 时拒绝加载，返回 nullptr
- [ ] AC-8: 损坏文件被重命名为 [SlotID]_corrupted_[timestamp].sav，原路径不再存在

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/save-system/test_checksum_validation.cpp
- **Path**: tests/unit/save-system/test_version_migration.cpp

## Dependencies
- Blocked by: S-006 (SaveSystem 模块骨架和 UObserverSaveGame 声明)
- Blocks: S-008 (读写流程依赖校验逻辑), S-009 (CommitSeenNode 依赖校验重算)
