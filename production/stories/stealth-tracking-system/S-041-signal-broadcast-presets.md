# S-041: 信号广播和 DataAsset 预设

## Meta
- **Epic**: E-006 潜行跟踪系统
- **Type**: Logic
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S01 Section 6.2: S01 输出信号（OnDetectionLevelChanged, OnTrackingStateChanged, OnMissionFailed, OnMissionSuccess, OnNearDetection, OnSuspicionEvent）
- GDD S01 Section 7.2: 预设配置资产（DA_Stealth_Day_Tutorial, DA_Stealth_Day_Normal, DA_Stealth_Night_Normal, DA_Stealth_Dusk, DA_Stealth_Day_Hard）
- GDD S01 EC-07: 夜晚场景感知参数差异（D_max=12m, K_crowd_max=0.40）
- GDD S01 AC-12: 配置资产热切换
- GDD S01 Section 6.4: S12 预留接口（FAbilityStealthModifiers 中性占位）
- TR-ID: 无直接

## ADR Guidance
- ADR-002: 所有 Delegate 广播规则（阈值过滤 |delta|>0.005, 状态变化时）
- ADR-003: 多变体 DataAsset（Day/Night 参数切换）

## Control Manifest Rules
- Delegate 广播必须有阈值过滤（OnDetectionLevelChanged: |delta|>0.005）
- DataAsset 切换由 S05 RunConfig 中的 TimeOfDay + DifficultyLevel 驱动
- FAbilityStealthModifiers MVP 阶段返回中性值

## Description
实现信号广播层和预设资产系统：
1. Delegate 广播逻辑完整实现：
   - OnDetectionLevelChanged：每帧 |D_new - D_prev| > 0.005 时广播
   - OnTrackingStateChanged：状态枚举变化时广播（含 OldState + NewState）
   - OnMissionFailed：三条路径各自触发（DETECTED / TARGET_LOST / NOT_AT_SCENE）
   - OnMissionSuccess：任务成功时广播（TriggerID + DetectionLevel）
   - OnNearDetection：D 首次越过 0.80 且上升中广播一次
   - OnSuspicionEvent：上升状态转换时广播 FSuspicionEventData
2. 5 套预设 DataAsset 创建：
   - DA_Stealth_Day_Tutorial：R_base=0.15, T_lost_grace=60s, D_lost=50m
   - DA_Stealth_Day_Normal：所有默认值
   - DA_Stealth_Night_Normal：D_max=12m, K_crowd_max=0.40, R_recovery=0.18
   - DA_Stealth_Dusk：D_max=15m, K_crowd_max=0.55
   - DA_Stealth_Day_Hard：R_base=0.45, A_alert=3.0, T_lost_grace=15s
3. DataAsset 运行时切换逻辑：
   - 根据 RunConfig.TimeOfDay + DifficultyLevel 选择对应预设
   - 切换后下一帧立即使用新参数
4. S12 预留接口：FAbilityStealthModifiers 结构体（中性值占位）
5. 信号接收验证：确保 S08(HUD), S09(音频), S05(运行循环), S10(评分) 可正常订阅

## Acceptance Criteria
- [ ] AC-1: 加载 DA_Stealth_Day_Tutorial 后 R_base=0.15（AC-12）
- [ ] AC-2: 加载 DA_Stealth_Day_Normal 后 R_base=0.30（AC-12）
- [ ] AC-3: 运行时切换 DataAsset 后下一帧使用新参数（AC-12）
- [ ] AC-4: OnDetectionLevelChanged 在 D 变化 > 0.005 时广播
- [ ] AC-5: OnTrackingStateChanged 在状态变化时广播且包含正确的 OldState/NewState
- [ ] AC-6: OnNearDetection 在 D 首次越过 0.80 时广播恰好一次
- [ ] AC-7: DA_Stealth_Night_Normal 的 D_max=12m, K_crowd_max=0.40 正确加载
- [ ] AC-8: FAbilityStealthModifiers 返回中性值（倍率=1.0, 加成=0.0）且不影响计算结果
- [ ] AC-9: 所有 5 套预设在编辑器中可独立创建和编辑

## Test Evidence
- **Type**: Unit + Integration
- **Path**: tests/unit/stealth-tracking/config_asset_swap_test.cpp, tests/integration/stealth-tracking/delegate_broadcast_test.cpp

## Dependencies
- Blocked by: S-036（Delegate 声明）, S-037（检测计算驱动广播）, S-038（状态机驱动 OnTrackingStateChanged）, S-040（集成逻辑完成后才能全面验证广播时机）
- Blocks: 无直接阻塞（本 Story 是 E-006 的收尾打磨）
- Cross-Epic: E-004 S-026（TimeOfDay 状态决定加载哪个 DataAsset 预设）
