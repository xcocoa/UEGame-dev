# S-024: 隐蔽点系统 (6 种类型 + 方向性遮蔽)

## Meta
- **Epic**: E-004 城市环境系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- GDD S06 Section 3.2: 隐蔽点系统完整设计
- GDD S06 Section 3.2.1: ECoverPointType 6 种类型（WALL_CORNER, LOW_WALL, DOORWAY_ALCOVE, LARGE_OBJECT, CROWD_ZONE, SHADOW_ZONE）
- GDD S06 Section 3.2.2: FCoverPointData 数据结构（CoverDirections, CoverArcHalfAngle, BaseOcclusionRating 等）
- GDD S06 Section 3.2.3: 隐蔽点状态机（IDLE, CANDIDATE, OCCUPIED, BLOCKED, INVALID）
- GDD S06 Section 3.2.4: 方向性遮蔽（Directional Occlusion）规则
- GDD S06 Section 4.3: EffectiveOcclusion 计算公式（含方向判断 + 姿态 + 迟滞）
- GDD S06 Section 4.5: QueryBestCoverPoint 评分公式
- GDD S06 AC-COV-01 ~ AC-COV-10: 隐蔽点系统验收标准
- TR-ID: 无直接（被 S01 的 F_cover 消费）

## ADR Guidance
- ADR-003: UCoverSystemConfig DataAsset 存储所有隐蔽点参数（遮蔽率、半径、角度等）
- ADR-004: ECoverType, FCoverPointData 定义在 ObserverCore

## Control Manifest Rules
- S01 通过 GetOccupiedCoverPoint() 和 QueryBestCoverPoint() 读取遮蔽数据
- S06 是隐蔽点数据的唯一写入者

## Description
实现完整的隐蔽点子系统：
1. ACoverPointActor 实现：编辑器可放置，包含 FCoverPointData、CoverDirections 可视化 Gizmo
2. 6 种隐蔽点类型逻辑：各类型的基础遮蔽率、站立/蹲伏差异、夜晚专属判定
3. 隐蔽点状态机：IDLE/CANDIDATE/OCCUPIED/BLOCKED/INVALID 5 状态转换
4. 方向性遮蔽计算：CoverDirections + CoverArcHalfAngle 扇区判断
5. EffectiveOcclusion 输出：含 LOW_WALL 特殊处理、SHADOW_ZONE 昼夜处理、5deg 方向迟滞
6. 平滑插值：遮蔽率切换 0.3s Lerp（EC-03）
7. QueryBestCoverPoint() 接口：遮蔽×0.6 + 距离×0.3 + 方向×0.1 评分
8. GetOccupiedCoverPoint() 接口：多重叠时取最高 EffectiveOcclusion（EC-01）
9. CoverPointRegistry 注册逻辑

## Acceptance Criteria
- [ ] AC-1: WALL_CORNER 在 CoverDirection 扇区内 EffectiveOcclusion >= 0.85（AC-COV-01）
- [ ] AC-2: 同 WALL_CORNER 扇区外(>65deg) EffectiveOcclusion = 0.0（AC-COV-02）
- [ ] AC-3: LOW_WALL 站立时 EffectiveOcclusion <= 0.15（AC-COV-03）
- [ ] AC-4: LOW_WALL 蹲伏时 EffectiveOcclusion >= 0.70（AC-COV-04）
- [ ] AC-5: 白天 SHADOW_ZONE 返回 EffectiveOcclusion=0.0 且状态=INVALID（AC-COV-05）
- [ ] AC-6: 夜晚 SHADOW_ZONE 返回 EffectiveOcclusion>=0.50 且状态=IDLE（AC-COV-06）
- [ ] AC-7: 两个重叠隐蔽点取 BaseOcclusionRating 更高者（AC-COV-07）
- [ ] AC-8: 方向临界区来回 10 次不发生逐帧跳变（5deg 迟滞生效）（AC-COV-08）
- [ ] AC-9: QueryBestCoverPoint 在 5 个候选中返回最高分且调用 < 0.5ms（AC-COV-09）
- [ ] AC-10: QueryBestCoverPoint 无候选时返回 nullptr 不崩溃（AC-COV-10）

## Test Evidence
- **Type**: Integration + Unit
- **Path**: tests/unit/urban-environment/cover_point_occlusion_test.cpp, tests/integration/urban-environment/cover_system_integration_test.cpp

## Dependencies
- Blocked by: S-022（AUrbanLevelManager 骨架）, S-026（SHADOW_ZONE 依赖 TimeOfDay 状态）
- Blocks: S-028（S01 空间查询接口依赖本 Story）
- Cross-Epic: E-006 S-037 的 F_cover 因子直接消费本 Story 的 EffectiveOcclusion 输出
