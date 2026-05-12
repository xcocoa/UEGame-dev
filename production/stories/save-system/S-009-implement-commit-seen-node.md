# S-009: 实现 CommitSeenNode 即时落盘

## Meta
- **Epic**: E-002 存档系统 (Save System)
- **Type**: Logic
- **Priority**: P1 (must-have)
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- TR-S11-003: CommitSeenNode: synchronous blocking atomic write (same-frame disk persistence)
- TR-S03-004: SeenNodeIDs written immediately on node activation (before run success/failure)

## ADR Guidance
- ADR-005: 架构文档 Section 5.3 定义 Seen-Node Atomic Write 流程
- ADR-004: FNarrativeSaveData.SeenNodeIDs 为 TArray<FString>

## Control Manifest Rules
- S11-05: 注意 -- CommitSeenNode 是唯一例外于异步 IO 规则的操作，因为 GDD 明确要求同步阻塞（same-frame persistence）
- G-17: 公开 API 方法必须包含 doc 注释
- G-18: 游戏玩法数值必须数据驱动

## Description
实现 CommitSeenNode() 原子写入机制，确保叙事节点 ID 在激活的同一帧内持久化到磁盘。

### 设计原理
《观察者协议》的叙事系统需要保证：即使游戏在节点激活后立即崩溃，该节点也不会重复触发。这要求 SeenNodeIDs 的持久化是同步阻塞的，在函数返回前数据必须在磁盘上。

### 实现细节

```cpp
/**
 * 原子写入已查看的叙事节点 ID。
 * 同步阻塞操作 -- 数据在函数返回前写入磁盘。
 * 幂等：重复写入相同 NodeID 为 no-op。
 *
 * @param CharacterID 角色标识
 * @param NodeID 叙事节点标识
 */
void CommitSeenNode(const FString& CharacterID, const FString& NodeID);
```

实现流程：
1. 检查 NodeID 是否已在 SeenNodeIDs 中（幂等检查）
2. 如果已存在 -> 直接返回（no-op）
3. 如果不存在 -> 追加到 UObserverSaveGame.NarrativeData.SeenNodeIDs
4. 重新计算 CRC32
5. **同步**调用 UGameplayStatics::SaveGameToSlot("slot_auto", 0, false)
6. 函数返回（此时数据已在磁盘）

### 性能注意事项
- 这是一个同步阻塞 IO 操作，会在当前帧产生 stall
- 叙事节点激活频率低（每次运行约 3-10 次），因此可接受
- 每次写入的数据量小（仅追加一个 FString + 重新序列化整个 SaveGame）
- 写入使用 slot_auto 专用槽位

### 与写入队列的交互
- CommitSeenNode 绕过 FIFO 写入队列（同步阻塞，不排队）
- 如果 FIFO 队列正在执行异步写入，CommitSeenNode 必须等待其完成后再执行
- 使用互斥锁或标志位防止并发写入冲突

## Acceptance Criteria
- [ ] AC-1: CommitSeenNode 将 NodeID 追加到 SaveGame.NarrativeData.SeenNodeIDs 并写入磁盘
- [ ] AC-2: 函数返回后，重新 LoadGameFromSlot 可以读到刚写入的 NodeID
- [ ] AC-3: 幂等性 -- 重复调用相同 (CharacterID, NodeID) 不产生重复条目，不触发额外 IO
- [ ] AC-4: CRC32 在写入前重新计算，写入后的文件校验通过
- [ ] AC-5: 与 FIFO 写入队列无冲突 -- 在 AutoSave 进行中调用 CommitSeenNode 不导致数据损坏
- [ ] AC-6: 操作耗时 < 50ms（开发机器上，小文件同步写入）

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/save-system/test_commit_seen_node.cpp

## Dependencies
- Blocked by: S-007 (SaveGame 数据结构), S-008 (基础存档流程和写入队列)
- Blocks: 无（S03 NarrativeSystem 将在后续 Epic 中消费此接口）
