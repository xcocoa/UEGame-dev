# Observer Protocol (观察者协议)

一款 3D 潜行跟踪游戏原型，基于 Unreal Engine 4.26 开发，使用 Claude Code AI 辅助开发。

## 游戏概述

玩家扮演观察者，在程序化生成的城市中跟踪目标 NPC。保持安全距离、利用建筑掩护、避免被发现。

### 核心玩法

| 机制 | 规则 |
|------|------|
| 目标 | 在不被发现的前提下跟踪 NPC 累计 60 秒 |
| 有效距离 | 5-30 米（越近效率越高，但风险更大） |
| 检测 | NPC 视锥 ±45°，距离越近警觉上升越快 |
| 丢失 | 超过 30 米且 15 秒内未追回则失败 |

### 距离策略

| 距离 | 风险 | 跟踪效率 | 获胜时间 |
|------|------|---------|---------|
| 5-12m | 高 | ×2.0 | ~30 秒 |
| 12-22m | 中 | ×1.3 | ~46 秒 |
| 22-30m | 低 | ×0.8 | ~75 秒 |

## 技术栈

- **引擎**: Unreal Engine 4.26.2
- **语言**: C++ (30,000+ 行)
- **平台**: Android (arm64)
- **AI 辅助**: Claude Code (48 agent 协作架构)

## 项目结构

```
src/
├── Source/
│   ├── ObserverCore/        # 共享类型与接口
│   ├── PrototypeRuntime/    # 原型核心（GameMode, NPC, HUD, 场景生成）
│   ├── InputCamera/         # 玩家输入与相机系统
│   ├── AIBehavior/          # AI 行为树与巡逻
│   ├── StealthSystem/       # 潜行检测子系统
│   ├── UrbanEnvironment/    # 城市环境管理
│   ├── RunLoop/             # 游戏循环管理
│   ├── NarrativeSystem/     # 叙事系统
│   ├── ScoringSystem/       # 评分系统
│   ├── SaveSystem/          # 存档系统
│   └── UIHUD/               # UI 界面
├── Config/                  # 引擎配置
└── ObserverProtocol.uproject
```

## 构建与运行

### 环境要求

- Unreal Engine 4.26.2
- Android SDK (API 30) + NDK 21.4
- Android Build Tools 30.0.3

### Android 打包

1. 用 UE4 编辑器打开 `src/ObserverProtocol.uproject`
2. File → Package Project → Android (ETC2)
3. 安装 APK 到 arm64 设备

### 操控方式（移动端）

- **左摇杆**: 移动
- **右摇杆**: 旋转视角
- **触摸屏幕**: 游戏结束后重新开始

## 开发状态

- [x] 程序化城市生成（80×80m，随机建筑）
- [x] NPC 巡逻系统（碰撞避障）
- [x] 潜行检测机制（距离分级 + 视锥）
- [x] 跟踪计时（距离加权效率）
- [x] HUD 界面（检测条、距离、丢失倒计时）
- [x] Android arm64 部署
- [x] 触摸双摇杆输入
- [ ] NPC 警戒状态反应
- [ ] NavMesh 寻路
- [ ] 音效与音乐
- [ ] 多关卡 / Roguelite 循环

## License

MIT
