# S-008: 实现存档/读档核心流程

## Meta
- **Epic**: E-002 存档系统 (Save System)
- **Type**: Integration
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S11-002: 2 槽 MVP (slot_manual_0, slot_auto)
- TR-S11-005: 崩溃恢复 — bRunInProgress 标志检测
- TR-S11-008: 单写入队列 FIFO 防止并发写入
- Save System GDD Section 3.5: 全量写入流程（收集数据 -> 填充字段 -> 计算 Checksum -> SaveGameToSlot）
- Save System GDD Section 3.6: 读取流程（LoadGameFromSlot -> Cast -> 校验 -> 迁移 -> 崩溃检测 -> 分发数据）
- Save System GDD Section 3.2: 存档触发规则（手动存档、运行结束、自动存档、正常退出）
- Save System GDD EC-04: 崩溃恢复流程（bRunInProgress == true）
- Save System GDD EC-05: 写入失败处理（重试 3 次）
- Save System GDD EC-06: 两槽位同时写入冲突（FIFO 队列）

## ADR Guidance
- ADR-001: S11 通过 GetSubsystem<T>() 获取 S05/S03/S04/S10 的数据提供接口
- ADR-005: S11 PostInit 第一步: 加载 slot_auto -> 校验 -> 崩溃检测 -> 提供 SaveData 给后续系统
- ADR-005: PostInit 后通过参数传递 SaveData 给 S05/S03/S10，不通过事件总线

## Control Manifest Rules
- F-01: S11 必须最先完成 PostInit
- F-05: S11 必须将存档数据通过参数传递给 S05/S03 的 PostInit
- S11-01: PostInit 序列第一步
- S11-02: 提供 FProgressSaveData 和 FNarrativeSaveData 两种存档数据类型
- S11-05: 存档/读档操作必须异步执行，禁止在 Tick 中同步 IO
- GR-06: 系统访问存档数据必须通过 PostInit 参数接收
- N-05: 禁止在 Tick 函数中同步加载

## Description
实现 USaveSystemSubsystem 的核心读写流程：SaveToSlot、LoadFromSlot、PostInit、以及 FIFO 写入队列。

### 1. SaveToSlot(SlotID, Callback) 全量写入
```
收集各系统数据（通过 GetSubsystem<T>() 查询各系统的 GetXxxForSave() 接口）
  -> 填充 UObserverSaveGame 各字段
  -> 更新元数据（LastSavedTimestamp, TotalPlaytimeSeconds）
  -> CalculateChecksum()
  -> UGameplayStatics::SaveGameToSlot()
  -> 调用 Callback
```
- 写入失败时：重试最多 3 次（RetryDelaySeconds=2.0），3 次均失败则日志 Error 并通知 UI
- 通过 FIFO 队列管理写入请求，同一时刻仅一个异步写入执行

### 2. LoadFromSlot(SlotID, Callback) 读取
```
UGameplayStatics::LoadGameFromSlot()
  -> nullptr? 创建新游戏默认 SaveGame
  -> Cast 为 UObserverSaveGame
  -> ValidateChecksum()? 损坏处理
  -> MigrateIfNeeded()
  -> 检查 bRunInProgress（崩溃恢复）
  -> Callback 返回 SaveGame 对象
```

### 3. PostInit() 实现
- 调用 LoadFromSlot("slot_auto") 加载自动存档
- 如果 slot_auto 不存在，尝试 slot_manual_0
- 如果都不存在，创建新游戏默认状态
- 缓存加载的 SaveGame 对象供 PostInitSystems() 后续步骤使用
- 提供 `GetLoadedSaveData()` 访问器

### 4. SlotExists / DeleteSlot
- SlotExists: UGameplayStatics::DoesSaveGameExist()
- DeleteSlot: UGameplayStatics::DeleteGameInSlot()

### 5. 崩溃恢复接口
- WasLastSessionCrash(): 检查缓存 SaveGame 的 bRunInProgress
- GetCrashRecoveryRunID(): 返回 RecoveryRunID
- ClearCrashFlag(): 设置 bRunInProgress=false 并立即写盘

### 6. FIFO 写入队列
- TQueue<FWriteRequest> 管理写入请求
- 同时只有一个写入操作执行
- 新请求追加到队列末尾

## Acceptance Criteria
- [ ] AC-1: SaveToSlot 成功时在磁盘生成对应 .sav 文件，LoadFromSlot 能正确还原全部字段
- [ ] AC-2: SaveToSlot -> LoadFromSlot 完整往返后，所有字段值与存入前一致（Round-trip 一致性）
- [ ] AC-3: LoadFromSlot 对不存在的槽位返回新游戏默认 SaveGame（不崩溃）
- [ ] AC-4: PostInit() 成功加载存档并通过 GetLoadedSaveData() 提供给后续系统
- [ ] AC-5: 写入失败时重试最多 3 次，3 次均失败后不崩溃，输出 Error 日志
- [ ] AC-6: FIFO 队列正确排序：同时触发的手动存档和自动存档按先后顺序依次执行
- [ ] AC-7: WasLastSessionCrash() 在 bRunInProgress==true 时返回 true
- [ ] AC-8: ClearCrashFlag() 设置 bRunInProgress=false 并立即写盘

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/save-system/test_save_load_roundtrip.cpp
- **Path**: tests/unit/save-system/test_write_queue_fifo.cpp

## Dependencies
- Blocked by: S-007 (CRC32 校验和版本迁移逻辑)
- Blocks: S-009 (CommitSeenNode 依赖写入管线), S-010 (自动存档依赖写入管线)
