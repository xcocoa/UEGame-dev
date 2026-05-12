# S09 — 音频系统 (Audio System)

**GDD 草稿 v1.0**
*系统层级: Presentation | MVP 优先级: ⚠️ 基础必需*
*创建时间: 2026-04-29 | 引擎: UE 4.26.2 + C++/Blueprint*

---

## 1. Overview

音频系统（S09）负责《观察者协议》的全部音频输出，包含三个子系统：**动态分层音乐**（基于被发现度实时调整紧张度氛围）、**空间化环境与动作音效**（驱动玩家运动反馈和关卡氛围），以及**叙事语音队列**（管理角色对话语音的播放顺序与优先级）。该系统纯粹消费其他系统的事件信号，无数据输出到其他系统，是 Presentation 层的末端节点。MVP 阶段实现基础 SFX 和静态背景音乐；动态紧张度音乐层切换与角色语音推迟至 Alpha 阶段。

---

## 2. Player Fantasy

玩家应感受到音频作为潜行紧张感的**情绪放大器**，而非背景噪音：

- **跟踪时的窒息感**：当目标角色转身接近时，背景音乐的低音弦乐悄悄升起，呼吸和心跳随紧张度隐约可闻，但不会用突兀的音量变化打断玩家的判断。
- **完美潜行的寂静奖励**：在无警觉的 SAFE 状态下，城市环境音（人群嘈杂、远处车鸣、鸟叫）充盈整个空间，营造出安全的"隐入人群"的满足感。
- **发现瞬间的冲击**：被完全发现（DETECTED）时，短促的警告音乐 sting 在 0.2 秒内切入，强烈的情绪反差立刻传达"失败"的信息，无需任何文字提示。
- **叙事语音的沉浸感**：角色语音在对话触发时自然压低背景音乐（ducking），语音结束后背景音平滑恢复，过渡不产生明显的音量跳变。

---

## 3. Detailed Rules

### 3.1 系统架构总览

S09 由以下五个模块构成，所有配置参数封装于 `UAudioConfig : public UDataAsset`：

```
┌─────────────────────────────────────────────────────────────────┐
│                    S09 音频系统                                   │
│                                                                  │
│  ┌─────────────────┐   ┌─────────────────┐  ┌───────────────┐  │
│  │  动态音乐模块    │   │  SFX 触发模块   │  │ 语音队列模块  │  │
│  │  (MusicManager) │   │  (SFXManager)   │  │(VoiceManager) │  │
│  └────────┬────────┘   └────────┬────────┘  └───────┬───────┘  │
│           │                     │                   │           │
│           └─────────────────────┴───────────────────┘           │
│                                 │                                │
│                    ┌────────────▼────────────┐                  │
│                    │  音量混合与 Ducking 控制  │                  │
│                    │  (AudioMixController)    │                  │
│                    └─────────────────────────┘                  │
│                                 │                                │
│                    ┌────────────▼────────────┐                  │
│                    │  UAudioConfig DataAsset  │                  │
│                    │  (所有调节参数)           │                  │
│                    └─────────────────────────┘                  │
└─────────────────────────────────────────────────────────────────┘
```

**事件订阅入口**（系统初始化时绑定）：

| 事件来源 | 事件名称 | 处理模块 |
|---------|---------|---------|
| S01 | `OnTrackingStateChanged(ETrackingState)` | MusicManager |
| S01 | `OnNearDetection()` | SFXManager |
| S03 | `OnVoiceLineTrigger(FName LineID)` | VoiceManager |
| S06 | `TimeOfDay` 变化通知 | MusicManager + SFXManager |
| S07 | `MovementState` 变化通知 | SFXManager |
| S05 | `OnRunEnded(ERunResult)` | MusicManager + SFXManager |
| S05 | `OnRunStarted(FRunConfig)` | 全模块（重置状态） |

---

### 3.2 动态音乐系统

#### 3.2.1 音乐紧张度模型

系统维护内部浮点值 `CurrentMusicTension`（范围 0.0–1.0），不直接等于 `TrackingState` 枚举，而是根据状态映射到**目标紧张度**后通过插值平滑过渡：

| ETrackingState | 目标紧张度 (TargetTension) | 说明 |
|---------------|--------------------------|------|
| TS_SAFE | 0.00 | 无警觉，安静环境 |
| TS_CAUTION | 0.50 | 目标进入警觉区，中度紧张 |
| TS_DANGER | 0.85 | 主动搜索，高度紧张 |
| TS_LOST | 0.60 | 暂时脱离视线，维持较高紧张度（不立即释放） |
| TS_DETECTED | 1.00 | 触发 sting；游戏结束，此后停止动态更新 |

**状态切换规则**：

- `TS_SAFE → TS_CAUTION`：立即使用 **上升混合速率**（`TensionRiseRate`）插值
- `TS_DANGER → TS_LOST`：立即切换目标为 0.60，使用 **下降混合速率**（`TensionFallRate`）
- `TS_CAUTION/DANGER → TS_SAFE`：使用 **下降混合速率**，恢复较慢（保持余韵）
- `TS_DETECTED`：不走插值，`CurrentMusicTension` 立即设为 1.0，触发 Sting 音效后冻结

#### 3.2.2 音乐层次结构（MVP vs Alpha）

**MVP 实现（UE4.26.2 — Sound Cue 多层）**：

使用三个独立的 `UAudioComponent`，分别承载三个音乐层，通过 `SetVolumeMultiplier()` 控制各层音量：

| 音乐层 | 组件名称 | 声音资产路径 | 默认播放状态 |
|-------|---------|------------|------------|
| 基础层 (Base) | `MusicComp_Base` | `Audio/Music/BGM_Base` | 常驻播放，循环 |
| 紧张层 (Tension) | `MusicComp_Tension` | `Audio/Music/BGM_Tension` | 常驻播放，初始音量=0 |
| 危险层 (Danger) | `MusicComp_Danger` | `Audio/Music/BGM_Danger` | 常驻播放，初始音量=0 |

三层音乐资产**必须同步起始时间点**（同一拍强拍）。MVP 阶段允许使用简单音乐循环，节拍对齐要求降低为"相位相同即可"。

**Alpha 阶段升级（说明，不在 MVP 范围内）**：

Alpha 阶段将引入逐拍对齐（Beat-Synced Transition），在紧张度变化时等待当前拍结束才执行音量切换，避免非音乐性切断。实现方式为记录 BPM 并计算下一拍时间戳。

#### 3.2.3 时间驱动环境音效（TimeOfDay）

S06 的 `TimeOfDay` 变量决定加载哪组环境音效循环：

| TimeOfDay 范围 | 环境音效组 | 资产路径前缀 |
|--------------|---------|------------|
| 0600–1800（白天） | `Ambient_Day` | `Audio/Ambient/Day/` |
| 1800–2100（黄昏） | `Ambient_Dusk` | `Audio/Ambient/Dusk/` |
| 2100–0600（夜晚） | `Ambient_Night` | `Audio/Ambient/Night/` |

环境音效切换采用交叉淡入淡出（`EnvCrossfadeTime`，默认 3.0 秒），不可在 1 帧内瞬切。

MVP 阶段，`TimeOfDay` 在关卡加载时固定（不实时流动），仅在运行开始时读取一次，整个运行内不再切换。

---

### 3.3 音效（SFX）触发规则

#### 3.3.1 玩家动作音效

由 S07 的 `MovementState` 变化驱动，通过 `UAudioComponent::Play()` 一次性触发（One-Shot）：

| MovementState | 触发音效 | 资产路径 | 冷却时间 |
|-------------|---------|---------|---------|
| WALK | 脚步声（随机池 4 个变体）| `Audio/SFX/Footstep/Walk_*` | 0.5 秒（步频） |
| RUN | 脚步声（急促，随机池 4 个）| `Audio/SFX/Footstep/Run_*` | 0.3 秒 |
| CROUCH（移动中） | 轻步声（随机池 2 个）| `Audio/SFX/Footstep/Crouch_*` | 0.7 秒 |
| IDLE | 无脚步声 | — | — |

脚步音效通过 `UGameplayStatics::PlaySoundAtLocation()` 以玩家坐标为空间化源点播放，启用 3D 衰减曲线（Attenuation Asset：`ATT_Footstep`）。

**空间化参数规则（MVP）**：脚步和 NPC 环境声均使用线性衰减，`FalloffDistance = 800 UU`（约 8 米）。完整 HRTF 和 Binaural 混响推迟至 Alpha 阶段。

#### 3.3.2 状态音效（Sting）

状态 Sting 是一次性非循环短音效，通过 `UGameplayStatics::PlaySound2D()` 播放（非空间化，全局播放）：

| 触发条件 | 音效名称 | 资产路径 | 冷却时间 | 备注 |
|---------|---------|---------|---------|------|
| `OnTrackingStateChanged → TS_CAUTION`（首次进入） | 警觉 Sting | `Audio/SFX/Sting/Sting_Caution` | 3.0 秒 | 防抖：3秒内重复进入 CAUTION 不重复播放 |
| `OnNearDetection()` | 接近发现 Sting | `Audio/SFX/Sting/Sting_NearDetect` | 5.0 秒 | |
| `OnTrackingStateChanged → TS_DETECTED` | 发现 Sting | `Audio/SFX/Sting/Sting_Detected` | 无冷却（游戏结束） | 同时冻结音乐更新 |
| `OnRunEnded(SUCCESS)` | 任务成功音效 | `Audio/SFX/Sting/Sting_Success` | 无冷却 | |
| `OnRunEnded(FAIL)` | 任务失败音效 | `Audio/SFX/Sting/Sting_Fail` | 无冷却 | |

**Sting 与音乐的交互规则**：

- 警觉/接近发现 Sting 在音乐之上叠加（不打断音乐层）
- 发现/成功/失败 Sting 触发后，音乐层在 `StingMusicFadeTime`（默认 1.5 秒）内淡出至 0

#### 3.3.3 环境音效

以下环境音效由关卡事件或状态变化触发，使用循环 `UAudioComponent`：

| 音效类别 | 触发方式 | 循环策略 |
|---------|---------|---------|
| 人群杂音 | 关卡加载时启动 | 始终循环，根据 `CrowdDensity` 调整音量（MVP：固定中等音量） |
| 警报声 | S01 `OnNearDetection()` / TS_DANGER | 循环播放直到 TrackingState 退出 DANGER/DETECTED |
| 远处车鸣、鸟叫 | 关卡加载，随机间隔触发 | One-Shot，`[MinInterval, MaxInterval]` 随机等待（`EnvSfxMinInterval=8s`, `EnvSfxMaxInterval=20s`） |

---

### 3.4 语音队列系统

#### 3.4.1 队列规则

`VoiceLineQueue` 是 FIFO（先进先出）队列，遵循以下规则：

1. S03 通过 `OnVoiceLineTrigger(FName LineID)` 推送语音行 ID
2. 同一时刻仅有一条语音处于播放状态
3. 当前语音播放完毕后，自动取出队首下一条播放
4. 队列长度上限为 `MaxVoiceQueueLength`（默认 4）；超出上限的新语音**丢弃**（不推入）
5. 每条语音行 ID 映射至 `Content/Audio/Voice/[LineID].uasset`；若资产不存在，静默跳过并 `UE_LOG` 警告

#### 3.4.2 优先级分级（Alpha 阶段功能，MVP 禁用）

MVP 阶段队列无优先级——所有语音按入队顺序排列。

Alpha 阶段将引入以下优先级：

| 优先级 | 类型 | 说明 |
|------|-----|------|
| P0 | 叙事关键语音 | 分支选择、结局触发相关语音；若队列中有 P0，插队到队首 |
| P1 | 状态反应语音 | 对玩家行为的即时反应（被目标角色察觉等） |
| P2 | 环境补充语音 | 背景角色的环境台词 |

MVP 阶段：所有 S03 触发的语音均视为同等优先级，按入队时间排序。

#### 3.4.3 MVP 限制

- **Alpha 推迟**：完整的多角色语音库（含英文 VO 录制）推迟至 Alpha 阶段
- **MVP 语音占位**：允许使用 TTS（文字转语音）占位音频资产，资产标记为 `[PLACEHOLDER]` 前缀
- **语音本地化**：中文/英文语音切换架构保留接口，MVP 仅实现中文

---

### 3.5 音量混合与优先级控制

#### 3.5.1 SoundClass 层级

UE4 中所有音频资产必须分配到对应的 `SoundClass`，通过 `SoundMix` 控制整体比例：

```
Master (SoundClass_Master)
├── Music  (SoundClass_Music)    — 动态音乐层
├── SFX    (SoundClass_SFX)      — 玩家和世界音效
├── Voice  (SoundClass_Voice)    — 语音对话
└── Ambient(SoundClass_Ambient)  — 环境循环音效
```

播放器全局音量设置（推迟至 S08 设置界面实现）通过 `SoundMix` 修改各 `SoundClass` 的 Volume 乘数。

#### 3.5.2 Ducking（语音压缩）

当语音开始播放时，Music 和 Ambient 层通过 `SetVolumeMultiplier()` 降低至 `VoiceDuckTarget`（默认 0.35），模拟广播式音量压缩。语音结束后恢复至 1.0：

```
DuckFactor 从当前值插值到目标值（DuckBlendRate 控制）:
  语音开始 → targetDuck = VoiceDuckTarget
  语音结束 → targetDuck = 1.0
```

MVP 阶段 SFX 层**不参与** Ducking（脚步声与语音共存）。

---

### 3.6 UE4.26.2 实现架构

**核心 C++ 类**：

```cpp
// 系统入口组件，挂载于 GameMode 或专用 Actor
UCLASS()
class OBSERVERPROTOCOL_API UAudioSystemComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    // 数据配置
    UPROPERTY(EditDefaultsOnly, Category="Config")
    TObjectPtr<UAudioConfig> Config;

    // 三个音乐层组件
    UPROPERTY()
    TObjectPtr<UAudioComponent> MusicComp_Base;
    UPROPERTY()
    TObjectPtr<UAudioComponent> MusicComp_Tension;
    UPROPERTY()
    TObjectPtr<UAudioComponent> MusicComp_Danger;

    // 语音组件（单轨）
    UPROPERTY()
    TObjectPtr<UAudioComponent> VoiceComp;

    // 运行时状态
    UPROPERTY(VisibleInstanceOnly, Category="Runtime")
    float CurrentMusicTension = 0.f;

    UPROPERTY(VisibleInstanceOnly, Category="Runtime")
    TArray<FName> VoiceLineQueue;

    UPROPERTY(VisibleInstanceOnly, Category="Runtime")
    float DuckFactor = 1.f;

    // 事件订阅（BeginPlay 中绑定）
    UFUNCTION()
    void OnTrackingStateChanged(ETrackingState NewState);

    UFUNCTION()
    void OnNearDetection();

    UFUNCTION()
    void OnVoiceLineTrigger(FName LineID);

    UFUNCTION()
    void OnRunStarted(const FRunConfig& Config);

    UFUNCTION()
    void OnRunEnded(ERunResult Result);

    // Tick：每帧更新插值
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

private:
    void UpdateMusicLayers(float DeltaTime);
    void UpdateDucking(float DeltaTime);
    void PlayVoiceLineImmediate(FName LineID);
    void TryDequeueNextVoiceLine();
    void PlayStingSFX(USoundBase* Sting);

    float TensionTarget       = 0.f;
    bool  bMusicFrozen        = false;  // DETECTED 后冻结
    float StingCautionCooldownRemaining  = 0.f;
    float StingNearDetectCooldownRemaining = 0.f;
};
```

**DataAsset 配置类**：

```cpp
UCLASS()
class OBSERVERPROTOCOL_API UAudioConfig : public UDataAsset
{
    GENERATED_BODY()
public:
    // ── 音乐紧张度插值 ──────────────────────────────────────
    UPROPERTY(EditDefaultsOnly, Category="Music|Tension", meta=(ClampMin=0.1, ClampMax=10.0))
    float TensionRiseRate  = 2.5f;   // 上升速率（每秒）

    UPROPERTY(EditDefaultsOnly, Category="Music|Tension", meta=(ClampMin=0.1, ClampMax=10.0))
    float TensionFallRate  = 0.8f;   // 下降速率（每秒，慢于上升）

    // 各状态目标紧张度
    UPROPERTY(EditDefaultsOnly, Category="Music|Tension", meta=(ClampMin=0.0, ClampMax=1.0))
    float TensionTarget_Safe     = 0.00f;
    UPROPERTY(EditDefaultsOnly, Category="Music|Tension", meta=(ClampMin=0.0, ClampMax=1.0))
    float TensionTarget_Caution  = 0.50f;
    UPROPERTY(EditDefaultsOnly, Category="Music|Tension", meta=(ClampMin=0.0, ClampMax=1.0))
    float TensionTarget_Danger   = 0.85f;
    UPROPERTY(EditDefaultsOnly, Category="Music|Tension", meta=(ClampMin=0.0, ClampMax=1.0))
    float TensionTarget_Lost     = 0.60f;

    // ── 音乐层音量区间 ─────────────────────────────────────
    UPROPERTY(EditDefaultsOnly, Category="Music|Layers", meta=(ClampMin=0.0, ClampMax=1.0))
    float BaseLayerMinVolume     = 0.20f;  // 最高紧张时基础层最低音量

    UPROPERTY(EditDefaultsOnly, Category="Music|Layers", meta=(ClampMin=0.0, ClampMax=1.0))
    float TensionLayerStart      = 0.30f;  // 紧张层开始淡入的 Tension 值
    UPROPERTY(EditDefaultsOnly, Category="Music|Layers", meta=(ClampMin=0.0, ClampMax=1.0))
    float TensionLayerEnd        = 0.70f;  // 紧张层完全淡入的 Tension 值

    UPROPERTY(EditDefaultsOnly, Category="Music|Layers", meta=(ClampMin=0.0, ClampMax=1.0))
    float DangerLayerStart       = 0.60f;
    UPROPERTY(EditDefaultsOnly, Category="Music|Layers", meta=(ClampMin=0.0, ClampMax=1.0))
    float DangerLayerEnd         = 1.00f;

    // ── 环境音效 ───────────────────────────────────────────
    UPROPERTY(EditDefaultsOnly, Category="Ambient", meta=(ClampMin=0.5))
    float EnvCrossfadeTime       = 3.0f;   // 时间段切换淡变时间（秒）

    UPROPERTY(EditDefaultsOnly, Category="Ambient", meta=(ClampMin=1.0))
    float EnvSfxMinInterval      = 8.0f;   // 随机环境音最短间隔（秒）
    UPROPERTY(EditDefaultsOnly, Category="Ambient", meta=(ClampMin=1.0))
    float EnvSfxMaxInterval      = 20.0f;  // 随机环境音最长间隔（秒）

    // ── SFX 冷却 ───────────────────────────────────────────
    UPROPERTY(EditDefaultsOnly, Category="SFX", meta=(ClampMin=0.0))
    float StingCautionCooldown      = 3.0f;
    UPROPERTY(EditDefaultsOnly, Category="SFX", meta=(ClampMin=0.0))
    float StingNearDetectCooldown   = 5.0f;
    UPROPERTY(EditDefaultsOnly, Category="SFX", meta=(ClampMin=0.0))
    float StingMusicFadeTime        = 1.5f;  // Detected/结束 Sting 后音乐淡出时间

    // ── 脚步音效 ───────────────────────────────────────────
    UPROPERTY(EditDefaultsOnly, Category="SFX|Footstep", meta=(ClampMin=0.1))
    float FootstepIntervalWalk   = 0.50f;
    UPROPERTY(EditDefaultsOnly, Category="SFX|Footstep", meta=(ClampMin=0.1))
    float FootstepIntervalRun    = 0.30f;
    UPROPERTY(EditDefaultsOnly, Category="SFX|Footstep", meta=(ClampMin=0.1))
    float FootstepIntervalCrouch = 0.70f;

    // ── 语音队列 ───────────────────────────────────────────
    UPROPERTY(EditDefaultsOnly, Category="Voice", meta=(ClampMin=1, ClampMax=16))
    int32 MaxVoiceQueueLength    = 4;

    // ── Ducking ────────────────────────────────────────────
    UPROPERTY(EditDefaultsOnly, Category="Voice|Ducking", meta=(ClampMin=0.0, ClampMax=1.0))
    float VoiceDuckTarget        = 0.35f;
    UPROPERTY(EditDefaultsOnly, Category="Voice|Ducking", meta=(ClampMin=0.5, ClampMax=20.0))
    float DuckBlendRate          = 5.0f;   // 每秒插值速率

    // DataAsset 路径标准：Content/Data/Audio/DA_AudioConfig.uasset
};
```

---

## 4. Formulas

### 4.1 TensionLevel 平滑插值

每帧（Tick）执行以下计算：

```
设:
  T_current  = CurrentMusicTension       (当前紧张度，范围 0.0–1.0)
  T_target   = TargetTension             (目标紧张度，由 TrackingState 映射)
  R_rise     = Config.TensionRiseRate    (上升速率，推荐范围: 1.0–5.0 /s)
  R_fall     = Config.TensionFallRate    (下降速率，推荐范围: 0.3–2.0 /s)
  dt         = DeltaTime                 (帧间隔，秒)

计算:
  if (T_target > T_current):
      BlendRate = R_rise
  else:
      BlendRate = R_fall

  T_new = T_current + (T_target - T_current) × BlendRate × dt
  T_new = CLAMP(T_new, 0.0, 1.0)
  CurrentMusicTension = T_new
```

**变量定义与期望值范围**：

| 变量 | 类型 | 范围 | 说明 |
|-----|------|------|------|
| `T_current` | float | [0.0, 1.0] | 每帧实际使用的紧张度 |
| `T_target` | float | {0.0, 0.5, 0.6, 0.85, 1.0} | 离散目标，取决于状态 |
| `R_rise` | float | [1.0, 5.0] /s | 默认 2.5：约 0.4 秒从 0 升至 1 |
| `R_fall` | float | [0.3, 2.0] /s | 默认 0.8：约 1.25 秒从 1 降至 0 |

**插值时间估算**（使用一阶线性近似，实际为指数衰减）：

| 转换 | 方向 | 预计时间 |
|-----|------|---------|
| SAFE → CAUTION (0.0 → 0.5) | 上升 | ~0.20 秒 |
| CAUTION → DANGER (0.5 → 0.85) | 上升 | ~0.14 秒 |
| DANGER → SAFE (0.85 → 0.0) | 下降 | ~1.06 秒 |
| DANGER → LOST (0.85 → 0.6) | 下降 | ~0.31 秒 |

---

### 4.2 音乐层音量计算

每帧根据 `CurrentMusicTension (T)` 计算三层音量：

```
设:
  T          = CurrentMusicTension           (0.0–1.0)
  V_base_min = Config.BaseLayerMinVolume     (默认 0.20)
  TS         = Config.TensionLayerStart      (默认 0.30)
  TE         = Config.TensionLayerEnd        (默认 0.70)
  DS         = Config.DangerLayerStart       (默认 0.60)
  DE         = Config.DangerLayerEnd         (默认 1.00)

公式:
  BaseVolume    = LERP(1.0, V_base_min, T)
                = 1.0 - T × (1.0 - V_base_min)

  TensionVolume = CLAMP((T - TS) / (TE - TS), 0.0, 1.0)

  DangerVolume  = CLAMP((T - DS) / (DE - DS), 0.0, 1.0)

最终应用（乘以全局 Ducking 因子）:
  MusicComp_Base.SetVolumeMultiplier(BaseVolume × DuckFactor)
  MusicComp_Tension.SetVolumeMultiplier(TensionVolume × DuckFactor)
  MusicComp_Danger.SetVolumeMultiplier(DangerVolume × DuckFactor)
```

**变量定义**：

| 变量 | 范围 | 默认值 | 调节影响 |
|-----|------|------|---------|
| `V_base_min` | [0.0, 0.8] | 0.20 | 调低：紧张时基础层更安静，层次感更强 |
| `TS`(TensionLayerStart) | [0.1, 0.5] | 0.30 | 调低：更早淡入紧张层 |
| `TE`(TensionLayerEnd) | [0.4, 0.9] | 0.70 | 调高：紧张层淡入更平缓 |
| `DS`(DangerLayerStart) | [0.4, 0.8] | 0.60 | 调低：危险层更早淡入 |

---

### 4.3 Ducking 音量因子计算

```
设:
  D_current   = DuckFactor                (当前 Ducking 因子，0.0–1.0)
  D_target    = VoiceActive ? VoiceDuckTarget : 1.0
                              (默认 VoiceDuckTarget = 0.35)
  R_duck      = Config.DuckBlendRate      (默认 5.0 /s)
  dt          = DeltaTime

计算:
  D_new = D_current + (D_target - D_current) × R_duck × dt
  D_new = CLAMP(D_new, 0.0, 1.0)
  DuckFactor = D_new
```

**示例**：
- 语音开始（D_current=1.0, D_target=0.35, R=5.0, dt=0.016s）：
  - D_new = 1.0 + (0.35 - 1.0) × 5.0 × 0.016 = 1.0 - 0.052 = **0.948**（首帧微降）
  - 约 0.2 秒后 DuckFactor 接近 0.35（一阶指数衰减约达 63% 于 1/5=0.2s）

---

### 4.4 端到端示例计算

**场景**：运行进行 30 秒，玩家目前处于 DANGER 状态（T=0.85），无语音播放

```
输入:
  T = 0.85, DuckFactor = 1.0

BaseVolume    = 1.0 - 0.85 × (1.0 - 0.20) = 1.0 - 0.68 = 0.32
TensionVolume = CLAMP((0.85 - 0.30) / (0.70 - 0.30), 0, 1)
              = CLAMP(0.55 / 0.40, 0, 1) = CLAMP(1.375, 0, 1) = 1.00
DangerVolume  = CLAMP((0.85 - 0.60) / (1.00 - 0.60), 0, 1)
              = CLAMP(0.25 / 0.40, 0, 1) = 0.625

最终音量:
  Base   = 0.32 × 1.0 = 0.32  (基础层降至 32% 音量)
  Tension= 1.00 × 1.0 = 1.00  (紧张层满音量)
  Danger = 0.625 × 1.0 = 0.625 (危险层 62.5% 音量)
```

**同一场景下，语音触发（DuckFactor 平滑降至 0.35）**：

```
DuckFactor = 0.35（稳定后）

最终音量（乘以 DuckFactor）:
  Base   = 0.32 × 0.35 = 0.112
  Tension= 1.00 × 0.35 = 0.35
  Danger = 0.625 × 0.35 ≈ 0.219
  → 整体音乐压低，突出语音
```

---

## 5. Edge Cases

| # | 边界情况 | 具体处理 |
|---|---------|---------|
| EC-01 | **TrackingState 快速振荡**（在同一秒内多次 SAFE↔CAUTION 切换） | TensionLevel 插值本身具有平滑效果，振荡不引起音乐抖动。Sting 冷却计时器（3 秒）防止 CAUTION Sting 连续触发。不需要额外防抖逻辑。 |
| EC-02 | **发现 Sting 重叠**（TS_DETECTED 触发后仍收到 OnTrackingStateChanged） | `bMusicFrozen = true` 在 DETECTED 时立即设置。后续所有状态变化均由此标志门控跳过，不重播 Sting，不更新 TensionLevel。 |
| EC-03 | **语音资产不存在**（`LineID` 无对应 `.uasset`） | `AsyncLoadAsset` 返回空时，从队列移除该 LineID，打印 `UE_LOG(LogAudio, Warning, TEXT("VoiceLine not found: %s"), *LineID.ToString())`，继续出队下一条。不崩溃，不卡队列。 |
| EC-04 | **语音队列溢出**（队列已满时再收到 OnVoiceLineTrigger） | 新语音被丢弃（不入队）。打印 `UE_LOG(LogAudio, Verbose, TEXT("VoiceQueue full, dropping: %s"), *LineID.ToString())`。MVP 阶段可接受，Alpha 阶段需引入优先级替换最低优先级条目。 |
| EC-05 | **运行重置（OnRunStarted）时的音频清理** | 接收到 `OnRunStarted` 时：① 停止所有正在播放的 Sting；② 清空 `VoiceLineQueue`；③ 停止当前语音 `VoiceComp->Stop()`；④ 将 `CurrentMusicTension` 瞬间归零（不插值）；⑤ 重新加载对应 TimeOfDay 的环境音效层；⑥ 解除 `bMusicFrozen`。 |
| EC-06 | **游戏暂停（Pause）时的音频状态** | UE4 的 `SetGamePaused(true)` 不自动暂停音频。S09 需订阅 `AGameModeBase::OnGamePaused` 委托，手动调用 `UGameplayStatics::SetSoundMixClassOverride()` 将 Master SoundClass 音量降为 0（Pause）或恢复（Resume）。 |
| EC-07 | **DeltaTime 极大值**（加载卡顿、调试器暂停后恢复） | 插值公式含 `CLAMP(0.0, 1.0)`，极大 DeltaTime 仅导致 TensionLevel 直接跳到 T_target，不产生越界。可额外设置 `DeltaTime = FMath::Min(DeltaTime, 0.1f)` 防止跳变（可选）。 |
| EC-08 | **TimeOfDay 固定但 S06 发送多次通知** | 音频系统缓存上一次 `TimeOfDay` 值，相同 TimeOfDay 的重复通知不触发 Crossfade。仅在值实际变化时执行切换。 |
| EC-09 | **音频设备不可用**（静音模式、无声卡） | 所有 `UAudioComponent::Play()` 调用均使用 UE4 内置安全机制；若音频子系统未初始化，调用为空操作（no-op）。S09 不做额外处理，仅信赖引擎的 null audio device fallback。 |
| EC-10 | **LOST 状态后再次进入 SAFE（目标彻底失去玩家）** | TS_LOST → TS_SAFE：TensionTarget 从 0.60 降至 0.00，按 TensionFallRate 插值，持续约 0.75 秒。此期间音乐仍有余音，不立即回归安静，符合"紧张感余韵"的设计意图。 |

---

## 6. Dependencies

### 上游依赖（S09 消费的系统）

| 系统 ID | 系统名称 | S09 消费的接口 | 消费用途 |
|--------|---------|-------------|---------|
| S01 | 潜行跟踪系统 | `OnTrackingStateChanged(ETrackingState)` | 更新 TensionTarget，驱动音乐层 |
| S01 | 潜行跟踪系统 | `OnNearDetection()` | 触发接近发现 Sting |
| S03 | 分支叙事系统 | `OnVoiceLineTrigger(FName LineID)` | 入队语音行 |
| S05 | 运行循环管理 | `OnRunStarted(FRunConfig)` | 重置音频状态 |
| S05 | 运行循环管理 | `OnRunEnded(ERunResult)` | 播放成功/失败 Sting，淡出音乐 |
| S06 | 城市环境系统 | `TimeOfDay` | 选择环境音效组 |
| S07 | 输入与相机系统 | `MovementState` | 驱动脚步音效 |
| S02 | 角色 AI 行为系统 | 目标角色世界位置（间接，空间化计算） | 未来 Alpha 阶段 NPC 反应音效空间化 |

### 下游被依赖（消费 S09 输出的系统）

| 系统 ID | 说明 |
|--------|------|
| 无 | S09 是 Presentation 层末端节点，无系统消费 S09 的数据输出。仅对玩家产生音频感知输出。 |

### 双向依赖声明（对上游系统文档的引用要求）

- **S01 GDD** 必须包含：`OnTrackingStateChanged` 和 `OnNearDetection` 委托定义，以及 S09 作为订阅者的记录 ✅（已确认 stealth-tracking-system.md 包含此内容）
- **S03 GDD** 必须包含：`OnVoiceLineTrigger(FName)` 委托定义，S09 作为订阅者 ✅
- **S05 GDD** 必须包含：`OnRunStarted` / `OnRunEnded` 委托，S09 作为订阅者 ✅
- **S06 GDD** 必须包含：`TimeOfDay` 变化通知机制，S09 作为订阅者

---

## 7. Tuning Knobs

所有参数封装于 `UAudioConfig : public UDataAsset`，资产路径：  
`Content/Data/Audio/DA_AudioConfig.uasset`

**严禁**在 C++ 代码中硬编码任何音频参数。

| 参数名 | 默认值 | 安全范围 | 影响的游戏体验 |
|-------|------|---------|-------------|
| `TensionRiseRate` | 2.5 /s | [1.0, 5.0] | 调高：音乐对警觉变化更敏感、更紧迫；调低：过渡更丝滑但反馈延迟明显 |
| `TensionFallRate` | 0.8 /s | [0.3, 2.0] | 调低：紧张余韵更长；调高：情绪释放更快（可能失去余韵感） |
| `TensionTarget_Caution` | 0.50 | [0.30, 0.70] | 调高：中度跟踪时音乐更紧张；调低：CAUTION 阶段氛围更平和 |
| `TensionTarget_Danger` | 0.85 | [0.65, 0.95] | 调高：DANGER 阶段与 DETECTED 差异减小；调低：DANGER 层次感更丰富 |
| `TensionTarget_Lost` | 0.60 | [0.40, 0.80] | 调高：脱离跟踪后仍有较高紧张感（不确定感）；调低：LOST 状态更放松 |
| `BaseLayerMinVolume` | 0.20 | [0.05, 0.50] | 调低：最紧张时基础层几乎消失，层次分明；调高：基础层始终可闻，整体更饱满 |
| `TensionLayerStart` | 0.30 | [0.10, 0.50] | 调低：紧张层更早进入；调高：只有明显 DANGER 时才有紧张层 |
| `DangerLayerStart` | 0.60 | [0.40, 0.75] | 调低：危险层与紧张层重叠更多；调高：危险层仅在极高紧张度时出现 |
| `StingCautionCooldown` | 3.0 s | [1.0, 8.0] | 调低：反复进入 CAUTION 区时 Sting 频繁触发（可能烦扰）；调高：Sting 反馈不及时 |
| `StingNearDetectCooldown` | 5.0 s | [3.0, 10.0] | 同上，针对接近发现 Sting |
| `StingMusicFadeTime` | 1.5 s | [0.5, 3.0] | 调低：发现/结束 Sting 后音乐快速消失（更有冲击感）；调高：淡出更平滑 |
| `VoiceDuckTarget` | 0.35 | [0.10, 0.70] | 调低：语音播放时音乐几乎消失（突出语音）；调高：音乐与语音共存（可能互相掩盖） |
| `DuckBlendRate` | 5.0 /s | [2.0, 20.0] | 调高：Ducking 更快（可能产生跳变感）；调低：过渡更柔和但反应慢 |
| `MaxVoiceQueueLength` | 4 | [1, 16] | 调低：避免长时间语音积压；调高：密集叙事场景中语音不丢失 |
| `EnvCrossfadeTime` | 3.0 s | [1.0, 8.0] | 调低：时间段切换更快；调高：切换更平滑但时间更长 |
| `FootstepIntervalWalk` | 0.50 s | [0.30, 0.80] | 调整步频节奏感 |
| `EnvSfxMinInterval` | 8.0 s | [3.0, 15.0] | 随机环境音效的最短等待间隔 |
| `EnvSfxMaxInterval` | 20.0 s | [10.0, 60.0] | 随机环境音效的最长等待间隔 |

**调参安全规则**：

- `TensionLayerStart < TensionLayerEnd` 必须成立；启动时 `check()` 验证
- `DangerLayerStart < DangerLayerEnd` 必须成立；启动时 `check()` 验证
- `EnvSfxMinInterval < EnvSfxMaxInterval` 必须成立；启动时 `check()` 验证
- 所有 Clamp 标注的参数在配置读入时通过 `FMath::Clamp` 约束，防止美术误填超范围值

---

## 8. Acceptance Criteria

### 说明

- **AUTO**：自动化单元/集成测试（BLOCKING）
- **INT**：集成测试或记录的 Playtest 验证（BLOCKING）
- **MAN**：手动 QA 步骤（ADVISORY）

---

### 音乐紧张度系统

| ID | 类型 | 验收标准 | 通过条件 |
|----|------|---------|---------|
| AC-AUDIO-01 | AUTO | TensionLevel 插值不超界 | 模拟状态切换 100 帧，所有帧 `CurrentMusicTension ∈ [0.0, 1.0]`，无断言失败 |
| AC-AUDIO-02 | AUTO | SAFE 状态稳定后 TensionLevel 归零 | `OnTrackingStateChanged(TS_SAFE)` 后模拟 5 秒，`CurrentMusicTension < 0.01` |
| AC-AUDIO-03 | AUTO | DETECTED 后 bMusicFrozen = true | 调用 `OnTrackingStateChanged(TS_DETECTED)`，断言 `bMusicFrozen == true` |
| AC-AUDIO-04 | AUTO | DETECTED 后再次调用 StateChanged 不更新 TensionLevel | 设 `bMusicFrozen=true`，调用 `OnTrackingStateChanged(TS_SAFE)`，断言 `CurrentMusicTension` 未改变 |
| AC-AUDIO-05 | AUTO | BaseVolume 计算正确（T=0.85）| `BaseVolume = 1.0 - 0.85 × 0.80 = 0.32`，误差 < 0.001 |
| AC-AUDIO-06 | AUTO | TensionVolume 计算正确（T=0.85）| `TensionVolume = CLAMP(1.375, 0, 1) = 1.00`，精确相等 |
| AC-AUDIO-07 | AUTO | DangerVolume 计算正确（T=0.85）| `DangerVolume = CLAMP(0.625, 0, 1) = 0.625`，误差 < 0.001 |

### CAUTION Sting 冷却

| ID | 类型 | 验收标准 | 通过条件 |
|----|------|---------|---------|
| AC-AUDIO-08 | AUTO | CAUTION Sting 冷却期内不重复触发 | 模拟：`OnTrackingStateChanged(TS_CAUTION)` → 1 秒后再次 `TS_CAUTION`。断言 Sting 仅播放 1 次（通过 Mock SFX 播放计数）。 |
| AC-AUDIO-09 | AUTO | CAUTION Sting 冷却结束后可再次触发 | 模拟：`TS_CAUTION` → 模拟经过 4 秒 → 再次 `TS_CAUTION`。断言 Sting 播放 2 次。 |

### 语音队列

| ID | 类型 | 验收标准 | 通过条件 |
|----|------|---------|---------|
| AC-AUDIO-10 | AUTO | 语音队列 FIFO 顺序正确 | 入队 LINE_A、LINE_B、LINE_C；模拟播放完成序列；断言播放顺序 = [A, B, C] |
| AC-AUDIO-11 | AUTO | 队列满时新语音被丢弃 | 队列已含 4 条（MaxVoiceQueueLength=4），再次调用 `OnVoiceLineTrigger`；断言队列长度仍为 4，新 LineID 未入队 |
| AC-AUDIO-12 | AUTO | 不存在的 LineID 不阻塞队列 | 入队：[INVALID_LINE, LINE_B]；模拟播放；断言 LINE_B 在 INVALID_LINE 被跳过后正常播放 |

### Ducking

| ID | 类型 | 验收标准 | 通过条件 |
|----|------|---------|---------|
| AC-AUDIO-13 | AUTO | 语音开始时 DuckFactor 开始下降 | 触发 `PlayVoiceLineImmediate`，模拟 1 帧（dt=0.016s）；断言 `DuckFactor < 1.0` |
| AC-AUDIO-14 | AUTO | 语音结束后 DuckFactor 上升回 1.0 | 语音结束后模拟 5 秒；断言 `DuckFactor > 0.99` |

### 运行重置

| ID | 类型 | 验收标准 | 通过条件 |
|----|------|---------|---------|
| AC-AUDIO-15 | AUTO | OnRunStarted 后 TensionLevel 归零（无插值） | 设 `CurrentMusicTension = 0.85`，调用 `OnRunStarted()`；断言 `CurrentMusicTension == 0.0`（同帧） |
| AC-AUDIO-16 | AUTO | OnRunStarted 后 bMusicFrozen 解除 | 设 `bMusicFrozen = true`，调用 `OnRunStarted()`；断言 `bMusicFrozen == false` |
| AC-AUDIO-17 | AUTO | OnRunStarted 后 VoiceLineQueue 清空 | 队列中有 3 条语音，调用 `OnRunStarted()`；断言 `VoiceLineQueue.Num() == 0` |

### DataAsset 启动验证

| ID | 类型 | 验收标准 | 通过条件 |
|----|------|---------|---------|
| AC-AUDIO-18 | AUTO | TensionLayerStart < TensionLayerEnd | 加载 `UAudioConfig` 资产后调用 `ValidateConfig()`；断言成立，不触发 `check()` |
| AC-AUDIO-19 | AUTO | DangerLayerStart < DangerLayerEnd | 同上 |
| AC-AUDIO-20 | AUTO | EnvSfxMinInterval < EnvSfxMaxInterval | 同上 |

### 集成验证

| ID | 类型 | 验收标准 | 通过条件 |
|----|------|---------|---------|
| AC-AUDIO-INT-01 | INT | S01 状态变化触发 S09 音乐响应 | 集成测试：S01 设置 TrackingState=TS_DANGER，等待 2 帧；断言 S09 `TensionTarget == Config.TensionTarget_Danger` |
| AC-AUDIO-INT-02 | INT | S03 语音触发入队并播放 | 集成测试：S03 广播 `OnVoiceLineTrigger("LINE_TEST")`；断言 S09 `VoiceLineQueue` 或 `VoiceComp` 在 1 帧内响应 |

### 手动验证（Advisory）

| ID | 类型 | 验收标准 | 通过条件 |
|----|------|---------|---------|
| AC-AUDIO-MAN-01 | MAN | SAFE → CAUTION → DANGER 音乐层平滑过渡 | QA 在 PIE 中故意触发三个状态变化，听感无明显跳变或切割感 |
| AC-AUDIO-MAN-02 | MAN | DETECTED Sting 有情绪冲击力 | QA 主动触发发现，确认 Sting 音效清晰可辨且音乐在 1.5 秒内淡出 |
| AC-AUDIO-MAN-03 | MAN | 语音 Ducking 自然 | QA 触发任意 S03 语音，确认背景音乐明显降低且语音清晰，无主观上的"突然变安静"感 |
| AC-AUDIO-MAN-04 | MAN | 脚步音效步频合理 | QA 以 WALK 和 RUN 状态移动，确认脚步间距与视觉移动速度匹配 |
| AC-AUDIO-MAN-05 | MAN | 环境音效营造空间感 | QA 站立于 PIE 关卡中听 3 分钟，确认无明显循环缝合感，整体感觉是连续的城市环境 |

---

*本文档为 Draft v1.0，需通过 `/review-all-gdds` 一致性审查后方可升级为 Approved。*
