# S-031: AI 感知系统 (视觉+听觉+个人空间)

## Meta
- **Epic**: E-005 角色 AI 行为系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- GDD S02 Section 3.3: 感知系统完整设计
- GDD S02 Section 3.3.1: 三个感知区域（主视野 FOV / 周边视觉 / 后方盲区）+ 个人空间
- GDD S02 Section 3.3.2: 视觉感知参数（按 AIState 动态变化 FOVHalfAngle, VisualRange）
- GDD S02 Section 3.3.3: 听觉感知参数（按 AIState 动态变化 HearingRadius）+ SoundIntensity
- GDD S02 Section 3.3.4: 个人空间检测（PersonalSpaceRadius=250cm，无视 FOV）
- GDD S02 Section 4.1: PerceptionScore 完整公式（V_score + A_score + P_score）
- GDD S02 Section 4.1.1: 视觉得分 V_score（DF × M_vis × C_vis × ZoneFactor）
- GDD S02 Section 4.1.2: 个人空间得分 P_score（1.0 - d/R_ps）
- GDD S02 Section 4.1.3: 听觉得分 A_score（HF × SI）
- GDD S02 AC-02: 视觉感知检测准确性
- GDD S02 AC-03: 听觉感知检测准确性
- GDD S02 AC-04: 个人空间感知
- TR-ID: 无直接

## ADR Guidance
- ADR-006: S02 的 AlertLevel 由自身感知系统驱动，不直接读取 S01 的 DetectionLevel

## Control Manifest Rules
- S02 使用 UE4 原生 UAIPerceptionComponent
- 感知参数随 AIState 动态切换（通过 DataAsset 查表）
- S02 禁止直接持有 S01 组件引用

## Description
实现 AI 感知子系统（SVC_PerceptionUpdate 内部逻辑）：
1. UAIPerceptionComponent 配置：UAISenseConfig_Sight + UAISenseConfig_Hearing
2. 视觉感知参数动态切换：按当前 AIState 从 UDA_AIParameters 读取 FOVHalfAngle, VisualRange
3. 三区域判断逻辑：主视野(ZF=1.0) / 周边视觉(ZF=0.35) / 后方盲区(ZF=0)
4. V_score 计算：距离衰减(DF=sqrt) × 移动修正(M_vis) × 遮挡修正(C_vis) × ZoneFactor
5. A_score 计算：距离衰减(HF=线性) × SoundIntensity
6. P_score 计算：1.0 - d/PersonalSpaceRadius（距离<R_ps 时触发，无视 FOV）
7. PerceptionScore 合成：max(V_score, P_score) + A_score
8. SVC_PerceptionUpdate 完整实现：每 0.05s 计算 PerceptionScore，更新 Blackboard Keys
9. 听觉感知参数动态切换：HearingRadius 按 AIState 查表

## Acceptance Criteria
- [ ] AC-1: 主视野内 10m 步行无遮挡 V_score 在 [0.45, 0.65]（AC-02）
- [ ] AC-2: FOV 边界(theta=theta_fov) V_score 与主视野同距离差 <= 5%（AC-02）
- [ ] AC-3: 周边视觉区 V_score <= 主视野同距离 40%（AC-02）
- [ ] AC-4: 盲区(theta>theta_peri) V_score = 0.0（AC-02）
- [ ] AC-5: 完全遮挡(C_vis=0) V_score = 0.0（AC-02）
- [ ] AC-6: 超出 VisualRange V_score = 0.0（AC-02）
- [ ] AC-7: 玩家奔跑(SI=1.0) 在 HearingRadius 50% 处 A_score 在 [0.45, 0.55]（AC-03）
- [ ] AC-8: 玩家静止(SI=0) A_score = 0.0（AC-03）
- [ ] AC-9: 玩家后方 1.0m P_score > 0.5（AC-04）
- [ ] AC-10: 玩家恰在 PersonalSpaceRadius 边界 P_score 约 0（AC-04）

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/character-ai/visual_perception_score_test.cpp, tests/unit/character-ai/auditory_perception_score_test.cpp, tests/unit/character-ai/personal_space_detection_test.cpp

## Dependencies
- Blocked by: S-029（ATargetCharacter + UAIController_Target）, S-030（SVC_PerceptionUpdate Service 骨架）
- Blocks: S-032（AlertLevel 累积依赖 PerceptionScore 输入）
- Cross-Epic: 无直接阻塞，但 S01 间接通过 UE4 MakeNoise 触发本系统听觉回调
