# S-020: Cover 附着和 Dodge 系统

## Meta
- **Epic**: E-009 Input & Camera System
- **Type**: Logic
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S07-004: Dodge: 150cm, 0.4s, 1.5s cooldown, 不改变 MovementState
- TR-S07-003: CoverAttach 在 RUN 中被阻断
- TR-S07-001: COVER 为 5 状态之一，有明确进入/离开条件

## ADR Guidance
- ADR-002: OnDodgeTriggered Delegate (S09 订阅音效)
- ADR-003: DodgeDistance/Duration/Cooldown, CoverSnapDistance/TransitionTime 来自 DataAsset

## Control Manifest Rules
- G-05: OnDodgeTriggered 通过事件总线广播
- G-09: 闪躲和 Cover 参数来自 DataAsset
- S07-01: 每帧预算不超过 0.5ms
- S07-02: 输入映射来自 DataAsset
- F-04: Foundation 层不反向依赖 Core 层
- N-15: 禁止硬编码 DodgeDistance/DodgeCooldown 等

## Description
实现两个密切相关的战术机动系统：

### Cover 附着系统（GDD §3.4）

#### CoverAttachmentHandler 组件
1. 每帧轮询 S06.GetNearestCandidateCoverPoint(PlayerPos, CoverSnapDistance=75cm)
2. 结果非空时设置 bHasCandidateCoverPoint = true（S08 读取显示 UI 提示）
3. 玩家按 CoverAttach 时的处理：
   - 当前 RUN: 忽略（GDD EC-01）
   - 当前 COVER: 离开隐蔽点 → 切换到 WALK
   - 当前 WALK/CROUCH 且有候选点:
     a. 锁定移动输入
     b. 线性插值移动到 SnapTarget（CoverTransitionTime=0.3s）
     c. SnapTarget = CoverPoint.WorldPosition + CoverNormal × CapsuleRadius
     d. 过渡完成后 MovementState = COVER
4. 附着期间 MovementState 冻结上报（防止过渡中误判，GDD EC-02）

#### Cover 状态行为
5. 横向移动锁定为墙面切线方向（V_cover=100cm/s）
6. 垂直墙面方向的输入被忽略
7. 到达隐蔽点碰撞体边缘时自动停止

#### 离开条件
8. 再次按 CoverAttach / 向远离墙方向推杆 / 隐蔽点变为 INVALID

### Dodge 闪躲系统（GDD §3.5）

#### DodgeHandler 组件
1. 可用状态：WALK, CROUCH
2. 不可用状态：RUN, COVER（COVER 时 Dodge 等同于离开掩体）
3. 闪躲方向：
   - 有方向输入: Normalize(InputVector)
   - 无方向输入: -PlayerForwardVector (向后闪)
4. 物理实现：UCharacterMovementComponent::Launch(DodgeDirection × DodgeSpeed)
   - DodgeSpeed = DodgeDistance / DodgeDuration = 150/0.4 = 375 cm/s
5. 冷却系统：
   - DodgeCooldown = 1.5s（从闪躲开始计时）
   - 冷却期间输入忽略（不排队）
   - GetDodgeCooldownRemaining() 接口
6. 输入锁定：闪躲动画 0.4s + 恢复 0.3s 期间移动输入被锁定
7. 碰壁处理：角色被墙体截断停止，冷却照常

#### 事件广播
8. OnDodgeTriggered Delegate（S09 订阅播放音效）
9. Dodge 不改变 MovementState（保持触发前状态）

## Acceptance Criteria
- [ ] AC-1: WALK 状态按 E，在候选 Cover 点 75cm 内时触发附着，0.3s 后 MovementState = COVER
- [ ] AC-2: RUN 状态按 E 无反应（即使在候选点范围内）
- [ ] AC-3: COVER 状态按 E 离开隐蔽点，MovementState = WALK
- [ ] AC-4: Cover 过渡动画期间 GetMovementState() 返回过渡前状态（非 COVER）
- [ ] AC-5: COVER 状态横向移动只沿墙面方向，速度 ≈ 100cm/s
- [ ] AC-6: WALK 状态按 Space 触发闪躲，位移约 150cm（±20cm 碰撞允许）
- [ ] AC-7: 闪躲后 GetDodgeCooldownRemaining() > 0，冷却期间再按 Space 无效
- [ ] AC-8: 冷却 1.5s 结束后可再次闪躲
- [ ] AC-9: 无方向输入时闪躲方向为角色后方
- [ ] AC-10: OnDodgeTriggered 在每次成功闪躲时广播一次
- [ ] AC-11: RUN 状态不可闪躲；COVER 状态按 Space 等同于离开掩体
- [ ] AC-12: HasCandidateCoverPoint() 接口准确反映是否有可附着的隐蔽点

## Test Evidence
- **Type**: Unit + Manual
- **Path**: tests/unit/input/dodge_cooldown_test.cpp, production/qa/evidence/input-camera-ac03-[date].png

## Dependencies
- Blocked by: S-017 (模块骨架), S-018 (状态机 COVER 状态入口/出口)
- Blocks: S-021 (接口输出依赖 Cover/Dodge 功能完整)
