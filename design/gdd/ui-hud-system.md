# S08 UI/HUD 系统 (UI/HUD System)

**系统编号**: S08  
**版本**: Draft v1.0  
**日期**: 2026-04-29  
**引擎**: Unreal Engine 4.26.2 · C++ + Blueprint · UMG (Unreal Motion Graphics)  
**依赖系统**: S01 潜行跟踪系统、S02 角色 AI 行为系统、S03 分支叙事系统、S05 运行循环管理、S07 输入与相机系统、S10 评分与评价系统

---

## 1. Overview（概述）

UI/HUD 系统负责《观察者协议》所有界面层的呈现与状态管理。系统采用**纯展示架构**（Display-Only Architecture）：所有 Widget 只负责渲染其他系统推送的数据，不持有任何游戏逻辑。界面由一个全局屏幕状态机驱动，在 `LOBBY`、`HUD_ACTIVE`、`DIALOGUE`、`CHOICE`、`RESULT` 五种主屏幕状态之间切换。MVP 范围涵盖四个核心交互层：运行中 HUD（被发现度仪表、目标指示器、追踪状态叠加层）、对话界面、分支选择界面、以及包含任务评分展示的大厅菜单。所有 Widget 通过 UE4 动态多播委托（Dynamic Multicast Delegate）或直接轮询接收上游数据，绝不向下游系统回写游戏状态。

---

## 2. Player Fantasy（玩家幻想）

玩家作为观察者置身于夜晚都市，感受到**信息被精确掌控**的冷静张力：

- **HUD 极简化**：运行中屏幕边界只有一条弧形危险度条和一个方向箭头。玩家感受到"只有必要信息，其余一片寂静"的专注感。
- **信息渐进**：危险度升高时，仪表颜色和脉冲频率逐渐强化，给予无声的压迫感而非刺耳警报。
- **叙事沉浸**：对话出现时文字逐字打印，选项展开如翻阅档案卡片——玩家感到自己是在"阅读情报"而非"点击菜单"。
- **反馈即时**：操作结果（选项确认、任务评分揭示）有 0.1 秒以内的视觉回响，不让玩家产生"到底选上了吗"的迷惑。
- **大厅清晰感**：章节选择界面一眼看出哪些章节已通关、最佳评级是什么、还有多少情报待收集，玩家感受到"我知道自己在哪里，我知道下步去哪"的掌控感。

---

## 3. Detailed Rules（详细规则）

### 3.1 屏幕状态机

系统维护一个全局枚举 `EScreenState`，任何时刻只存在一个活跃状态：

```
LOBBY → HUD_ACTIVE → DIALOGUE ↔ CHOICE → RESULT → LOBBY
                  ↑___________________________|
```

| 状态 | 活跃 Widget 集合 | 触发条件 | 退出条件 |
|---|---|---|---|
| `LOBBY` | LobbyMenuScreen | 进入 LOBBY 宏状态（S05 信号） | 玩家发出 RunStartCommand |
| `HUD_ACTIVE` | DetectionMeterWidget, TargetIndicatorWidget, TrackingStateOverlay | 运行开始（S05 → RUN_ACTIVE） | S03 触发 OnDialogueStart 或 OnChoiceRequired；或运行结束 |
| `DIALOGUE` | HUD_ACTIVE 继续显示 + DialoguePanel | S03 `OnDialogueStart` | S08 回调 `OnDialogueFinished()` 到 S03 |
| `CHOICE` | DialoguePanel 隐藏 + ChoicePanel（运动输入锁定） | S03 `OnChoiceRequired` | 玩家确认选项，S08 回调 `OnChoiceSelected(OptionID)` |
| `RESULT` | MissionResultScreen（全屏） | S05 → RESULT 宏状态 | 玩家点击"继续"或 ResultAutoSkipSeconds 超时 |

**规则**：
- `CHOICE` 状态进入时，S08 向 S07 发送 `SetMovementInputEnabled(false)`。
- `CHOICE` 状态退出时，S08 向 S07 发送 `SetMovementInputEnabled(true)`。
- 任何状态切换必须先隐藏旧状态的根 Widget，再显示新状态的根 Widget，中间帧间隔 ≤ 1 帧（≤ 16.7ms）。
- 如果 S05 在 `DIALOGUE` 状态期间发出 `RUN_END` 信号（异常终止），S08 立即中断对话，强制跳转至 `RESULT`。

---

### 3.2 HUD — 被发现度仪表（DetectionMeterWidget）

**数据源**: S01 `OnDetectionLevelChanged(float DetectionLevel)` —— 每帧广播，取值范围 `[0.0, 1.0]`。

**显示规则**：

| TrackingState | 仪表颜色（线性颜色值） | 脉冲效果 | 额外 UI 元素 |
|---|---|---|---|
| `SAFE` | `#22DD44`（绿） | 无 | 无 |
| `CAUTION` | `#FFCC00`（黄） | 慢脉冲，周期 2.0s，幅度 ±10% 透明度 | 无 |
| `DANGER` | `#FF3300`（红） | 快脉冲，周期 0.5s，幅度 ±20% 透明度 | 无 |
| `LOST` | `#0088FF`（蓝） | 无 | LOSTCountdownWidget 显示 |
| `DETECTED` | `#FF0000` 全屏闪光 | 单次红色全屏叠加层（持续 0.3s，透明度 0→0.6→0，缓入缓出） | "被发现" 字样叠加 0.3s 后消失 |

**仪表填充方式**：
- 仪表为弧形进度条，放置在屏幕左下角，弧长 90°，线宽 6px，背景轨道 `#33333366`（半透明灰）。
- 填充量 = `DetectionLevel × 100%`（如 DetectionLevel=0.75 → 仪表填充 75%）。
- 颜色来源：实时订阅 S01 `OnTrackingStateChanged(ETrackingState)`，切换时使用 0.2s 线性颜色插值（`FLinearColor::LerpUsingHSV`），**不做突变**。

**近危警告**：
- S01 `OnNearDetection()` 触发时（DetectionLevel > 0.8 且上升），仪表叠加一次橙色外发光，持续 1.5s，强度 0→1→0（正弦曲线）。此效果与常规脉冲叠加，不互斥。

---

### 3.3 HUD — 目标指示器（TargetIndicatorWidget）

**数据源**: S02 `FTargetIndicatorData`，S08 以每帧 Tick 轮询（S02 公开一个 `GetTargetIndicatorData()` 函数）。

```cpp
struct FTargetIndicatorData {
    bool bTargetVisible;       // 目标当前是否在玩家视野内
    FVector2D ScreenPosition;  // 目标在屏幕上的位置（已超出边界时为边界点）
    float Distance;            // 米，用于显示距离文字标签
    bool bIsOffScreen;         // 目标是否超出屏幕边界
};
```

**显示规则**：
- `bTargetVisible = true` 且 `bIsOffScreen = false`：在 `ScreenPosition` 处显示一个小型菱形标记（8×8px），颜色 `#FFFFFF80`（半透明白）。不显示距离标签（目标可见则无需提示方向）。
- `bIsOffScreen = true`：在屏幕边缘显示一个三角形箭头指向目标方向，颜色 `#FFFFFF80`，箭头大小 12×16px。不显示距离标签。
- `TrackingState == LOST`：无论 `bTargetVisible` 值如何，**强制显示**屏幕边缘箭头（指向目标最后已知位置方向），颜色改为 `#0088FF`（蓝，与 LOST 状态色一致），并显示距离标签（`FText::Format("{0}m", Distance)`，保留整数）。
- 所有其他状态下 `bTargetVisible = false` 且 `bIsOffScreen = false`（目标不存在）：隐藏整个 TargetIndicatorWidget。

---

### 3.4 HUD — 追踪状态叠加层（TrackingStateOverlay）

**数据源**: S01 `OnTrackingStateChanged(ETrackingState)`。

叠加层是一个全屏半透明图像，覆盖于 HUD 之上、游戏画面之下（Z-Order 中间层）：

| 状态 | 叠加层内容 | 透明度 |
|---|---|---|
| `SAFE` | 无（Visibility = Hidden） | 0% |
| `CAUTION` | 无 | 0% |
| `DANGER` | 屏幕四角红色渐变晕影（Vignette 纹理） | 15% |
| `LOST` | 屏幕四角蓝色渐变晕影 | 10% |
| `DETECTED` | 全屏红色叠加 + "被发现" 文字（见 3.2） | 60%（峰值，0.3s 动画） |

状态切换叠加层时使用 0.2s 线性淡入/淡出，`DETECTED` 状态为例外（即时触发，播放专属单次动画序列）。

---

### 3.5 HUD — LOST 倒计时（LOSTCountdownWidget）

**数据源**: S01 进入 `LOST` 状态时广播 `OnLOSTCountdownStarted(float TotalSeconds)` 和每帧的 `OnLOSTCountdownTick(float RemainingSeconds)`。

- Widget 显示于屏幕中央上方，格式：`"目标失踪 XX.X 秒"` （RemainingSeconds 保留一位小数）。
- 字体颜色随剩余时间变化：
  - RemainingSeconds > `T_lost_grace × 0.5`：`#0088FF`（蓝）
  - RemainingSeconds ≤ `T_lost_grace × 0.5`：颜色每 0.5s 在蓝/白之间闪烁
  - RemainingSeconds ≤ 5.0：颜色改为 `#FF6600`（橙），停止闪烁，字号放大 120%。
- LOST 倒计时结束前找回目标（S01 回到非 LOST 状态）：Widget 以 0.5s 淡出动画消失。
- 倒计时归零（RunFail）：S05 触发 RUN_END，S08 跳转 RESULT。

---

### 3.6 对话界面（DialoguePanel）

**数据源**: S03 `OnDialogueStart(FDialogueLineArray Lines)`，每帧无需轮询。

```cpp
struct FDialogueLine {
    FName LineID;
    FString SpeakerID;    // "NARRATOR" 或角色 ID（如 "TARGET_01"）
    FText DisplayText;
    float Duration;       // -1 = 等待玩家确认；>0 = 自动推进秒数
    FName VoiceLineID;    // 保留字段，MVP 阶段为空
};
```

**显示规则**：
- DialoguePanel 覆盖屏幕下方 25% 区域，背景 `#00000099`（半透明黑）。
- **说话人标签**：`SpeakerID == "NARRATOR"` 时，标签显示 `"旁白"`，颜色 `#AAAAAA`；否则显示角色显示名（通过 `CharacterID → DisplayName` 查表，表来自 S05 `FCharacterLobbyEntry.CharacterDisplayName`），颜色 `#FFFFFF`。
- **文字打字机效果**：每帧推进 `TypewriterCharsPerSecond` 个字符显示，字符以滑入方式（从右 4px 偏移淡入）逐一出现。
- **Duration = -1**：打字机完成后，屏幕右下角显示 `▼` 闪烁图标（周期 1.0s），等待玩家按 `确认键`（默认 Enter / 手柄 A 键）推进至下一条。
- **Duration > 0**：打字机完成后，自动在 `Duration` 秒后推进下一条。玩家也可提前按 `确认键` 跳过等待。
- **提前跳过打字机**：若打字机动画未完成时玩家按 `确认键`，**立即显示完整文字**（不推进至下一条，下次按才推进）。
- **最后一条显示完毕**：S08 回调 `OnDialogueFinished()`（发送至 S03），然后切换回 `HUD_ACTIVE` 状态，DialoguePanel 以 0.3s 淡出。

---

### 3.7 选择界面（ChoicePanel）

**数据源**: S03 `OnChoiceRequired(TArray<FChoiceOption> Options)`。

```cpp
struct FChoiceOption {
    FName OptionID;
    FText OptionText;
    TArray<FName> RequiredFlags;   // 需满足的叙事标记
    TArray<FName> FlagsOnSelect;   // 选择后设置的标记
    FName NextNodeID;
    bool bIsHiddenUntilFlag;       // true=未满足时完全隐藏；false=灰显
    FText LockedHintText;          // 灰显状态下的提示文字
};
```

**显示规则**：
- ChoicePanel 覆盖屏幕下方 40% 区域（替换 DialoguePanel），背景同 DialoguePanel。
- 每个选项占一行，选项间距 12px，最大显示 4 个选项（MVP 上限）。
- **选项状态**：
  - `bIsHiddenUntilFlag = true` 且 RequiredFlags 未全满足 → **完全不渲染该行**。
  - `bIsHiddenUntilFlag = false` 且 RequiredFlags 未全满足 → 渲染但颜色 `#888888`，文字末尾追加 `LockedHintText`（颜色 `#555555`，斜体），**不可选**。
  - RequiredFlags 全满足 → 颜色 `#FFFFFF`，**可选**。
- **键盘/手柄导航**：上下方向键在可选选项间移动焦点（跳过不可选项），Enter / A 键确认。
- **焦点高亮**：焦点选项文字加粗，背景 `#FFFFFF15`（轻微白色背景）。
- **鼠标支持**：鼠标悬停触发焦点高亮，点击可选选项触发确认。
- **确认后**：ChoicePanel 立即隐藏，S08 回调 `OnChoiceSelected(SelectedOptionID)` 至 S03，然后切换回 `HUD_ACTIVE`（S07 运动输入恢复）。
- **选项数量为 0**：S03 不应发送空 ChoiceData，若发生此情况，S08 立即回调 `OnChoiceSelected(NAME_None)`（防止 UI 卡死）并记录警告日志。

---

### 3.8 任务评分界面（MissionResultScreen）

**数据源**: S05 进入 `RESULT` 宏状态时推送 `FMissionResultData`；S10 `OnRatingCalculated(ERatingGrade, FScoreBreakdown)` 在运行结束时广播，S05 收集后封装进 `FMissionResultData`。

```cpp
enum class ERatingGrade : uint8 { C, B, A, S };

struct FScoreBreakdown {
    int32 BaseScore;
    int32 DetectionPenalty;   // 负值
    int32 TimeBonus;
    int32 IntelBonus;
    int32 FinalScore;
    ERatingGrade Grade;
};

struct FMissionResultData {
    ERatingGrade Grade;
    FScoreBreakdown ScoreBreakdown;
    TArray<FUnlockData> UnlockedItems;  // 按顺序逐一展示
    bool bIsNewBestRating;
    FName CharacterID;
    int32 ChapterIndex;
};
```

**显示规则**：
- 全屏黑色背景淡入（0.5s），然后：
  1. **评级字母显示**（居中）：S → 金色 `#FFD700` + 光效；A → 蓝白色 `#88CCFF`；B → 绿色 `#44BB44`；C → 灰色 `#AAAAAA`。字母从 0 缩放至 100%，弹性缓出，动画时长 0.4s。
  2. **"最佳纪录" 标记**：若 `bIsNewBestRating = true`，字母旁出现金色 `★ 新纪录` 标签，淡入 0.2s。
  3. **分数明细展开**（字母动画完成后 0.3s）：逐行从上至下淡入，每行间隔 0.1s：
     - 基础分：`+{BaseScore}`（白色）
     - 被发现惩罚：`{DetectionPenalty}`（红色，若为 0 则隐藏该行）
     - 时间奖励：`+{TimeBonus}`（绿色，若为 0 则隐藏该行）
     - 情报奖励：`+{IntelBonus}`（蓝色，若为 0 则隐藏该行）
     - 合计：`= {FinalScore}`（白色，字号 120%）
  4. **解锁通知逐一展示**（分数明细完成后，S08 发送 `OnResultScreenReady` 至 S05）：
     - S05 每隔 `UnlockNotificationGapSeconds`（默认 1.5s）推送一条 `FUnlockData`。
     - 每条以卡片形式从屏幕右侧滑入（位移 120px → 0，0.3s 缓出），显示解锁内容名称与图标。
     - 所有解锁展示完成后，"继续"按钮淡入（0.3s）。
  5. **"继续"按钮**：玩家按确认键或 `ResultAutoSkipSeconds` 倒计时归零后，S08 回调 `OnResultDismissed()` 至 S05，MissionResultScreen 淡出（0.5s），切换至 `LOBBY`。
  
- **AutoSkip 倒计时**：继续按钮右侧显示细进度条（满 → 空，时长 = `ResultAutoSkipSeconds`），仅在所有解锁通知展示完毕后开始倒计。

---

### 3.9 大厅菜单（LobbyMenuScreen）

**数据源**: S05 每次进入 `LOBBY` 宏状态时推送 `FLobbyMenuData`（全量刷新）。

```cpp
struct FLobbyMenuData {
    TArray<FCharacterLobbyEntry> AvailableCharacters;
};
struct FCharacterLobbyEntry {
    FName CharacterID;
    FText CharacterDisplayName;
    UTexture2D* CharacterPortrait;
    TArray<FChapterLobbyEntry> Chapters;
};
struct FChapterLobbyEntry {
    int32 ChapterIndex;
    FText ChapterTitle;
    EChapterState ChapterState;    // Locked / Available / Completed / Mastered
    ERatingGrade BestRating;       // C/B/A/S/None
    float ObservationProgress;     // [0.0, 100.0]
    int32 CompletionCount;
    bool bIntelBonusReady;         // ObservationProgress >= 100.0
};
```

**布局与规则**：
- 左侧 30%：角色列表。每个角色占一行，显示 `CharacterPortrait`（64×64px 圆形裁剪）+ `CharacterDisplayName`。MVP 阶段只有 1 个角色，但布局需支持多角色。
- 右侧 70%：选中角色的章节卡片列表，纵向排布。
- **章节卡片内容**（每张卡片高 80px）：
  - `ChapterTitle`（左，字号 100%）
  - `BestRating` 字母（右上，颜色同评分界面）；若 `BestRating == None` → 显示 `--`
  - ObservationProgress 进度条（卡片底部，宽度 = 卡片宽度，高 4px，颜色 `#2288FF`，背景 `#222222`）
  - `CompletionCount` 小字（左下，格式：`已通关 {N} 次`，`#AAAAAA`）
  - `bIntelBonusReady = true` → 进度条旁显示金色闪烁星形图标 `★`（情报奖励就绪标志）
- **章节状态视觉**：
  - `Locked`：卡片半透明（60% 透明度），标题颜色 `#666666`，显示 `🔒` 图标，不可点击。
  - `Available`：正常颜色，无特殊标记，可点击。
  - `Completed`：标题颜色 `#FFFFFF`，右下显示绿色 `✓`。
  - `Mastered`：标题颜色 `#FFD700`（金），右下显示金色 `✓✓`。
- **章节选择确认**：焦点在某章节卡片时按确认键，S08 发送 `RunStartCommand(CharacterID, ChapterIndex)` 至 S05，屏幕淡出切换至 `HUD_ACTIVE`。
- **焦点导航**：左右方向键在角色列表与章节列表之间切换焦点区域；上下方向键在各自列表内移动。

---

### 3.10 Z-Order（层级顺序）

从下至上（数字越小越靠后）：

| Z层 | Widget | 说明 |
|---|---|---|
| 0 | 游戏画面（Viewport） | 引擎原始渲染输出 |
| 10 | TrackingStateOverlay | 全屏叠加晕影/红光 |
| 20 | DetectionMeterWidget | 弧形仪表 |
| 20 | TargetIndicatorWidget | 方向箭头 |
| 20 | LOSTCountdownWidget | 倒计时文字 |
| 30 | DialoguePanel | 对话文字层 |
| 30 | ChoicePanel | 选项层 |
| 40 | MissionResultScreen | 全屏结算界面 |
| 40 | LobbyMenuScreen | 全屏大厅界面 |
| 50 | DetectedFlashOverlay | DETECTED 红色全屏闪（最顶层） |

---

## 4. Formulas（公式）

### 4.1 仪表填充百分比

```
MeterFill(%) = DetectionLevel × 100
```

- `DetectionLevel`：`float`，范围 `[0.0, 1.0]`，来自 S01 每帧广播
- `MeterFill`：UMG ProgressBar 的 `Percent` 属性，范围 `[0.0, 1.0]`（同 `DetectionLevel`，直接赋值）
- 示例：`DetectionLevel = 0.65` → 仪表填充 65%

### 4.2 打字机推进速度

```
CharsThisFrame = TypewriterCharsPerSecond × DeltaTime
```

- `TypewriterCharsPerSecond`：可调参数，默认 `30`（字/秒），范围 `[10, 100]`
- `DeltaTime`：本帧时长（秒）
- `CharsThisFrame`：本帧新增渲染的字符数（向下取整，累积余量到下帧）
- 示例：60fps（DeltaTime ≈ 0.0167s），TypewriterCharsPerSecond = 30 → 每帧推进 0.5 字符（2 帧推进 1 字符）

### 4.3 LOST 倒计时颜色阈值

```
BlinkThreshold = T_lost_grace × 0.5
UrgentThreshold = 5.0（固定，秒）
```

- `T_lost_grace`：S01 可调参数，默认 `30.0s`，范围 `[10.0, 60.0]`（见 S01 GDD Tuning Knobs）
- `BlinkThreshold`（默认 15.0s）：蓝 → 蓝/白闪烁切换点
- `UrgentThreshold`（固定 5.0s）：橙色高亮 + 字号放大触发点
- 示例：T_lost_grace = 30s，RemainingSeconds = 12s → 12 < 15 → 触发蓝/白闪烁

### 4.4 AutoSkip 进度条更新

```
AutoSkipProgress = 1.0 - (ElapsedSinceReady / ResultAutoSkipSeconds)
```

- `ElapsedSinceReady`：从所有解锁通知展示完成后开始计时的秒数
- `ResultAutoSkipSeconds`：可调参数，默认 `5.0s`，范围 `[3.0, 15.0]`
- `AutoSkipProgress`：UMG ProgressBar Percent，`1.0`（满）→ `0.0`（空，触发跳转）
- 示例：ResultAutoSkipSeconds = 5.0，ElapsedSinceReady = 2.0s → AutoSkipProgress = 0.6

### 4.5 解锁通知展示间隔

```
NextUnlockDisplayTime = PreviousUnlockDisplayTime + UnlockNotificationGapSeconds
```

- `UnlockNotificationGapSeconds`：S05 可调参数，默认 `1.5s`，范围 `[0.5, 3.0]`
- S08 仅负责渲染 S05 推送的每条 `FUnlockData`，时间间隔控制由 S05 持有
- 示例：3 条解锁项目，间隔 1.5s → 全部展示耗时 = 0 + 1.5 + 1.5 = 3.0s

---

## 5. Edge Cases（边界情况）

### EC-01：运行中触发对话，HUD 持续显示

**情况**：S03 在 `HUD_ACTIVE` 状态下广播 `OnDialogueStart`。  
**行为**：切换至 `DIALOGUE` 状态。HUD 元素（DetectionMeter、TargetIndicator、TrackingStateOverlay）**继续渲染**，不隐藏。DialoguePanel 叠加在 HUD 之上（Z-Order 30 vs 20）。  
**原因**：玩家仍处于追踪活动中，危险度信息需要持续可见。

### EC-02：对话期间追踪状态变为 DETECTED

**情况**：玩家在 `DIALOGUE` 状态期间被发现（S01 推送 `DETECTED`）。  
**行为**：DetectedFlashOverlay（Z-Order 50，最顶层）立即触发红色闪光动画，覆盖对话面板。"被发现" 文字显示 0.3s。动画结束后，S05 进入 `RUN_END`，S08 强制中断对话，跳转 `RESULT`。`OnDialogueFinished()` **不回调**（运行已终止）。  
**原因**：DETECTED 是终局状态，不应被对话 UI 遮挡或推迟。

### EC-03：ChoiceData 包含 0 个可见选项

**情况**：S03 推送的 `TArray<FChoiceOption>` 中，所有选项都因 `bIsHiddenUntilFlag=true` 且未满足 RequiredFlags 而被隐藏。  
**行为**：ChoicePanel 显示空白，立即回调 `OnChoiceSelected(NAME_None)` 至 S03，并在 `UE_LOG(LogUI, Warning, ...)` 记录警告。运动输入恢复，切换回 `HUD_ACTIVE`。  
**原因**：防止玩家被锁定在无法操作的 UI 中。S03 设计应避免此情况，但 S08 需做防御性处理。

### EC-04：ResultAutoSkipSeconds 期间玩家无操作但接收到新解锁

**情况**：AutoSkip 倒计时进行中，S05 意外推送了额外的 `FUnlockData`。  
**行为**：重置 AutoSkip 倒计时至 `ResultAutoSkipSeconds`（从头计时），先展示新解锁通知，再恢复倒计时。  
**原因**：保证玩家能看到所有解锁内容，不因 AutoSkip 错过信息。

### EC-05：LOST 倒计时结束后玩家同帧恢复目标

**情况**：同一帧内，S01 广播了 `RemainingSeconds ≤ 0`（倒计时归零）且 `OnTrackingStateChanged` 从 LOST 变为 SAFE（玩家在最后一帧找到目标）。  
**行为**：以 `OnTrackingStateChanged` 事件为优先。若状态已切换为非 LOST，则忽略倒计时归零，LOSTCountdownWidget 淡出，**不触发** RESULT。  
**原因**：顺序规则：状态变更优先于倒计时到期。

### EC-06：S05 在 `RESULT` 状态下未推送任何解锁通知

**情况**：本次运行无任何新解锁，`UnlockedItems` 为空数组。  
**行为**：S08 在分数明细展示完毕后立即发送 `OnResultScreenReady`（无需等待解锁通知），然后直接显示"继续"按钮并启动 AutoSkip 倒计时。  
**原因**：空解锁队列不应导致 UI 停滞。

### EC-07：玩家在打字机动画未完成时连续快按确认

**情况**：玩家在 `DIALOGUE` 状态下多次快速按确认键。  
**行为**：第 1 次按键：立即跳过打字机（显示完整文字），不推进对话。第 2 次及之后：每次推进一条。输入缓冲忽略多余按键（单次按键 debounce，间隔 `InputDebounceDurationMs`，默认 150ms）。  
**原因**：防止玩家因手速过快跳过多条对话文字。

### EC-08：LobbyMenuData 中 AvailableCharacters 为空

**情况**：S05 推送的 `FLobbyMenuData.AvailableCharacters` 为空（初始化异常）。  
**行为**：LobbyMenuScreen 显示 `"正在加载角色数据..."` 占位文字，禁用所有交互。S08 设置 `bLobbyDataPending = true`，每 0.5s 重新向 S05 请求一次数据，最多重试 3 次。3 次失败后显示 `"数据加载失败，请重启游戏"`。  
**原因**：S05 数据异常不应导致玩家卡在空白大厅。

### EC-09：切换语言/字体时对话面板文字溢出

**情况**：不同语言版本的 `DisplayText` 长度差异导致 DialoguePanel 文字超出显示区域。  
**行为**：DialoguePanel 文字框使用 `AutoWrapText = true`，最大行数 5 行；若超出 5 行，字号自动缩小至最小值 `MinDialogueFontSize`（默认 12px）后截断并添加 `...`。  
**原因**：MVP 阶段仅支持中文，但需为后续本地化预留防溢出保障。

---

## 6. Dependencies（依赖关系）

### 6.1 S08 依赖其他系统（Input Dependencies）

| 上游系统 | 提供给 S08 的数据/事件 | 通信方式 | 频率 |
|---|---|---|---|
| **S01 潜行跟踪系统** | `OnDetectionLevelChanged(float)` | Multicast Delegate | 每帧 |
| **S01 潜行跟踪系统** | `OnTrackingStateChanged(ETrackingState)` | Multicast Delegate | 状态变更时 |
| **S01 潜行跟踪系统** | `OnNearDetection()` | Multicast Delegate | 条件触发 |
| **S01 潜行跟踪系统** | `OnLOSTCountdownStarted(float)` | Multicast Delegate | LOST 进入时 |
| **S01 潜行跟踪系统** | `OnLOSTCountdownTick(float)` | Multicast Delegate | 每帧（LOST 期间） |
| **S02 角色 AI 行为系统** | `GetTargetIndicatorData()` → `FTargetIndicatorData` | 直接函数调用（轮询） | 每帧 |
| **S03 分支叙事系统** | `OnDialogueStart(TArray<FDialogueLine>)` | Multicast Delegate | 叙事事件触发 |
| **S03 分支叙事系统** | `OnChoiceRequired(TArray<FChoiceOption>)` | Multicast Delegate | 叙事事件触发 |
| **S05 运行循环管理** | `LobbyMenuData (FLobbyMenuData)` | LOBBY 进入时推送 | 每次进入 LOBBY |
| **S05 运行循环管理** | `OnUnlockTriggered(FUnlockData)` | Multicast Delegate | RESULT 期间逐一推送 |
| **S05 运行循环管理** | 宏状态变更通知（LOBBY/RUN_ACTIVE/RESULT） | Multicast Delegate | 宏状态切换时 |
| **S10 评分与评价系统** | `OnRatingCalculated(ERatingGrade, FScoreBreakdown)` | 经 S05 转发封装 | 运行结束时 |

> **注**：S10 的评分数据由 S05 收集并封装进 `FMissionResultData` 后推送给 S08，S08 不直接订阅 S10。

### 6.2 S08 输出至其他系统（Output Dependencies）

| 下游系统 | S08 发送的信号 | 触发时机 |
|---|---|---|
| **S03 分支叙事系统** | `OnDialogueFinished()` | 所有对话行展示完毕 |
| **S03 分支叙事系统** | `OnChoiceSelected(FName OptionID)` | 玩家确认选项 |
| **S05 运行循环管理** | `RunStartCommand(FName CharacterID, int32 ChapterIdx)` | 大厅章节确认 |
| **S05 运行循环管理** | `OnResultDismissed()` | 结算界面继续按钮 |
| **S05 运行循环管理** | `OnResultScreenReady` | 结算 UI 就绪（触发 S05 开始推送解锁队列） |
| **S07 输入与相机系统** | `SetMovementInputEnabled(bool)` | CHOICE 进入（false）/ 退出（true） |

### 6.3 其他系统 GDD 中需反映的双向依赖

- **S01 GDD** 须注明：S08 订阅其 `OnDetectionLevelChanged`、`OnTrackingStateChanged`、`OnNearDetection`、`OnLOSTCountdownStarted`、`OnLOSTCountdownTick`。
- **S02 GDD** 须注明：S08 每帧轮询 `GetTargetIndicatorData()`（只读查询）。
- **S03 GDD** 须注明：S08 响应 `OnDialogueStart`、`OnChoiceRequired`，并回调 `OnDialogueFinished`、`OnChoiceSelected`。
- **S05 GDD** 须注明：S08 响应 `LobbyMenuData` 推送及 `OnUnlockTriggered`，并回调 `RunStartCommand`、`OnResultDismissed`、`OnResultScreenReady`。
- **S07 GDD** 须注明：S08 在 CHOICE 状态下调用 `SetMovementInputEnabled(false/true)`。

---

## 7. Tuning Knobs（调节旋钮）

所有可调参数统一存放于 `DataAsset` `DA_UIHUDConfig`，禁止直接硬编码在 Widget Blueprint 中。

| 参数名 | 默认值 | 安全范围 | 影响的游戏体验 |
|---|---|---|---|
| `TypewriterCharsPerSecond` | `30` 字/秒 | `[10, 100]` | 对话文字出现速度。过低（<15）使玩家等待感强，过高（>60）破坏逐字揭示的叙事节奏 |
| `DialoguePanelFadeInSeconds` | `0.3s` | `[0.1, 0.6]` | 对话面板淡入速度。过快破坏沉浸感，过慢打断叙事流 |
| `ChoicePanelFadeInSeconds` | `0.2s` | `[0.1, 0.4]` | 选项面板出现速度 |
| `ResultAutoSkipSeconds` | `5.0s` | `[3.0, 15.0]` | 结算界面自动跳过倒计时。过短玩家来不及阅读，过长影响游戏流畅度 |
| `DetectionColorLerpSeconds` | `0.2s` | `[0.0, 0.5]` | 仪表颜色过渡时长。0 = 突变（不推荐），0.2 = 平滑，>0.3 过渡感明显 |
| `CautionPulsePeriodSeconds` | `2.0s` | `[1.0, 4.0]` | CAUTION 状态仪表脉冲周期。过快带来压迫感（适合 DANGER），过慢几乎不易察觉 |
| `DangerPulsePeriodSeconds` | `0.5s` | `[0.25, 1.0]` | DANGER 状态仪表脉冲周期。< 0.25s 会引起视觉疲劳 |
| `DetectedFlashDurationSeconds` | `0.3s` | `[0.2, 0.6]` | DETECTED 全屏红色闪光持续时间 |
| `NearDetectionGlowDurationSeconds` | `1.5s` | `[0.5, 3.0]` | 近危险时仪表外发光持续时间 |
| `LOSTCountdownBlinkIntervalSeconds` | `0.5s` | `[0.25, 1.0]` | LOST 倒计时蓝/白闪烁间隔 |
| `InputDebounceDurationMs` | `150ms` | `[50, 300]` | 对话确认键防抖间隔。过低（<80ms）易导致意外跳过多条对话 |
| `MinDialogueFontSize` | `12px` | `[10, 18]` | 对话文字最小字号（本地化保护） |
| `LobbyObservationProgressBarHeight` | `4px` | `[2, 8]` | 章节卡片进度条高度（视觉密度调整） |
| `UnlockCardSlideInPx` | `120px` | `[60, 240]` | 解锁通知卡片从右侧滑入偏移量 |
| `UnlockCardSlideInSeconds` | `0.3s` | `[0.15, 0.6]` | 解锁通知卡片滑入动画时长 |

---

## 8. Acceptance Criteria（验收标准）

以下所有标准均为 Pass/Fail 可验证条件，QA 测试员可直接执行。

### AC-01：HUD 仪表颜色与追踪状态同步
**步骤**：
1. 启动一局运行（S01 初始状态 = SAFE）
2. 确认仪表颜色为绿色 `#22DD44`（±5%容差）
3. 触发 AI 发现玩家（使 S01 切换至 CAUTION）
4. 确认仪表在 0.2s 内过渡为黄色 `#FFCC00`（颜色过渡动画可见）
5. 继续靠近（S01 切换至 DANGER）
6. 确认仪表在 0.2s 内过渡为红色 `#FF3300`，且脉冲频率约 2次/秒

**Pass 条件**：步骤 2、4、6 颜色均正确，4 和 6 颜色过渡时长 ≤ 0.2s（用帧计数器验证）。

---

### AC-02：DETECTED 状态全屏红色闪光
**步骤**：
1. 在 HUD_ACTIVE 状态触发 S01 切换至 DETECTED
2. 计时全屏红色叠加层从出现到消失的时长
3. 确认屏幕中央出现"被发现"文字

**Pass 条件**：闪光动画在 DETECTED 信号发出后 0.5s 内触发；总动画时长在 0.2s–0.6s 内；"被发现"文字随动画出现并在 0.3s 后消失。

---

### AC-03：LOST 倒计时显示与颜色变化
**步骤**：
1. 触发 S01 进入 LOST 状态（T_lost_grace = 30s）
2. 确认 LOSTCountdownWidget 显示于屏幕上方中央，初始颜色蓝色
3. 等待至剩余 15s（BlinkThreshold），确认开始蓝/白闪烁
4. 等待至剩余 5s，确认颜色变橙、字号变大
5. 重新找到目标（S01 切换至 SAFE）
6. 确认 LOSTCountdownWidget 在 0.5s 内淡出消失

**Pass 条件**：步骤 2、3、4、6 均符合规则；步骤 5 后不触发 RESULT。

---

### AC-04：对话打字机效果与跳过逻辑
**步骤**：
1. 触发一条 Duration=-1 的对话行
2. 确认文字逐字显示（速率约 30 字/秒，±5 字容差）
3. 在打字机未完成时按一次确认键
4. 确认文字立即完整显示，不推进下一条
5. 再次按确认键
6. 确认切换至下一条对话行

**Pass 条件**：步骤 3 后文字立即完整，未跳至下一条（±1 帧容差）；步骤 5 后正确推进。

---

### AC-05：选项灰显与隐藏规则
**步骤**：
1. 准备一个包含 3 个选项的 ChoiceData：
   - 选项 A：RequiredFlags 满足（可选）
   - 选项 B：RequiredFlags 不满足，bIsHiddenUntilFlag=false（灰显）
   - 选项 C：RequiredFlags 不满足，bIsHiddenUntilFlag=true（完全隐藏）
2. 触发 OnChoiceRequired
3. 确认界面显示 2 个条目（选项 A 和 B）；选项 C 不渲染
4. 确认选项 B 颜色为 `#888888` 且不可选（方向键导航跳过 B）
5. 确认选项 A 可被焦点导航选中并确认

**Pass 条件**：步骤 3 仅显示 2 项（C 不渲染）；步骤 4 B 颜色正确且方向键导航跳过；步骤 5 确认后触发 OnChoiceSelected 且运动输入恢复。

---

### AC-06：任务结算评分展示
**步骤**：
1. 完成一局运行，触发 S05 → RESULT 状态
2. 确认全屏黑色背景淡入（约 0.5s）
3. 确认评级字母居中弹性缩放动画出现（约 0.4s）
4. 等待分数明细逐行淡入
5. 确认 DetectionPenalty = 0 时该行不显示
6. 确认"继续"按钮出现后 AutoSkip 进度条开始倒计

**Pass 条件**：步骤 3 动画时长在 0.3s–0.6s；步骤 5 惩罚为 0 时该行隐藏；步骤 6 AutoSkip 倒计约 5s 后自动触发 OnResultDismissed。

---

### AC-07：大厅章节状态视觉
**步骤**：
1. 进入 LOBBY，确认章节卡片按 ChapterState 正确显示：
   - Locked 章节：半透明 + 🔒 + 不可点击
   - Available 章节：正常颜色，可点击
   - Completed 章节：✓ 标记
   - Mastered 章节：金色标题 + ✓✓
2. 确认 bIntelBonusReady=true 的章节显示金色 ★
3. 确认 ObservationProgress 进度条宽度比例与数值一致（50% ≈ 半宽）

**Pass 条件**：步骤 1 四种状态视觉与规则一致；步骤 2 ★ 正确显示；步骤 3 进度条比例误差 ≤ 2px。

---

### AC-08：CHOICE 状态输入锁定
**步骤**：
1. 触发 OnChoiceRequired（进入 CHOICE 状态）
2. 尝试使用移动键控制角色移动
3. 确认角色不移动（运动输入被锁定）
4. 选择任意可选选项确认
5. 确认角色可再次移动（运动输入恢复）

**Pass 条件**：步骤 2 角色静止；步骤 5 角色可正常移动。

---

### AC-09：数据绑定无逻辑侵入
**技术审查**（代码审查，非运行测试）：
1. 审查所有 Widget Blueprint 和 C++ Widget 类
2. 确认无 Widget 持有 AI 决策逻辑、追踪计算逻辑、叙事分支逻辑或存档 I/O 逻辑
3. 确认所有 Widget 的数据来源均为外部委托回调或只读查询函数

**Pass 条件**：代码审查发现 0 个 Widget 内含游戏逻辑分支（GameLogic 逻辑仅允许存在于 S01–S07、S09–S11 中）。

---

*文档结束 — S08 UI/HUD 系统 Draft v1.0*
