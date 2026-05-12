# S-034: 路人 NPC 人群代理 (Detour Crowd)

## Meta
- **Epic**: E-005 角色 AI 行为系统
- **Type**: Logic
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S02 Section 3.6: 路人 NPC 行为完整设计
- GDD S02 Section 3.6.1: 系统定位 — 无感知能力，不参与跟踪检测
- GDD S02 Section 3.6.2: UE4 Detour Crowd 实现（ADetourCrowdAIController, UCrowdManager, SpawnVolume, 对象池）
- GDD S02 Section 3.6.3: 行为类型（PASSERBY_WALKING 70%, PASSERBY_STANDING 15%, PASSERBY_SITTING 15%）
- GDD S02 Section 3.6.4: 人群密度上报（每 0.5s 更新位置列表 → S06 更新 CrowdDensityMap）
- GDD S02 Section 3.6.5: MVP 限制（无感知，不与目标交互，MaxCrowdAgents=30）
- GDD S02 AC-08: 路人 NPC 基础行为（避让、停留、无穿模）
- TR-ID: 无直接

## ADR Guidance
- ADR-003: UCrowdConfig（来自 S06）控制人群总数和 LOD 参数

## Control Manifest Rules
- UCrowdManager 是关卡级 Actor，非模块级组件
- 路人 NPC 位置数据由 UCrowdManager 汇报给 S06 的 CrowdDensityGrid
- 路人 NPC 碰撞通道为 WorldDynamic，LOS 射线忽略路人

## Description
实现路人 NPC 人群代理系统：
1. UCrowdManager Actor 实现：管理 NPC 生成/回收/对象池
2. ADetourCrowdAIController 配置：UE4 内置 Detour Crowd 代理
3. 路人 NPC 行为分配：按比例分配 Walking/Standing/Sitting
4. Walking NPC：沿 Spline 路径移动，到达边界时回收复用
5. Standing NPC：在 S06 InterestPoints 附近停留 [5,30]s
6. Sitting NPC：在 BENCH 类型兴趣点停留 [30,120]s
7. 人群密度上报：每 0.5s 将 NPC 位置列表发送给 S06 CrowdDensityGrid
8. 对象池管理：NPC 离开关卡边界时回收，需要时重新激活
9. MaxCrowdAgents=30 硬限制

## Acceptance Criteria
- [ ] AC-1: MaxCrowdAgents=30 时关卡中实际存在 20-30 个路人 NPC（AC-08）
- [ ] AC-2: 路人 NPC 行进中相互避让无穿模（随机观察 10 对）（AC-08）
- [ ] AC-3: 路人 NPC 与目标角色不穿模（AC-08）
- [ ] AC-4: Standing NPC 在 InterestPoint 停留超过 StandingDuration_Min 后再移动（AC-08）
- [ ] AC-5: 每 0.5s 密度上报后 S06 CrowdDensityGrid 数据更新正确
- [ ] AC-6: NPC 离开关卡边界时被回收到对象池，总数不超过 MaxCrowdAgents
- [ ] AC-7: Walking/Standing/Sitting 行为比例约为 70%/15%/15% (±5%)

## Test Evidence
- **Type**: Integration (Advisory — 手动测试 + 截图)
- **Path**: production/qa/evidence/AC08_CrowdBehavior_[date].png

## Dependencies
- Blocked by: S-029（AIBehavior 模块骨架）
- Blocks: 无直接阻塞
- Cross-Epic: E-004 S-025（CrowdDensityGrid 接收密度上报）, E-004 S-027（InterestPoints 提供停留目标）
