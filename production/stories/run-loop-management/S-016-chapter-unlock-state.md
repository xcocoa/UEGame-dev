# S-016: 章节解锁和 ChapterState 管理

## Meta
- **Epic**: E-003 Run Loop Management
- **Type**: Logic
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S05-005: Chapter 解锁: CompletionCount[N] >= MinChapterCompletion (默认 1)
- TR-S05-001: 解锁发生在 RUN_END 结算中

## ADR Guidance
- ADR-004: EChapterState 枚举 (LOCKED/AVAILABLE/COMPLETED/MASTERED) 定义在 ObserverCore
- ADR-003: MinChapterCompletion_ForNextUnlock 来自 URunLoopConfig DataAsset; 解锁定义来自 DT_UnlockDefinitions

## Control Manifest Rules
- G-05: OnUnlockTriggered(FUnlockData) 通过事件总线广播
- G-08: FUnlockData 参数封装为 USTRUCT
- G-09: 解锁条件阈值来自 DataAsset
- G-18: 解锁条件不硬编码
- N-15: 禁止在代码中硬编码解锁条件

## Description
实现完整的章节进度管理和解锁系统：

### ChapterState 管理
1. 维护 TMap<FName, TMap<int32, EChapterState>> — 每角色每章节状态
2. 初始化规则：每角色 Chapter 1 = Available，其余 = Locked
3. 状态升级路径：Locked -> Available -> Completed -> Mastered
4. 状态不可逆（不退回 Locked）
5. Completed -> Mastered：当 BestRating == S 时自动升级
6. 所有检查「已完成」使用 >= Completed（兼容 Mastered）

### 解锁系统
1. 解锁定义数据：DT_UnlockDefinitions DataTable
   - FUnlockDefinition: UnlockID, UnlockType, TargetCharacterID, RequiredChapterIndex, RequiredCompletionCount, RequiredRating, UnlockedContentID
2. 解锁条件检查逻辑：
   - 章节解锁：CompletionCount[N] >= MinChapterCompletion
   - 服装解锁：CompletionCount >= RequiredCompletionCount AND BestRating >= RequiredRating
3. PendingUnlockQueue 管理：
   - 满足条件且尚未在 UnlockRegistry 中的项加入队列
   - 排序规则：章节类型优先于服装类型
4. UnlockRegistry（TSet<FName>）管理：跟踪已解锁内容 ID

### LobbyMenuData 构建
1. 在进入 LOBBY 状态时构建 FLobbyMenuData
2. 聚合每角色每章节的 ChapterState, BestRating, ObservationProgress, CompletionCount
3. 计算 bIntelBonusReady（ObservationProgress >= 100.0）

### 存档/恢复
1. GetProgressDataForSave(): 序列化 ChapterStates + CompletionCounts + BestRatings + UnlockRegistry
2. RestoreProgressData(): 从 FProgressSaveData 恢复全部状态

## Acceptance Criteria
- [ ] AC-1: 初始状态下 Chapter 1 = Available, Chapter 2/3 = Locked
- [ ] AC-2: 完成 Chapter 1 一次后（CompletionCount=1），Chapter 2 自动解锁为 Available
- [ ] AC-3: 解锁不可逆：后续失败运行不将 Available 退回 Locked
- [ ] AC-4: S 评级完成将 ChapterState 从 Completed 升级为 Mastered
- [ ] AC-5: 服装解锁条件同时满足 CompletionCount 和 BestRating 时触发
- [ ] AC-6: 已在 UnlockRegistry 中的项不重复触发 OnUnlockTriggered
- [ ] AC-7: LobbyMenuData 正确反映所有角色/章节的当前状态和进度
- [ ] AC-8: 存档/恢复后所有 ChapterState 和 UnlockRegistry 一致（无数据丢失）
- [ ] AC-9: DT_UnlockDefinitions 为空时不崩溃，输出 Warning 日志

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/run-loop/chapter_state_unlock_test.cpp

## Dependencies
- Blocked by: S-014 (RUN_END 结算序列), S-015 (ObservationProgress)
- Blocks: 无（E-003 终端 Story）
