# S-019: SpringArm 相机系统和 FOV 动态

## Meta
- **Epic**: E-009 Input & Camera System
- **Type**: Logic
- **Priority**: P0
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S07-005: SpringArm 相机: 非对称 retract (600cm/s) / extend (200cm/s), min 50cm
- TR-S07-006: FOV: 80deg normal, 90deg run, Lerp speed 4.0/s
- TR-S07-007: LookBehind: 180deg flip in 0.2s, movement continues, camera input blocked

## ADR Guidance
- ADR-003: 所有相机参数（ArmLength, FOV, LerpSpeed 等）来自 UInputCameraConfig DataAsset

## Control Manifest Rules
- G-09: 相机参数来自 DataAsset
- S07-01: 每帧预算不超过 0.5ms
- S07-04: 相机参数（FOV、灵敏度、平滑系数）来自 DataAsset
- F-03: S07 每帧预算 0.5ms
- N-15: 禁止硬编码 FOV、弹簧臂长度等数值

## Description
实现完整的第三人称相机系统：

### SpringArm 基础配置（GDD §3.6.1）
1. USpringArmComponent 挂载于角色根部
2. 基础弹簧臂长度按状态切换：Stand=300cm, Crouch=260cm, Cover=220cm
3. 肩部偏移 40cm（右肩视角）
4. 高度偏移按状态切换：Stand=80cm, Crouch=50cm, Cover=40cm
5. 碰撞启用，最小弹簧臂 50cm

### 非对称缩放/伸展（GDD §4.2）
1. 遇障碍收缩速度 RetractSpeed = 600cm/s（快速避免穿模）
2. 障碍消失伸展速度 ExtendSpeed = 200cm/s（慢速避免突兀弹出）
3. 实现自定义 Tick 逻辑覆盖默认弹簧臂插值行为

### 相机高度平滑（GDD §4.3）
1. 状态切换时高度偏移使用 Lerp 插值（CameraHeightLerpSpeed = 5.0）
2. 避免状态切换时相机突然跳变

### FOV 动态变化（GDD §4.4）
1. RUN 状态：FOV = 90deg
2. 其他状态：FOV = 80deg
3. 使用 Lerp 平滑插值，速率 FOV_LerpSpeed = 4.0/s
4. 避免 FOV 跳变

### 相机旋转（GDD §3.6.2）
1. 鼠标：即时响应 Yaw/Pitch
2. 手柄：右摇杆速率控制（Gamepad_CameraYawRate=120, PitchRate=60）
3. Pitch 限制：上限 +45deg，下限 -30deg
4. 自动回正（GDD §4.5）：停止相机输入 T_autoReturn 秒后缓慢回正

### LookBehind 回望（GDD §3.6.2）
1. 按住 LookBehind 键：相机 Yaw 补偿 180deg
2. 过渡时间 LookBehindTransitionTime = 0.2s（Lerp）
3. 期间移动输入正常生效（视角与移动方向脱耦）
4. 期间相机手动旋转被阻断
5. 松开后以相同速率回到正常朝向

### 极端情况处理（GDD EC-03）
1. 极窄空间（双侧墙体）：弹簧臂压缩至 CameraMinArmLength
2. 若仍穿模：切换为俯视模式

## Acceptance Criteria
- [ ] AC-1: WALK 状态 FOV = 80deg (±2deg)，RUN 状态 FOV = 90deg (±2deg)
- [ ] AC-2: FOV 切换过渡平滑（无瞬间跳变），约 0.5s 内完成 95% 过渡
- [ ] AC-3: 相机遇墙体收缩速度 ≥ 500cm/s（快速不穿模）
- [ ] AC-4: 障碍消失后伸展速度 ≤ 250cm/s（慢速不突兀）
- [ ] AC-5: 弹簧臂长度永远 >= CameraMinArmLength (50cm)
- [ ] AC-6: 按住 LookBehind 后 0.2s 内相机翻转 180deg，移动方向不受影响
- [ ] AC-7: LookBehind 期间右摇杆/鼠标旋转输入被忽略
- [ ] AC-8: 松开 LookBehind 后 0.2s 内相机平滑回到正常朝向
- [ ] AC-9: Pitch 限制生效：不超过 +45deg / -30deg
- [ ] AC-10: 手柄相机旋转速度与 DataAsset 配置一致（120deg/s 水平，60deg/s 垂直）

## Test Evidence
- **Type**: Manual
- **Path**: production/qa/evidence/input-camera-ac08-[date].png, production/qa/evidence/input-camera-ac09-[date].png

## Dependencies
- Blocked by: S-017 (模块骨架), S-018 (MovementState 驱动 FOV/高度切换)
- Blocks: S-021 (接口输出依赖相机 Transform)
