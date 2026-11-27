---
name: 0-prepare
description: "按需准备项目开发环境, 统一组织依赖安装与配置等子 skill. 仅在开发者主动调用时使用, 不在普通开发前自动检查."
disable-model-invocation: true
---

# 项目开发准备

本 skill 是按需入口, 不在实现, 修复, 重构或审查开始前自动执行. 用户仅要求维护 skill 文件时, 不执行安装和初始化.

## 子 skill

- [0-prepare-install-ai-dependency](../0-prepare-install-ai-dependency/SKILL.md): AI 依赖安装入口及共用确认要求.
- [0-prepare-install-aoci](../0-prepare-install-aoci/SKILL.md): AOCI-CODE 安装, MCP 接入和项目索引.

各 skill 独立存放, 使用 `0-prepare-` 前缀标识可由本入口直接调用的准备项. 后续依赖安装或环境配置流程作为子 skill 按需加入本入口.

用户指定目标后, 直接加载对应子 skill 及其要求的共用约束并执行流程, 不要求用户逐个输入子 skill 命令. 用户仅选择 AI 依赖分类但未指定依赖时, 再展示该分类下的选项. 不递归执行全部准备项, 不将选择目标当作安装授权.

开发者可调用 `/0-prepare AOCI` 直接进入 AOCI 安装流程. 未指定目标时, 展示可用准备项并等待选择, 不进行环境检查.
