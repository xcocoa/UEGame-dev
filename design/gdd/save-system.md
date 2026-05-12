# S11 — 存档系统 (Save System)

**文档版本**: Draft v1.0  
**最后更新**: 2026-04-29  
**作者**: 系统设计团队  
**状态**: 草稿  
**引擎**: Unreal Engine 4.26.2 · C++ + Blueprint · UE4 SaveGame System  

---

## 1. Overview

存档系统（S11）是《观察者协议》的底层持久化基础设施，负责将所有游戏进度数据序列化至磁盘并在会话启动时还原。系统提供统一的读写接口，屏蔽 PC 文件系统、iOS iCloud 及 Android 本地存储等平台差异；支持单手动槽位与单自动存档槽位（MVP 范围），在运行结束或运行中每 30 秒触发一次增量写盘。系统通过 `SaveVersion` 字段实现向前版本兼容，通过校验和字段在加载时检测文件损坏，并在损坏或版本不兼容时以明确的降级策略（而非崩溃）恢复游戏。S11 不含运行时逻辑，属于纯 I/O 系统；所有运行时决策由 S05（运行循环管理）和 S03（分支叙事系统）各自拥有。

---

## 2. Player Fantasy

玩家在完成一次艰难的潜伏观察任务后，知道自己的每一个发现、每一条解锁的故事线都被安全记录下来，下次打开游戏时一切如故。如果意外断电或强制关闭，自动存档能让玩家最多只损失 30 秒的观察进度，而叙事节点的阅读记录（已看过的对话）永远不会丢失，不需要玩家反复跳过已见过的内容。整个存档过程无感知、零等待——没有"正在存档"的漫长转圈，也没有"存档槽已满"的焦虑弹窗。

---

## 3. Detailed Rules

### 3.1 槽位结构（MVP）

| 槽位 ID | 类型 | 说明 |
|---------|------|------|
| `slot_manual_0` | 手动存档 | 唯一手动槽。玩家在主菜单"存档"按钮触发写入 |
| `slot_auto` | 自动存档 | 由系统自动维护，每 30 秒或运行结束时写入 |

- MVP 阶段仅开放以上两个槽位。后续版本可扩展至最多 3 个手动槽（参见 §7 调节旋钮）。  
- 两个槽位之间相互独立，手动存档不会覆盖自动存档，反之亦然。  
- 读档时优先显示手动存档；若手动存档不存在，提示玩家是否读取自动存档。

### 3.2 存档触发规则

| 触发事件 | 写入槽位 | 写入内容 |
|---------|---------|---------|
| 玩家点击主菜单"存档"按钮 | `slot_manual_0` | 全量写入（所有数据块） |
| 运行成功结束（S05 发出 `RunSucceeded`） | `slot_auto` | 全量写入（S05/S03/S04/S10 最新数据） |
| 运行失败结束（S05 发出 `RunFailed`） | `slot_auto` | 部分写入：仅更新 `ObservationProgress` 增量；不更新 `PersistentFlags`/`CanonicalChoices` |
| 自动存档计时器触发（每 30 秒） | `slot_auto` | 部分写入：仅更新 `ObservationProgress` 增量 |
| `CommitSeenNode` 被 S03 调用 | `slot_auto` | 原子追加 `SeenNodeIDs`（单字段即时落盘） |
| 游戏正常退出（玩家点击"退出游戏"） | `slot_auto` + `slot_manual_0` | 全量写入，同时清除 `bRunInProgress` 标记 |

**规则说明：**  
- `ObservationProgress` 在运行中持续更新，无论运行成败均写入。  
- `PersistentFlags`（全局叙事里程碑）和 `CanonicalChoices`（规范选择记录）仅在运行**成功**后写入，体现 Roguelite 的"失败不保存关键进度"原则。  
- `SeenNodeIDs`（已见节点集合）在每次节点激活时**立即落盘**，与运行成败无关，确保叙事阅读进度不因崩溃丢失（S03 EC-07 依赖此保证）。

### 3.3 完整存档数据结构

```cpp
/**
 * UObserverSaveGame
 * 继承自 USaveGame，使用 UE4 原生序列化。
 * 对应 UE4 SaveGame 槽位文件：ObserverSave_[SlotID].sav
 */
UCLASS()
class UObserverSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    // ── 元数据 ─────────────────────────────────────────────────
    /** 存档格式版本号。用于加载时的迁移判断。当前版本 = 1 */
    UPROPERTY(SaveGame)
    int32 SaveVersion = 1;

    /** 存档创建时的 Unix 时间戳（秒）*/
    UPROPERTY(SaveGame)
    int64 CreatedTimestamp = 0;

    /** 最后写入时间戳 */
    UPROPERTY(SaveGame)
    int64 LastSavedTimestamp = 0;

    /** 总游玩时长（秒，累计）*/
    UPROPERTY(SaveGame)
    float TotalPlaytimeSeconds = 0.0f;

    /** 
     * 数据完整性校验和（CRC32）。
     * 写入时对 SaveVersion 之后所有字段计算，写入此字段。
     * 加载时重新计算并与此字段比对；不匹配则触发损坏处理流程。
     */
    UPROPERTY(SaveGame)
    uint32 Checksum = 0;

    // ── 崩溃恢复标记 ──────────────────────────────────────────
    /**
     * 运行进行中标记（S05 EC-03）。
     * 进入运行时由 S05 置为 true 并写盘。
     * 正常退出运行时由 S05 置为 false 并写盘。
     * 启动时若此标记为 true，说明上次会话异常结束，触发崩溃恢复逻辑。
     */
    UPROPERTY(SaveGame)
    bool bRunInProgress = false;

    /** 崩溃恢复时恢复用的运行ID（bRunInProgress=true 时有效）*/
    UPROPERTY(SaveGame)
    FString RecoveryRunID = TEXT("");

    // ── S05 全局进度数据（来自 FProgressSaveData）─────────────
    /** 各角色的章节进度数据 */
    UPROPERTY(SaveGame)
    TMap<FName, FCharacterProgressSaveData> CharacterProgressMap;

    /** 已解锁内容 ID 集合（解锁注册表）*/
    UPROPERTY(SaveGame)
    TArray<FName> UnlockedContentIDs;

    /** 全局叙事里程碑标志（仅运行成功后更新）*/
    UPROPERTY(SaveGame)
    TMap<FName, bool> GlobalNarrativeFlags;

    /** 全局总尝试次数 */
    UPROPERTY(SaveGame)
    int32 GlobalTotalRunsAttempted = 0;

    /** 全局总成功次数 */
    UPROPERTY(SaveGame)
    int32 GlobalTotalRunsSucceeded = 0;

    // ── S03 叙事状态数据 ───────────────────────────────────────
    /** 各角色的叙事持久状态 */
    UPROPERTY(SaveGame)
    TArray<FCharacterStorySaveData> CharacterStoryStates;

    /** 玩家历史选择记录（所有 Run 的完整选择日志）*/
    UPROPERTY(SaveGame)
    TArray<FPlayerChoiceRecord> ChoiceHistory;

    // ── S04 外观配置数据（预留，MVP 留空）─────────────────────
    UPROPERTY(SaveGame)
    FAppearanceConfigSaveData AppearanceConfig;

    // ── S10 评分数据 ──────────────────────────────────────────
    UPROPERTY(SaveGame)
    TMap<FName, uint8> BestRatingsPerChapter; // CharacterID_ChapterIndex -> Rating (0-5)

    UPROPERTY(SaveGame)
    TMap<FName, float> HighScoresPerChapter;  // CharacterID_ChapterIndex -> Score
};

// ─────────────────────────────────────────────────────────────────
// 子结构体定义
// ─────────────────────────────────────────────────────────────────

/** S05 单角色章节进度（对应 FCharacterProgress）*/
USTRUCT()
struct FCharacterProgressSaveData
{
    GENERATED_BODY()

    /** 章节 Index → 成功完成次数 */
    UPROPERTY(SaveGame)
    TMap<int32, int32> CompletionCounts;

    /** 章节 Index → 历史最佳评级（0=未评级，1-5 对应 D/C/B/A/S）*/
    UPROPERTY(SaveGame)
    TMap<int32, uint8> BestRatings;

    /** 章节 Index → 观察进度百分比 (0.0 - 100.0) */
    UPROPERTY(SaveGame)
    TMap<int32, float> ObservationProgress;

    /** 章节 Index → 总尝试次数 */
    UPROPERTY(SaveGame)
    TMap<int32, int32> TotalRunsAttempted;

    /** 章节 Index → 总成功次数 */
    UPROPERTY(SaveGame)
    TMap<int32, int32> TotalRunsSucceeded;

    /** 章节 Index → 章节状态（0=锁定, 1=可用, 2=已完成）*/
    UPROPERTY(SaveGame)
    TMap<int32, uint8> ChapterStates;
};

/** S03 单角色叙事持久状态（对应 FCharacterStoryState）*/
USTRUCT()
struct FCharacterStorySaveData
{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    FString CharacterID;

    /** 各章节状态（LOCKED=0 / AVAILABLE=1 / COMPLETED=2）*/
    UPROPERTY(SaveGame)
    TArray<uint8> ChapterStatuses;

    /** 
     * 已见节点 ID 集合（始终持久化，运行成败无关）。
     * 通过 CommitSeenNode() 接口原子追加写盘。
     */
    UPROPERTY(SaveGame)
    TArray<FString> SeenNodeIDs;

    /** 
     * 规范选择记录：ChoiceNodeID → 最后一次成功 Run 中的 SelectedOptionID。
     * 仅在 RunSucceeded 后更新。
     */
    UPROPERTY(SaveGame)
    TMap<FString, FString> CanonicalChoices;

    /** 已解锁结局 ID 列表 */
    UPROPERTY(SaveGame)
    TArray<FString> UnlockedEndings;

    /** 角色专属叙事标志（Key=FlagID, Value=int32 值）*/
    UPROPERTY(SaveGame)
    TMap<FString, int32> NarrativeFlags;
};

/** 玩家单次选择记录（历史日志，只追加不修改）*/
USTRUCT()
struct FPlayerChoiceRecord
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FString RunID;
    UPROPERTY(SaveGame) FString CharacterID;
    UPROPERTY(SaveGame) int32   Chapter = 0;
    UPROPERTY(SaveGame) FString ChoiceNodeID;
    UPROPERTY(SaveGame) FString SelectedOptionID;
    UPROPERTY(SaveGame) bool    bRunSucceeded = false;
    UPROPERTY(SaveGame) int64   TimestampUnix = 0;
};

/** S04 外观配置（MVP 预留空结构，后续填充）*/
USTRUCT()
struct FAppearanceConfigSaveData
{
    GENERATED_BODY()
    // MVP: 留空。后续迭代加入服装、滤镜等字段。
};
```

### 3.4 公开接口（SaveSystem API）

```cpp
/**
 * USaveSystemSubsystem
 * 实现为 UGameInstanceSubsystem，随 GameInstance 生命周期存在，跨关卡持久。
 */
UCLASS()
class USaveSystemSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // ── 核心读写 ──────────────────────────────────────────────
    
    /** 异步全量保存到指定槽位（完成后调用 Callback）*/
    void SaveToSlot(const FString& SlotID, FOnSaveComplete Callback);

    /** 异步从指定槽位加载（完成后调用 Callback，出参为 UObserverSaveGame*）*/
    void LoadFromSlot(const FString& SlotID, FOnLoadComplete Callback);

    /** 同步检查槽位文件是否存在 */
    bool SlotExists(const FString& SlotID) const;

    /** 删除指定槽位文件 */
    void DeleteSlot(const FString& SlotID);

    // ── SeenNode 即时落盘（S03 专用接口）────────────────────
    
    /**
     * 原子追加单个已见节点 ID 至自动存档槽位。
     * 此调用为同步阻塞写入，保证节点进入时数据立即持久化，
     * 不受运行成败影响（S03 EC-07 保证）。
     * 
     * @param CharacterID  所属角色 ID
     * @param NodeID       已激活节点的唯一 ID
     */
    void CommitSeenNode(const FString& CharacterID, const FString& NodeID);

    // ── 崩溃恢复 ─────────────────────────────────────────────
    
    /** 检查上次会话是否为崩溃退出（bRunInProgress == true）*/
    bool WasLastSessionCrash() const;

    /** 获取崩溃时的 RunID（用于 S05 恢复）*/
    FString GetCrashRecoveryRunID() const;

    /** 清除崩溃恢复标记（S05 完成恢复后调用）*/
    void ClearCrashFlag();

    // ── 自动存档计时器控制（由 S05 调用）─────────────────────
    
    void StartAutoSaveTimer();   // 进入运行时启动 30s 计时器
    void StopAutoSaveTimer();    // 运行结束时停止计时器

    // ── 版本迁移（内部使用，对外暴露以便测试）────────────────
    
    /** 检查存档版本并执行就地迁移，返回迁移后的对象（失败返回 nullptr）*/
    UObserverSaveGame* MigrateIfNeeded(UObserverSaveGame* RawSave);
};
```

### 3.5 写入流程（全量）

```
[调用方] → SaveToSlot(SlotID, Callback)
    ↓
[S11] 收集各系统数据
    ├── S05.GetProgressDataForSave()  → FProgressSaveData
    ├── S03.GetNarrativeStateForSave() → TArray<FCharacterStorySaveData>
    ├── S04.GetAppearanceDataForSave() → FAppearanceConfigSaveData
    └── S10.GetRatingDataForSave()    → TMap<FName, uint8> / TMap<FName, float>
    ↓
[S11] 填充 UObserverSaveGame 各字段
    ↓
[S11] 更新元数据（LastSavedTimestamp, TotalPlaytimeSeconds）
    ↓
[S11] 计算 Checksum（CRC32，覆盖 SaveVersion 之后所有字段）
    ↓
[UE4] UGameplayStatics::SaveGameToSlot(SaveObject, SlotID, UserIndex=0)
    ↓
[S11] 调用 Callback（成功/失败）
```

### 3.6 读取流程

```
[调用方] → LoadFromSlot(SlotID, Callback)
    ↓
[UE4] UGameplayStatics::LoadGameFromSlot(SlotID, UserIndex=0)
    ↓ 返回 USaveGame* 或 nullptr
    ↓
[S11] nullptr? → 视为"新游戏"，创建空 UObserverSaveGame 并回调
    ↓
[S11] Cast 为 UObserverSaveGame
    ↓
[S11] 验证 Checksum → 不匹配？触发损坏处理（§5 EC-01）
    ↓
[S11] 检查 SaveVersion → 低于当前版本？调用 MigrateIfNeeded（§5 EC-02）
    ↓
[S11] 检查 bRunInProgress → true？通知 S05 执行崩溃恢复（§5 EC-03）
    ↓
[S11] 分发数据至各系统
    ├── S05.RestoreProgressData(ProgressMap)
    ├── S03.RestoreNarrativeState(CharacterStoryStates)
    ├── S04.RestoreAppearanceConfig(AppearanceConfig)
    └── S10.RestoreRatingData(BestRatings, HighScores)
    ↓
[S11] 调用 Callback（成功）
```

### 3.7 CommitSeenNode 原子写入流程

```
[S03 NarrativeManager] ActivateNode(NodeID)
    ↓ 若 NodeID 不在内存 SeenNodeIDs 中
[S03] 调用 SaveSystem->CommitSeenNode(CharacterID, NodeID)
    ↓
[S11] 加载 slot_auto 的最新快照（内存缓存，避免重复磁盘读）
    ↓
[S11] 找到对应 CharacterID 的 FCharacterStorySaveData
    ↓
[S11] 追加 NodeID（如已存在则跳过）
    ↓
[S11] 重新计算 Checksum
    ↓
[UE4] SaveGameToSlot（同步）← 此处为阻塞写入，保证即时落盘
    ↓
[S11] 返回（S03 继续执行节点逻辑）
```

> **性能说明**: `CommitSeenNode` 每次写入会触发完整槽位文件的重写（UE4 SaveGame 不支持字段级追加）。为缓解此问题，S11 在内存中维护一个"脏 SeenNode 队列"，同一帧内的多次 `CommitSeenNode` 调用将被合并为一次磁盘写入（在同帧末尾 Flush）。

---

## 4. Formulas

### 4.1 校验和计算

```
Checksum = CRC32(serialize(SaveData excluding Checksum field))
```

**变量定义：**
- `SaveData`：`UObserverSaveGame` 实例，通过 `FObjectWriter` 序列化为字节数组
- `excluding Checksum field`：计算前将 `Checksum` 字段置零，避免自引用
- `CRC32`：标准 32 位循环冗余校验，UE4 内置 `FCrc::MemCrc32`

**预期值域：** `[0, 4294967295]`（uint32 全范围）  
**示例计算：**
```cpp
// 写入时
uint32 OldChecksum = SaveGame->Checksum;
SaveGame->Checksum = 0;
TArray<uint8> Bytes;
FObjectWriter Writer(SaveGame, Bytes);
SaveGame->Checksum = FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());

// 读取验证时
uint32 StoredChecksum = LoadedSave->Checksum;
LoadedSave->Checksum = 0;
TArray<uint8> Bytes;
FObjectWriter Writer(LoadedSave, Bytes);
uint32 ComputedChecksum = FCrc::MemCrc32(Bytes.GetData(), Bytes.Num());
bool bValid = (StoredChecksum == ComputedChecksum);
```

### 4.2 自动存档计时器

```
NextAutoSaveTime = LastAutoSaveTime + AutoSaveIntervalSeconds
```

**变量定义：**
- `NextAutoSaveTime`：下次触发写盘的游戏时间（秒）
- `LastAutoSaveTime`：上次成功写盘时的游戏时间（秒）
- `AutoSaveIntervalSeconds`：自动存档间隔，可配置，默认 30.0 秒（参见 §7）

**预期值域：** `AutoSaveIntervalSeconds ∈ [10.0, 300.0]`（单位：秒）  
**示例：** 若 `LastAutoSaveTime = 120.0`，`AutoSaveIntervalSeconds = 30.0`，则 `NextAutoSaveTime = 150.0`

**触发条件：** 仅在 `bRunInProgress == true` 时计时器激活；运行未开始或已结束时停止计时。

### 4.3 总游玩时长累计

```
TotalPlaytimeSeconds += (CurrentSessionEndTime - CurrentSessionStartTime)
```

**变量定义：**
- `TotalPlaytimeSeconds`：存档中记录的累计游玩时长（秒，浮点）
- `CurrentSessionStartTime`：本次会话启动时由 `FPlatformTime::Seconds()` 记录
- `CurrentSessionEndTime`：退出游戏或写入存档时的时间戳

**预期值域：** `[0.0, +∞)`；超过 999,999 小时时显示为 "999,999h+"  
**示例：** 第一次游玩 1,800 秒（30 分钟），第二次游玩 3,600 秒（1 小时），`TotalPlaytimeSeconds = 5,400`

### 4.4 版本迁移判断

```
bNeedsMigration = (LoadedSaveVersion < CurrentSaveVersion)
bIncompatible   = (LoadedSaveVersion > CurrentSaveVersion)
```

**变量定义：**
- `LoadedSaveVersion`：存档文件中读取的 `SaveVersion` 字段值
- `CurrentSaveVersion`：代码中硬编码的当前版本号（初始值 = 1）

**预期值域：** 整数，`[1, CurrentSaveVersion]`  
**迁移逻辑（版本 1 → 2 示例）：**
```cpp
if (LoadedSave->SaveVersion == 1)
{
    // 版本 2 新增字段: HighScoresPerChapter
    // 迁移: 对所有已有 BestRating 的章节，用 BestRating * 1000.0f 填充 HighScore
    for (auto& Pair : LoadedSave->BestRatingsPerChapter)
    {
        LoadedSave->HighScoresPerChapter.Add(Pair.Key, Pair.Value * 1000.0f);
    }
    LoadedSave->SaveVersion = 2;
}
```

---

## 5. Edge Cases

### EC-01 — 存档文件损坏（校验和不匹配）

**检测条件**: 加载时 `ComputedChecksum ≠ StoredChecksum`  
**处理流程**:
1. S11 向 S05/S03/S04/S10 发出 `OnSaveCorrupted` 事件，各系统初始化为空/默认状态
2. 显示一次性告警 UI 弹窗（阻塞，玩家必须确认）：
   > "存档数据已损坏，无法读取。游戏将从初始状态开始，您的历史进度无法恢复。"
3. 损坏的槽位文件重命名为 `[SlotID]_corrupted_[timestamp].sav`（保留，不删除）
4. 不崩溃，不抛出异常；游戏进入"新游戏"状态
5. **SeenNodeIDs 特别处理**：清空所有角色的 `SeenNodeIDs`（玩家将再次看到所有节点内容，而非跳过）；在游戏内通过关卡重提示语"上次的记录似乎丢失了……"在叙事层做软着陆

**不处理的情况**: 单一字段逻辑错误（如 `BestRating > 5`），仅记录 Warning 日志后裁剪至合法范围，不视为损坏

---

### EC-02 — 存档版本高于当前代码版本（降版本）

**检测条件**: `LoadedSaveVersion > CurrentSaveVersion`（玩家用新版存档在旧版游戏中读取）  
**处理流程**:
1. 显示告警弹窗：
   > "存档版本（V[LoadedSaveVersion]）高于当前游戏版本（V[CurrentSaveVersion]），无法读取。请更新游戏。"
2. 不尝试加载；以新游戏状态进入，但**不覆盖或删除**该槽位文件
3. 禁用写入该槽位（防止用新版数据覆盖高版本存档）

---

### EC-03 — 存档版本低于当前代码版本（需迁移）

**检测条件**: `LoadedSaveVersion < CurrentSaveVersion`  
**处理流程**:
1. 调用 `MigrateIfNeeded()`，按版本号逐步迁移（v1→v2→v3…）
2. 迁移成功：继续正常加载流程，写入存档时使用新版本号
3. 迁移失败（迁移代码异常）：降级为 EC-01 损坏处理流程，记录 Error 日志含详细迁移步骤信息

---

### EC-04 — 崩溃/强制退出恢复（bRunInProgress == true）

**检测条件**: 加载存档时 `bRunInProgress == true`  
**处理流程**:
1. S11 通知 S05："检测到上次运行未正常结束，RunID = [RecoveryRunID]"
2. S05 依据 `RecoveryRunID` 恢复运行中间状态（`ObservationProgress` 使用自动存档最新值）
3. 显示提示（非阻塞 Toast，3 秒后自动消失）：
   > "检测到上次游戏异常退出，已恢复至最近一次自动存档。"
4. 恢复完成后，S05 调用 `SaveSystem->ClearCrashFlag()` 清除标记
5. 若恢复过程中发现 `RecoveryRunID` 指向的运行数据不存在：视为运行数据丢失，按正常运行失败处理（不给予成功奖励）

---

### EC-05 — 存档写入失败（磁盘满/权限不足）

**检测条件**: `UGameplayStatics::SaveGameToSlot()` 返回 `false`  
**处理流程**:
1. 显示可重试告警弹窗：
   > "存档失败！磁盘空间不足或权限受限，请释放空间后重试。[重试] [跳过]"
2. 选择"重试"：延迟 2 秒后重新执行写入，最多重试 3 次
3. 3 次重试均失败：写入失败日志（Error 级别），不崩溃，游戏继续运行（当前会话内存数据有效）
4. `CommitSeenNode` 写入失败时：将节点 ID 加入"待落盘队列"，下次成功写入时一并提交

---

### EC-06 — 两个槽位同时写入冲突

**场景**: 自动存档计时器触发的同时，玩家触发手动存档（极罕见竞态）  
**处理规则**:
- S11 维护单一写入队列（FIFO），同一时刻只有一个异步写入任务执行
- 若队列中已有 `slot_auto` 写入任务，新来的 `slot_manual_0` 写入请求追加至队列末尾
- 不丢弃任何写入请求；通知 UI 在写入完成前显示"正在存档…"状态

---

### EC-07 — SeenNodeIDs 落盘时存档文件不存在

**场景**: 首次进入游戏，slot_auto 文件尚未被创建，S03 尝试调用 `CommitSeenNode`  
**处理规则**: S11 检测到槽位不存在时，先创建一个空的 `UObserverSaveGame`（默认值），追加 SeenNode 后完整写入。不跳过、不抛出异常。

---

### EC-08 — 同一 Run 内 SeenNodeIDs 重复提交

**场景**: S03 对同一 `NodeID` 多次调用 `CommitSeenNode`（如叙事分支循环）  
**处理规则**: S11 在内存缓存中检查 `SeenNodeIDs` 是否已含该 ID，若已含则跳过磁盘写入，直接返回成功。

---

## 6. Dependencies

### 6.1 上游依赖（存档数据提供方）

| 系统 | 接口 | 提供数据 | 依赖说明 |
|------|------|---------|---------|
| S05 运行循环管理 | `GetProgressDataForSave()` / `RestoreProgressData()` | `FCharacterProgressSaveData[]`、`GlobalNarrativeFlags`、`UnlockRegistry`、全局统计 | S05 文档中注明：S11 是其唯一的 I/O 层；S05 EC-02/EC-03 的损坏/崩溃处理依赖 S11 的对应事件回调 |
| S03 分支叙事系统 | `GetNarrativeStateForSave()` / `RestoreNarrativeState()` / `CommitSeenNode()` | `FCharacterStorySaveData[]`、`FPlayerChoiceRecord[]` | S03 文档中注明：`CommitSeenNode` 为 S11 必须实现的原子接口；S03 EC-07 的损坏降级依赖 S11 的 `OnSaveCorrupted` 事件 |
| S04 外观配置系统 | `GetAppearanceDataForSave()` / `RestoreAppearanceConfig()` | `FAppearanceConfigSaveData` | MVP 阶段为空结构预留；S04 文档需注明其配置通过 S11 持久化 |
| S10 评分与评价系统 | `GetRatingDataForSave()` / `RestoreRatingData()` | `BestRatingsPerChapter`、`HighScoresPerChapter` | S10 文档需注明：最佳评分/高分记录的持久化依赖 S11 |

### 6.2 下游依赖（存档数据消费方）

S11 不依赖任何运行时游戏系统（无循环依赖）。S11 的输出为上述四个系统在会话开始时通过加载接口接收数据。

### 6.3 引擎/平台依赖

| 依赖 | 版本 | 用途 |
|------|------|------|
| `UGameplayStatics::SaveGameToSlot` | UE4.26.2 内置 | 底层序列化与文件写入 |
| `UGameplayStatics::LoadGameFromSlot` | UE4.26.2 内置 | 底层文件读取与反序列化 |
| `UGameInstanceSubsystem` | UE4.26.2 内置 | 跨关卡持久的子系统基类 |
| `FCrc::MemCrc32` | UE4.26.2 内置 | 校验和计算 |
| `FPlatformTime::Seconds()` | UE4.26.2 内置 | 时间戳与游玩时长计算 |

**平台存储路径（由 UE4 SaveGame 系统自动处理）：**
- PC（Windows）: `%LOCALAPPDATA%/[ProjectName]/Saved/SaveGames/`
- macOS: `~/Library/Application Support/[ProjectName]/Saved/SaveGames/`
- iOS: App 沙盒内，UE4 自动映射至 iCloud Backup 目录
- Android: 内部存储 `data/[PackageName]/files/`

---

## 7. Tuning Knobs

| 参数名 | 默认值 | 安全范围 | 影响的游戏体验 |
|--------|--------|---------|-------------|
| `AutoSaveIntervalSeconds` | `30.0` | `[10.0, 300.0]` 秒 | 值越小：崩溃时损失的观察进度越少，但 I/O 频率提高，低端机器可能出现轻微卡顿；值越大：玩家面临更大的进度损失风险 |
| `MaxManualSlots` | `1`（MVP） | `[1, 3]` | 手动存档槽位数量；增加槽位提升玩家安全感，但增加 UI 复杂度 |
| `MaxRetryCount` | `3` | `[1, 10]` | 存档失败时的最大重试次数；过低导致偶发 I/O 失败丢失存档，过高导致 UI 阻塞时间过长 |
| `RetryDelaySeconds` | `2.0` | `[0.5, 10.0]` 秒 | 重试间隔；值越小重试越激进，适合磁盘抖动场景；值越大对持续性 I/O 错误更友好 |
| `SeenNodeFlushDelayFrames` | `1` | `[0, 3]` 帧 | `CommitSeenNode` 合并写盘的延迟帧数；0 = 每次立即写（最安全），1-3 = 同帧合并（减少 I/O 次数） |
| `CorruptSlotRetainDays` | `30` | `[0, 365]` 天 | 损坏存档文件的保留天数（0=立即删除，365=永久保留）；用于支持人工恢复或调试 |
| `CurrentSaveVersion` | `1` | 只增不减，整数 | 存档格式版本号；每次引入不兼容的字段变更时递增 |

---

## 8. Acceptance Criteria

以下所有验收标准均可由 QA 测试人员独立验证，结论为明确的通过/失败。

### AC-01 手动存档与读档（核心路径）
**步骤**: 
1. 新游戏开始，完成一个章节并获得 A 级评分
2. 点击主菜单"存档"按钮
3. 完全退出游戏进程
4. 重新启动游戏，点击"读档"
  
**预期**: 读档后，S05 报告该章节 `BestRating = A (4)`，`CompletionCounts[该章节] = 1`，与存档前完全一致  
**失败条件**: 任一字段值与存档前不符，或读档过程中出现错误弹窗

---

### AC-02 自动存档触发频率
**步骤**: 
1. 进入运行，开始观察任务
2. 等待 35 秒（超过 30 秒间隔）
3. 使用 UE4 编辑器日志或调试菜单，确认 `slot_auto` 文件的最后修改时间
  
**预期**: `slot_auto` 文件的最后修改时间戳距上一次修改 ≤ 32 秒（含 2 秒容差）  
**失败条件**: 文件未更新，或更新间隔超过 32 秒

---

### AC-03 SeenNodeIDs 即时落盘保证
**步骤**:
1. 进入包含叙事节点的关卡，触发任意对话节点（如 NPC 对话片段）
2. 在对话动画播放期间（节点已激活但未结束）强制终止游戏进程（任务管理器结束进程）
3. 重新启动游戏，读取自动存档
  
**预期**: 被强制终止前已激活的节点 ID 出现在 `SeenNodeIDs` 列表中，再次进入同一节点时触发"已看过"跳过逻辑  
**失败条件**: 该节点 ID 不在 `SeenNodeIDs` 中，玩家需再次完整观看

---

### AC-04 崩溃恢复提示与进度恢复
**步骤**:
1. 进入运行，观察进度推进至 50%
2. 等待自动存档触发（30 秒）
3. 强制终止游戏进程
4. 重新启动游戏
  
**预期**: 
- 游戏启动后显示"检测到上次游戏异常退出，已恢复至最近一次自动存档"提示（Toast，3 秒消失）
- S05 恢复的 `ObservationProgress` ≥ 50%（即自动存档时刻的值，误差 ≤ 1%）
  
**失败条件**: 无提示显示，或进度被重置为 0，或提示为错误阻塞弹窗（不应阻塞）

---

### AC-05 存档损坏检测与降级
**步骤**:
1. 完成若干章节，手动存档
2. 使用十六进制编辑器修改 `slot_manual_0.sav` 文件中间的任意字节
3. 启动游戏并读档
  
**预期**:
- 显示阻塞告警弹窗，内容含"存档数据已损坏"字样
- 玩家确认后，游戏以新游戏状态进入（所有进度归零）
- 损坏文件被重命名为 `slot_manual_0_corrupted_[timestamp].sav`，原始文件不再存在
- 游戏不崩溃
  
**失败条件**: 未显示告警弹窗，或游戏崩溃，或损坏文件被静默删除

---

### AC-06 PersistentFlags 仅在运行成功后更新
**步骤**:
1. 读取存档，记录某个 `GlobalNarrativeFlag`（如 `Unlocked_CharacterB`）的当前值（`false`）
2. 进入一次运行，触发会修改该 Flag 的叙事节点
3. 故意使运行失败（被目标发现）
4. 退出至主菜单，检查存档中该 Flag 的值
  
**预期**: 该 `GlobalNarrativeFlag` 仍为 `false`（运行失败，Flag 未持久化）  
**失败条件**: `GlobalNarrativeFlag` 变为 `true`（不应在运行失败时更新）

---

### AC-07 版本迁移兼容性（当代码升级至 SaveVersion=2 时）
**步骤**:
1. 使用 SaveVersion=1 的游戏存档文件
2. 将游戏升级至 SaveVersion=2（已实现 v1→v2 迁移代码）
3. 读取旧存档
  
**预期**:
- 读档成功，无错误弹窗
- 迁移后的 `HighScoresPerChapter` 字段已按公式（`BestRating * 1000.0f`）填充
- 写入后存档文件的 `SaveVersion` 字段变为 `2`
  
**失败条件**: 读档失败、弹出损坏告警、或 `HighScoresPerChapter` 为空

---

### AC-08 两槽位独立性
**步骤**:
1. 完成章节 A，触发自动存档
2. 完成章节 B，手动存档
3. 读取自动存档
  
**预期**: 自动存档仅含章节 A 的进度，不包含章节 B 的进度  
**失败条件**: 自动存档被手动存档数据污染，含有章节 B 进度

---

*文档结束。依赖本文档的系统：*  
*- S05 运行循环管理（S05 文档已注明 S11 为其 I/O 层）*  
*- S03 分支叙事系统（S03 文档已注明 CommitSeenNode 接口由 S11 实现）*  
*- S04 外观配置系统（预留依赖）*  
*- S10 评分与评价系统（S10 文档需注明 S11 为其评分持久化层）*
