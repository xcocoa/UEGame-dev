# S-036: StealthSystem 模块骨架 + UStealthTrackingSubsystem

## Meta
- **Epic**: E-006 潜行跟踪系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- GDD S01 附录 A: 枚举定义（ETrackingState, EMissionFailReason）、事件数据结构体（FSuspicionEventData）、Delegate 声明
- GDD S01 Section 6.3: S01 数据所有权（DetectionLevel, TrackingState, SuspicionEvents, CoverPointOccupied, TargetDistance, LineOfSightBlocked, LostTimer）
- GDD S01 Section 7.1: UStealthTrackingConfig DataAsset 完整结构定义
- TR-ID: 无直接（模块基础设施）

## ADR Guidance
- ADR-001: S01 实现为 UStealthTrackingSubsystem（UGameInstanceSubsystem 子类）
- ADR-002: OnDetectionLevelChanged, OnTrackingStateChanged, OnMissionFailed, OnMissionSuccess, OnNearDetection, OnSuspicionEvent Delegate
- ADR-003: UStealthTrackingConfig DataAsset（所有检测参数）
- ADR-004: ETrackingState, EMissionFailReason, FSuspicionEventData 定义在 ObserverCore
- ADR-005: S01 PostInit Step 5（绑定 S03 IsNarrativeLocked）

## Control Manifest Rules
- StealthSystem 模块 Build.cs 依赖 ObserverCore（不依赖 AIBehavior 或 UrbanEnvironment 模块，通过接口查询）
- DetectionLevel 是 S01 独占写入数据，其他系统只读

## Description
创建 StealthSystem 模块的基础架构：
1. `Source/StealthSystem/StealthSystem.Build.cs` — 模块构建配置
2. UStealthTrackingSubsystem (UGameInstanceSubsystem) 骨架：
   - DetectionLevel float 字段
   - TrackingState 枚举字段
   - SuspicionEvents TArray 字段
   - LostTimer float 字段
   - bDetectionUpdateActive bool 控制字段
3. 所有 6 个 Delegate 声明
4. UStealthTrackingConfig DataAsset 完整定义（GDD Section 7.1 所有 UPROPERTY 字段）
5. PostInit() 骨架（绑定 S03 IsNarrativeLocked 接口指针）
6. Tick() 骨架（空实现，后续 Story 填充）
7. 预设 DataAsset 资产结构（DA_Stealth_Day_Normal, DA_Stealth_Night_Normal 等路径定义）

## Acceptance Criteria
- [ ] AC-1: StealthSystem.Build.cs 编译通过，依赖 ObserverCore + Core + CoreUObject + Engine
- [ ] AC-2: UStealthTrackingSubsystem 继承 UGameInstanceSubsystem，编译通过
- [ ] AC-3: 所有 6 个 Delegate 可在其他模块中绑定（AddDynamic 编译通过）
- [ ] AC-4: UStealthTrackingConfig 包含 GDD Section 7.1 所有字段（R_base, R_recovery, D_proximity 等 25+ 参数）
- [ ] AC-5: DetectionLevel 初始值 = 0.0, TrackingState 初始值 = SAFE
- [ ] AC-6: PostInit() 被调用时记录日志确认初始化
- [ ] AC-7: 模块可独立编译通过

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/stealth-tracking/test_module_compilation.cpp

## Dependencies
- Blocked by: E-001 ObserverCore（共享类型 ETrackingState, EMissionFailReason, FSuspicionEventData）
- Blocks: S-037, S-038, S-039, S-040, S-041
- Cross-Epic: 无直接阻塞
