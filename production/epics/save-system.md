# Epic: 存档系统 (Save System)

## Epic ID
E-002

## Module
SaveSystem (S11)

## GDD Source
- `design/gdd/save-system.md`

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- S11 实现为 `USaveSystemSubsystem`
- **ADR-003**: DataAsset-Driven Configuration -- AutoSaveConfig 参数可调
- **ADR-004**: ObserverCore Shared Types -- FProgressSaveData, FNarrativeSaveData 结构体
- **ADR-005**: Initialization Order -- S11 是 PostInit Phase 2 的第一步（Step 1）

## Scope

### 包含
- `USaveSystemSubsystem` 实现（UGameInstanceSubsystem）
- `UObserverSaveGame` 子类（USaveGame 扩展，含 CRC32 校验）
- SaveToSlot() / LoadFromSlot() / SlotExists() / DeleteSlot() 接口
- CommitSeenNode() 原子写入接口（同步阻塞，S03 专用）
- Auto-save 计时器机制（30s 间隔，RUN_ACTIVE 期间）
- 崩溃恢复机制（bRunInProgress 标志检测）
- CRC32 校验与损坏处理（重命名 + 新游戏重置）
- 版本迁移链（v1 -> v2 -> v3 顺序迁移）
- 单写入队列（FIFO，防止并发写入）
- 2 槽 MVP（slot_manual_0, slot_auto）
- SaveMigrator 组件
- PostInit() 实现（加载存档、校验、崩溃检测）
- OnSaveCorrupted Delegate 触发

### 不包含
- 云存储同步（iOS iCloud / Android）-- 推迟到移动端阶段
- 多存档槽 UI（MVP 仅 2 槽）
- 存档截图预览
- 跨平台存档迁移

## Dependencies
- **E-001** (ObserverCore): 需要 FProgressSaveData, FNarrativeSaveData 等类型定义

## MVP Required
是 -- 无存档则 Roguelite 循环无意义；S05/S03/S10 的进度持久化依赖 S11

## Estimated Effort
**M** (Medium)
- 约 4-6 天
- 核心 USaveGame 序列化逻辑
- CRC32 校验 + 损坏处理
- 原子写入（CommitSeenNode）
- 崩溃恢复逻辑
- 版本迁移框架

## Untraced Requirements
- TR-S11-008 (单写入队列 FIFO): ADR 中未专门覆盖此实现细节
- 存档文件大小监控/预算：GDD 未定义存档文件的最大允许大小
- 自动存档失败时的用户通知策略：GDD 未明确在 auto-save 写入失败时是否通知玩家
