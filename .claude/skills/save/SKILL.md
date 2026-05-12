---
name: save
description: "保存当前对话总结为JSON文件。当用户使用 /save 命令或要求保存对话时调用。按年/月/周目录结构组织文件。"
user-invocable: true
allowed-tools: Bash, Read, Write
---

# AI 对话总结保存 Skill

当用户要求保存当前对话或生成对话总结时，执行以下步骤：

## 步骤

1. **收集对话内容**：回顾当前对话的所有用户请求和AI回复，提取关键信息。

2. **生成总结**：根据对话内容生成一段简洁的中文总结（200-500字），包含：
   - 用户的主要请求和需求
   - AI提供的关键解决方案或回答
   - 涉及的主要文件或技术点
   - 最终结论或成果

3. **准备对话内容 JSON**：将关键对话消息整理为 JSON 数组：
   ```json
   [{"role":"user","content":"..."},{"role":"assistant","content":"..."}]
   ```

4. **调用保存脚本**：

```bash
python3 .claude/skills/save/skill.py \
  --summary "你生成的总结文本" \
  --content '对话JSON数组' \
  --start-time "YYYY-MM-DD HH:MM:SS"
```

如果项目级脚本不存在，回退到用户级脚本：
```bash
python3 ~/.claude/skills/save/skill.py \
  --summary "你生成的总结文本" \
  --content '对话JSON数组' \
  --start-time "YYYY-MM-DD HH:MM:SS"
```

参数说明：
- `--summary`（必需）：对话总结文本
- `--content`（可选）：JSON 格式的对话消息数组
- `--start-time`（可选）：对话开始时间，格式 `YYYY-MM-DD HH:MM:SS`

5. **确认结果**：检查脚本输出的JSON，确认 `result` 字段为 `success`，并告知用户文件保存路径。

## 输出目录

文件保存在 `~/Documents/ai-conversation-summaries/` 下，按日期自动组织：
```
~/Documents/ai-conversation-summaries/
└── YYYY/
    └── YYYY-MM/
        └── YYYY-MM-WNN/
            └── 对话总结YYYY-MM-DD_HH-MM-SS.json
```

## 注意事项

- 对话内容中的JSON特殊字符需要正确转义
- 总结内容应简洁，建议不超过500字
- 如果脚本执行失败，检查输出的错误信息并反馈给用户
