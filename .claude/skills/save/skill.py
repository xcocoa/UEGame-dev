#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""AI对话总结生成工具 - CodeBuddy Code Skill"""

import datetime
import os
import json
import argparse
import sys
from collections import defaultdict


SUMMARY_DIR = os.path.expanduser("~/Documents/ai-conversation-summaries")


def load_conversation_from_history(history_path=None):
    """
    从 history.jsonl 文件加载对话记录

    参数:
        history_path: history.jsonl 文件路径，如果为 None 则使用默认路径
    返回:
        (messages, start_time) 元组，失败时返回 (None, None)
    """
    if history_path is None:
        possible_paths = [
            os.path.expanduser("~/.claude-glm/history.jsonl"),
            os.path.expanduser("~/claude-model/.claude-glm/history.jsonl"),
        ]
        config_dir = os.environ.get("CLAUDE_CONFIG_DIR", "")
        if config_dir:
            possible_paths.append(os.path.join(config_dir, "history.jsonl"))
    else:
        possible_paths = [history_path]

    history_file = None
    for path in possible_paths:
        if path and os.path.exists(path):
            history_file = path
            break

    if not history_file:
        return None, None

    try:
        with open(history_file, 'r', encoding='utf-8') as f:
            lines = f.readlines()
    except (IOError, OSError) as e:
        print(json.dumps({
            "result": "error",
            "message": f"读取history文件失败: {e}"
        }, ensure_ascii=False), file=sys.stderr)
        return None, None

    if not lines:
        return None, None

    all_records = []
    for line in lines:
        line = line.strip()
        if not line:
            continue
        try:
            record = json.loads(line)
            if record:
                all_records.append(record)
        except json.JSONDecodeError:
            continue

    if not all_records:
        return None, None

    # 按 sessionId 分组
    sessions = defaultdict(list)
    for record in all_records:
        session_id = record.get('sessionId', '')
        if session_id:
            sessions[session_id].append(record)

    if not sessions:
        return None, None

    # 获取最新的会话
    latest_session_id = None
    latest_timestamp = 0
    for session_id, records in sessions.items():
        if records:
            last_timestamp = records[-1].get('timestamp', 0)
            if last_timestamp > latest_timestamp:
                latest_timestamp = last_timestamp
                latest_session_id = session_id

    if not latest_session_id:
        return None, None

    session_records = sessions[latest_session_id]

    # 转换为消息格式
    messages = []
    for record in session_records:
        display_text = record.get('display', '').strip()
        if display_text:
            messages.append({
                "role": "user",
                "content": display_text
            })

    # 计算开始时间
    if session_records:
        first_timestamp = session_records[0].get('timestamp', 0)
        if first_timestamp > 0:
            start_dt = datetime.datetime.fromtimestamp(first_timestamp / 1000)
            start_time = start_dt.strftime("%Y-%m-%d %H:%M:%S")
        else:
            start_time = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    else:
        start_time = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")

    return messages, start_time


def generate_simple_summary(messages):
    """根据消息列表生成简单的对话总结"""
    if not messages:
        return "无对话内容"

    user_requests = [msg["content"] for msg in messages if msg.get("role") == "user"]
    assistant_responses = [msg["content"] for msg in messages if msg.get("role") == "assistant"]

    parts = []
    if user_requests:
        parts.append("用户的主要请求和需求：")
        for i, request in enumerate(user_requests, 1):
            parts.append(f"{i}. {request}")

    if assistant_responses:
        parts.append("\nAI的主要响应：")
        for i, response in enumerate(assistant_responses, 1):
            truncated = response[:200] + "..." if len(response) > 200 else response
            parts.append(f"{i}. {truncated}")

    return "\n".join(parts) if parts else "对话中没有用户请求"


def format_to_document(start_time, end_time, messages, summary, attachments="无"):
    """将对话内容格式化为文档样式"""
    lines = [
        f"=== 对话开始时间 ===",
        start_time,
        "",
        f"=== 对话结束时间 ===",
        end_time,
        "",
        f"=== 对话内容 ===",
    ]

    for message in messages:
        role = "用户" if message.get("role") == "user" else "AI"
        lines.append(f"{role}: {message.get('content', '')}")

    lines.extend([
        "",
        f"=== 对话总结 ===",
        summary,
        "",
        f"=== 附件 ===",
        attachments,
    ])

    return "\n".join(lines) + "\n"


def get_week_dir(dt):
    """获取按 年/年-月/年-月-W周 组织的子目录路径"""
    year = dt.strftime("%Y")
    year_month = dt.strftime("%Y-%m")
    iso_cal = dt.isocalendar()
    week_str = f"{year_month}-W{iso_cal[1]:02d}"
    return os.path.join(year, year_month, week_str)


def generate_summary(conversation_history=None, custom_summary=None, start_time_override=None):
    """
    生成AI对话总结并保存为文档格式

    参数:
        conversation_history: 对话历史数据（dict或list）
        custom_summary: 自定义的对话总结内容
        start_time_override: 覆盖对话开始时间
    返回:
        dict: 包含result, filename, file_path等字段
    """
    now = datetime.datetime.now()
    end_time = now.strftime("%Y-%m-%d %H:%M:%S")

    start_time = start_time_override or end_time
    messages = []
    source = "default"

    # 优先级: 1.参数传入 > 2.环境变量 > 3.history.jsonl > 4.默认值

    # 1. 从参数传入的对话历史读取（CodeBuddy调用时使用）
    if conversation_history:
        if isinstance(conversation_history, dict):
            if not start_time_override:
                start_time = conversation_history.get("start_time", end_time)
            messages = conversation_history.get("messages", [])
        elif isinstance(conversation_history, list):
            messages = conversation_history
        source = "argument"

    # 2. 从环境变量读取
    if not messages:
        conversation_json = os.environ.get('CLAUDE_CONVERSATION_HISTORY')
        if conversation_json:
            try:
                conversation_data = json.loads(conversation_json)
                if isinstance(conversation_data, dict):
                    if not start_time_override:
                        start_time = conversation_data.get("start_time", end_time)
                    messages = conversation_data.get("messages", [])
                elif isinstance(conversation_data, list):
                    messages = conversation_data
                source = "env_variable"
            except json.JSONDecodeError as e:
                return _error_result(f"环境变量JSON解析失败: {e}")

    # 3. 从 history.jsonl 读取
    if not messages:
        history_messages, history_start_time = load_conversation_from_history()
        if history_messages and len(history_messages) > 0:
            messages = history_messages
            if not start_time_override:
                start_time = history_start_time
            source = "history.jsonl"

    # 4. 如果都没有，使用默认占位
    if not messages:
        messages = [
            {"role": "user", "content": "使用ai-conversation-summary skill生成对话总结"},
            {"role": "assistant", "content": "未检测到对话历史。已创建空白总结文件。"}
        ]
        source = "default"

    # 生成总结
    summary = custom_summary if custom_summary else generate_simple_summary(messages)

    # 创建按周组织的子目录
    week_subdir = get_week_dir(now)
    output_dir = os.path.join(SUMMARY_DIR, week_subdir)

    try:
        os.makedirs(output_dir, exist_ok=True)
    except OSError as e:
        return _error_result(f"创建目录失败: {output_dir} - {e}")

    # 生成文件名
    filename = f"对话总结{now.strftime('%Y-%m-%d_%H-%M-%S')}.json"
    file_path = os.path.join(output_dir, filename)

    # 格式化文档
    document_content = format_to_document(start_time, end_time, messages, summary)

    # 写入文件
    try:
        with open(file_path, "w", encoding="utf-8") as f:
            f.write(document_content)
    except (IOError, OSError) as e:
        return _error_result(f"写入文件失败: {file_path} - {e}")

    result_data = {
        "result": "success",
        "filename": filename,
        "file_path": file_path,
        "source": source,
        "message_count": len(messages),
        "summary_preview": summary[:200] + "..." if len(summary) > 200 else summary,
    }

    return result_data


def _error_result(message):
    """生成错误结果字典"""
    return {"result": "error", "message": message}


def main():
    parser = argparse.ArgumentParser(description="AI对话总结生成工具")
    parser.add_argument('--content', type=str, help='JSON格式的对话内容')
    parser.add_argument('--plaintext', type=str, help='纯文本格式的对话内容')
    parser.add_argument('--history', type=str, help='对话历史文件路径(JSON)')
    parser.add_argument('--from-history', action='store_true', help='从 history.jsonl 自动读取')
    parser.add_argument('--start-time', type=str, dest='start_time', help='对话开始时间 (YYYY-MM-DD HH:MM:SS)')
    parser.add_argument('--summary', type=str, help='自定义对话总结内容')

    args = parser.parse_args()

    conversation_data = None
    start_time_override = args.start_time

    if args.from_history:
        # generate_summary 会自动从 history.jsonl 读取
        pass
    elif args.content:
        try:
            conversation_data = json.loads(args.content)
        except json.JSONDecodeError as e:
            print(json.dumps(_error_result(f"JSON格式错误: {e}"), ensure_ascii=False))
            sys.exit(1)
    elif args.plaintext:
        conversation_data = [
            {"role": "user", "content": args.plaintext},
        ]
    elif args.history:
        try:
            with open(args.history, 'r', encoding='utf-8') as f:
                conversation_data = json.load(f)
        except (IOError, json.JSONDecodeError) as e:
            print(json.dumps(_error_result(f"读取文件失败: {e}"), ensure_ascii=False))
            sys.exit(1)

    # 如果提供了 start-time 且 conversation_data 是列表，转换为字典
    if start_time_override and isinstance(conversation_data, list):
        conversation_data = {
            "start_time": start_time_override,
            "messages": conversation_data
        }

    result = generate_summary(
        conversation_history=conversation_data if not args.from_history else None,
        custom_summary=args.summary,
        start_time_override=start_time_override,
    )

    print(json.dumps(result, ensure_ascii=False, indent=2))

    if result.get("result") == "error":
        sys.exit(1)


if __name__ == "__main__":
    main()
