# S-026: 昼夜系统 (DAY/NIGHT 预设切换)

## Meta
- **Epic**: E-004 城市环境系统
- **Type**: Logic
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S06 Section 3.4.1: ETimeOfDay 枚举（DAY/NIGHT）— 静态每关卡
- GDD S06 Section 3.4.2: 时间系统初始化流程（ApplyTimeOfDayPreset 5 步骤）
- GDD S06 Section 7.4: 昼夜光照参数（Day/Night DirLight、SkyLight、StreetLight）
- GDD S06 EC-08: 未收到 S05 TimeOfDay 时默认 DAY
- GDD S06 EC-09: 夜晚场景无 PointLight 时编辑器 Validation 警告
- GDD S06 AC-TOD-01 ~ AC-TOD-04: 昼夜时间系统验收标准
- TR-ID: 无直接

## ADR Guidance
- ADR-002: OnTimeOfDaySet Delegate 广播给 S09 音频系统
- ADR-003: UTimeOfDayConfig DataAsset 存储光照参数
- ADR-005: S06 在 BeginPlay 读取 S05 的 CurrentRunConfig 获取 TimeOfDay

## Control Manifest Rules
- TimeOfDay 状态由 S05 RunConfig 驱动，S06 仅执行和广播
- OnTimeOfDaySet Delegate 是其他系统获取时间状态的唯一信号源

## Description
实现昼夜时间子系统：
1. ApplyTimeOfDayPreset(ETimeOfDay) 函数完整实现：
   - 设置 DirectionalLight 和 SkyLight 强度/颜色
   - 遍历场景 PointLight Actor，按时间状态设置 Visibility
   - 遍历 ACoverPointActor，IsNightOnly 点在白天设为 INVALID、夜晚设为 IDLE
   - 遍历 ACrowdZoneActor，按时间系数调整 NPC 生成数量
2. OnTimeOfDaySet(ETimeOfDay) Delegate 广播
3. UTimeOfDayConfig DataAsset 完整实现（所有光照参数）
4. Fallback 逻辑：S05 未提供时默认 DAY + Warning 日志（EC-08）
5. 编辑器 Validation 检查（夜晚场景无灯光警告）

## Acceptance Criteria
- [ ] AC-1: DAY 模式启动后 DirectionalLight 强度约 3.0，路灯不可见，SHADOW_ZONE=INVALID（AC-TOD-01）
- [ ] AC-2: NIGHT 模式启动后 DirectionalLight 强度约 0.05，路灯可见，SHADOW_ZONE=IDLE（AC-TOD-02）
- [ ] AC-3: NIGHT 模式下 OnTimeOfDaySet(NIGHT) 事件被正确广播（AC-TOD-03）
- [ ] AC-4: S05 延迟提供 TimeOfDay 时，S06 默认 DAY 并记录 Warning（AC-TOD-04）
- [ ] AC-5: UTimeOfDayConfig DataAsset 所有字段可在编辑器中调整

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/urban-environment/time_of_day_test.cpp

## Dependencies
- Blocked by: S-022（AUrbanLevelManager 骨架）, E-003 RunLoop（CurrentRunConfig 提供 TimeOfDay）
- Blocks: S-024（SHADOW_ZONE 类型依赖 TimeOfDay 状态判定）
- Cross-Epic: 无直接阻塞，但 E-006 S-041 的 DataAsset 预设（Day/Night）需要本 Story 的 TimeOfDay 状态
