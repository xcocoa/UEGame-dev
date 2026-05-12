# Game Concept: Observer Protocol (观察者协议)

*Created: 2026-04-29*
*Status: Draft*

---

## Elevator Pitch

> 一款带有 roguelite 结构的 3D 潜行模拟游戏。你在写实风格的现代都市中跟踪目标角色，
> 每次运行推进一条角色故事线的进度，通过反复的紧张潜行任务逐步拼凑出每个角色的完整
> 秘密，最终揭开编织所有人命运的全局叙事。

---

## Core Identity

| Aspect | Detail |
| ---- | ---- |
| **Genre** | 潜行模拟 + Roguelite + 叙事冒险 |
| **Platform** | PC / Mac / Mobile (iOS & Android) |
| **Target Audience** | 18-35 岁，喜欢角色驱动剧情、潜行玩法、成人向互动体验的中核玩家 |
| **Player Count** | 单人 |
| **Session Length** | 30-60 分钟（一次完整运行） |
| **Monetization** | 买断制 / DLC 扩展角色包 |
| **Estimated Scope** | 大型（10-14 个月，独立开发） |
| **Comparable Titles** | 尾行 (Biko) 系列、Agent17、Hitman (WOA)、Hades |

---

## Core Fantasy

你是都市中的隐形观察者 —— 一个掌握跟踪技术的专家。你潜伏在人群中、躲在
建筑阴影里、利用城市的每一个角落接近你的目标。每个目标都有不为人知的秘密
生活，而你通过一次次耐心的跟踪，逐步揭开他们的真实面目。

这不是暴力游戏，而是一场智力与耐心的博弈 —— 你能多近地观察而不被发现？
你能发现多少隐藏在日常表面下的故事？

---

## Unique Hook

像 Hitman 一样的城市沙盒潜行关卡，**AND ALSO** 像 Agent17 一样的深度
角色故事线，通过 Hades 式的 roguelite 循环串联 —— 每次运行都推进叙事，
失败不是惩罚而是新的发现。

---

## Player Experience Analysis (MDA Framework)

### Target Aesthetics (What the player FEELS)

| Aesthetic | Priority | How We Deliver It |
| ---- | ---- | ---- |
| **Sensation** (sensory pleasure) | 2 | 写实城市环境、角色细节、紧张时的心跳音效反馈 |
| **Fantasy** (make-believe, role-playing) | 1 | 成为终极都市观察者/跟踪者的身份代入 |
| **Narrative** (drama, story arc) | 1 | 多角色多章节的深度故事线，分支走向 |
| **Challenge** (obstacle course, mastery) | 3 | 潜行技巧精通、完美无发现评价 |
| **Fellowship** (social connection) | N/A | 单人体验 |
| **Discovery** (exploration, secrets) | 2 | 每次运行发现新剧情/路径/角色行为 |
| **Expression** (self-expression, creativity) | 3 | 深度角色外观自定义 |
| **Submission** (relaxation, comfort zone) | N/A | 非休闲游戏 |

### Key Dynamics (Emergent player behaviors)

- 玩家会主动规划最优跟踪路线，记忆目标的行动模式
- 玩家会重复运行同一章节来探索不同的剧情分支
- 玩家会花时间自定义角色外观来增强代入感
- 玩家会在不同目标角色之间切换，试图找到全局叙事线索

### Core Mechanics (Systems we build)

1. **潜行跟踪系统** — 距离控制、视线检测、隐蔽点利用、被发现度计量
2. **角色 AI 行为系统** — 目标角色的日程/路线/反应/突发行为
3. **分支叙事系统** — 多角色多章节多结局的故事管理引擎
4. **角色自定义系统** — 外观/服装/配件的深度定制（基于 MetaHuman）
5. **运行循环管理** — 进度保存、解锁系统、章节推进逻辑

---

## Player Motivation Profile

### Primary Psychological Needs Served

| Need | How This Game Satisfies It | Strength |
| ---- | ---- | ---- |
| **Autonomy** (freedom, meaningful choice) | 选择追踪哪个角色、选择接近方式、选择剧情分支走向 | Core |
| **Competence** (mastery, skill growth) | 潜行技巧提升、掌握目标规律、完美评价追求 | Core |
| **Relatedness** (connection, belonging) | 深入了解每个角色的故事、与角色建立情感连接 | Supporting |

### Player Type Appeal (Bartle Taxonomy)

- [x] **Explorers** (discovery, understanding systems, finding secrets) — 探索剧情分支、发现隐藏故事线、解锁新区域
- [x] **Achievers** (goal completion, collection, progression) — 全角色通关、完美潜行评价、全结局收集
- [ ] **Socializers** (relationships, cooperation, community) — 单人游戏，不适用
- [ ] **Killers/Competitors** (domination, PvP, leaderboards) — 非竞技游戏

### Flow State Design

- **Onboarding curve**: 第一章教程 —— 通过简单的跟踪任务教会基础操作，目标行为简单可预测
- **Difficulty scaling**: 后续章节目标更警觉、路线更复杂、城市更拥挤、突发事件更多
- **Feedback clarity**: 被发现度仪表、任务评价（S/A/B/C）、章节进度可视化
- **Recovery from failure**: 被发现 = 任务失败但保留本次观察的信息收集进度，可立即重试

---

## Core Loop

### Moment-to-Moment (30 seconds)
在 3D 城市街道中实时跟踪目标：控制距离（太近被发现/太远丢失）、利用人群和
障碍物隐蔽、读取目标肢体语言判断注意力方向、在"差点被发现"的瞬间做出
即时反应（闪躲/装作路人/钻入隐蔽点）。

### Short-Term (5-15 minutes)
一次跟踪任务：从出发点跟踪目标到达关键地点。途中遭遇 2-3 个紧张时刻
（目标回头、进入狭窄区域、与他人交谈迫使你等待）。到达目的地后触发剧情节点，
做出影响故事走向的选择。

### Session-Level (30-120 minutes)
一次完整运行 = 选择目标角色 → 完成 3-5 个跟踪任务段 → 推进该角色故事一章。
运行结束获得：新剧情内容、新能力/道具解锁、新区域开放、角色关系网信息。
自然停止点：一章故事完结。钩子：下一章悬念预告。

### Long-Term Progression
- 5-8 个目标角色各有 3-5 章完整故事线
- 能力树：伪装技巧、监控工具、社交能力
- 区域逐步开放：从单一街区到完整城市
- 全局叙事：所有角色故事线交汇的真结局
- 最终目标：全角色通关 + 解锁隐藏真相

### Retention Hooks
- **Curiosity**: 每章结尾的剧情悬念、未解锁的角色故事、隐藏的全局叙事线索
- **Investment**: 已推进的角色故事进度、解锁的能力和区域
- **Social**: N/A（单人体验）
- **Mastery**: 更高的潜行评价、更难的挑战关卡、速通记录

---

## Game Pillars

### Pillar 1: 紧张潜行体验
每一次跟踪都是紧绷的猫鼠游戏 —— 距离控制、视线管理、时机把握构成持续的紧张感。

*Design test*: 如果我们在"更容易的跟踪"和"更刺激的跟踪"之间犹豫，这个支柱说我们选择**更刺激的**。

### Pillar 2: 角色驱动叙事
每个目标角色拥有完整的多章故事线，剧情选择真正改变走向。故事不是装饰，是核心奖励。

*Design test*: 如果我们在"增加一个新玩法系统"和"增加一条角色故事线"之间犹豫，这个支柱说我们选择**故事线**。

### Pillar 3: 循环中的发现
每次运行都应该让玩家发现新东西 —— 新剧情、新路径、新角色行为。重复感是死敌。

*Design test*: 如果我们在"打磨现有内容的流畅度"和"增加新的随机变量/发现"之间犹豫，这个支柱说我们选择**新发现**。

### Pillar 4: 角色自定义深度
玩家角色和目标角色都应该有高度的外观/性格自定义空间，满足表达欲。

*Design test*: 如果我们在"标准化角色形象便于剧情"和"让玩家深度自定义"之间犹豫，这个支柱说我们选择**自定义**。

### Anti-Pillars (What This Game Is NOT)

- **NOT 开放世界沙盒**: 不做无目标的自由漫游。每次运行都有明确的任务和叙事方向。保护"循环中的发现"支柱。
- **NOT 动作游戏**: 不做战斗系统、追逐战。被发现 = 任务失败，不是战斗开始。保护"紧张潜行"支柱。
- **NOT 社交模拟器**: 不做聊天/约会养成的数值堆砌。互动服务于叙事推进，不是数值游戏。保护"角色驱动叙事"支柱。

---

## Visual Identity Anchor

| 维度 | 定义 |
|------|------|
| **视觉方向** | 都市写实主义 (Urban Realism) |
| **核心视觉规则** | 一切视觉元素服务于"真实都市中的隐秘观察者"这一幻想 |

**支撑原则：**
1. **光影即叙事** — 利用城市自然光影（晨昏/夜晚/霓虹）传达情绪和紧张感。设计测试：如果一个场景不能通过光影变化暗示危险/安全，重新设计布光。
2. **人群即环境** — 路人不是装饰而是潜行系统的核心视觉元素。设计测试：玩家能否一眼区分"可用于隐蔽的人群"和"稀疏区域"。
3. **角色即焦点** — 目标角色的视觉设计必须在人群中可辨识但不突兀。设计测试：目标在 15 米距离内是否可识别但不过于夸张。

**色彩哲学**：日常城市色调为主基调（灰蓝、暖白），目标角色通过微妙的色彩对比（服装色调略暖于环境）实现视觉引导。紧张时刻通过色调微调（偏冷/偏暗）传达压迫感。

---

## Inspiration and References

| Reference | What We Take From It | What We Do Differently | Why It Matters |
| ---- | ---- | ---- | ---- |
| 尾行 (Biko) 系列 | 3D 城市跟踪的核心游戏循环 | 现代化画质 + 深度剧情 + roguelite 结构 | 验证核心玩法 20 年来持续有吸引力 |
| Agent17 | 多角色多分支的深度叙事结构 | 潜行玩法替代 VN 式文字推进 | 验证角色故事线驱动的高可重玩性 |
| Hitman (WOA) | 城市沙盒中的目标追踪、路线设计 | 观察而非暗杀、叙事而非挑战优先 | 验证单目标追踪循环的持久吸引力 |
| Hades | Roguelite 循环与碎片化叙事的完美结合 | 固定角色故事线替代随机叙事碎片 | 验证"失败也推进剧情"的结构可行 |

**Non-game inspirations**: 城市题材电影的跟踪镜头语言（如《窃听风暴》的紧张观察感）；侦探/悬疑类剧集的叙事节奏（每集揭示一层秘密）；都市摄影的光影美学。

---

## Target Player Profile

| Attribute | Detail |
| ---- | ---- |
| **Age range** | 18-35 |
| **Gaming experience** | 中核 (Mid-core) |
| **Time availability** | 每次 30-60 分钟，工作日晚间或周末 |
| **Platform preference** | PC 为主，移动端为辅 |
| **Current games they play** | Agent17, HoneySelect, RoomGirl, Hitman |
| **What they're looking for** | 尾行系列的现代继承者 —— 跟踪玩法 + 深度剧情 + 高画质角色 |
| **What would turn them away** | 肤浅的剧情、粗糙的画面、过于困难的挑战门槛、无内容的重复 |

---

## Technical Considerations

| Consideration | Assessment |
| ---- | ---- |
| **Recommended Engine** | Unreal Engine 4.26.2（原型验证阶段）→ Unreal Engine 5.7（生产阶段，MetaHuman/Nanite/Lumen） |
| **Key Technical Challenges** | NPC AI 行为系统（路线/警觉度/反应）、城市环境性能优化（特别是移动端）、MetaHuman 自定义流水线、分支叙事管理 |
| **Art Style** | 3D 写实 (Photorealistic) |
| **Art Pipeline Complexity** | 高 —— MetaHuman 定制、写实城市环境、动画系统 |
| **Audio Needs** | 中等偏高 —— 环境音效层次、紧张音乐系统、角色语音 |
| **Networking** | 无（单人离线） |
| **Content Volume** | 3-5 个城市区域、5-8 个目标角色、15-40 个任务关卡、预计 20-40 小时完整体验 |
| **Procedural Systems** | 半程序化 —— NPC 路线/行为有随机变量，环境人群程序生成，核心关卡手工设计 |

---

## Risks and Open Questions

### Design Risks
- Roguelite 循环与固定叙事的矛盾 —— "章节进度永久保留"能否既保持紧张感又不让重复感过强
- 潜行系统的难度曲线 —— 太容易无聊，太难挫败感强

### Technical Risks
- UE5 写实画质在移动端的性能表现 —— 可能需要大幅降级或延后移动版本
- MetaHuman 深度自定义的技术实现 —— 服装/配件系统的复杂度
- NPC AI 的行为可信度 —— 需要大量调试才能让跟踪对象的行为感觉真实

### Market Risks
- 成人向内容的分发渠道受限 —— 需要自建分发或使用专门平台(DLsite/Patreon)
- 类型受众规模不确定 —— 尾行粉丝群体忠诚但可能偏小

### Scope Risks
- 写实 3D 美术资产工作量可能超出独立开发者产能
- 多角色多分支叙事的内容量远超预期

### Open Questions
- MetaHuman 自定义的深度上限是多少？—— 需要技术原型验证
- 移动端能达到什么画质水平？—— 需要早期性能测试
- 核心跟踪循环是否足够有趣以支撑 30+ 分钟会话？—— 需要 MVP 原型验证

---

## MVP Definition

**Core hypothesis**: 玩家会觉得"在写实 3D 城市中跟踪目标 → 触发剧情节点 → 解锁下一章"的循环有持续吸引力，能支撑 30+ 分钟的单次会话。

**Required for MVP**:
1. 1 个中等复杂度城市街区（白天/夜晚两种状态）
2. 核心潜行系统（距离检测、视线检测、隐蔽点、被发现度）
3. 1 个目标角色 + 3 章完整故事线（含 2 个分支选择点）
4. 基础角色外观自定义（MetaHuman 预设 + 服装选择）
5. 运行循环（任务开始 → 跟踪 → 成功/失败 → 进度保存 → 下一章解锁）

**Explicitly NOT in MVP** (defer to later):
- 多城市区域（只需一个验证核心循环）
- 额外目标角色（一个角色足够测试叙事深度）
- 能力/道具系统（核心循环不依赖它们）
- 移动端适配（先验证 PC 体验）
- 程序化 NPC 变量（固定路线足够 MVP）

### Scope Tiers (if budget/time shrinks)

| Tier | Content | Features | Timeline |
| ---- | ---- | ---- | ---- |
| **MVP** | 1 区域、1 角色、3 章 | 核心潜行 + 基础叙事 + 基础自定义 | 4-6 周 |
| **Vertical Slice** | 1 区域(完整)、2 角色、自定义系统 | 核心 + 能力系统 + 深度自定义 | 2-3 个月 |
| **Alpha** | 3 区域、5 角色、占位内容 | 全功能粗糙版 | 5-7 个月 |
| **Full Vision** | 5 区域、8 角色、全剧情、全平台 | 全功能打磨版 + 移动端 | 10-14 个月 |

---

## Next Steps

- [ ] 配置 UE 引擎版本和技术栈 (`/setup-engine`)
- [ ] 创建视觉规范/美术圣经 (`/art-bible`)
- [ ] 验证概念完整性 (`/design-review design/gdd/game-concept.md`)
- [ ] 将概念拆解为独立系统 (`/map-systems`)
- [ ] 为每个 MVP 系统编写 GDD (`/design-system`)
- [ ] 创建技术架构 (`/create-architecture`)
- [ ] 记录关键技术决策 (`/architecture-decision`)
- [ ] 验证阶段关卡 (`/gate-check`)
- [ ] 原型验证核心循环 (`/prototype stealth-tracking`)
- [ ] 原型测试报告 (`/playtest-report`)
- [ ] 规划第一个冲刺 (`/sprint-plan new`)
