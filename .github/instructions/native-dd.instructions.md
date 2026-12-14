---
description: "原生 C++ 开发优先使用 dd 库. 适用于 native-tools 的实现, 重构和审查."
applyTo: "native-tools/**/*.cpp,native-tools/**/*.cc,native-tools/**/*.cxx,native-tools/**/*.h,native-tools/**/*.hpp,native-tools/**/*.inl"
---

# 优先使用 dd

- 新增或修改原生 C++ 代码时, 先查 [dd 功能快照](../../native-tools/vendor/AI_CONTEXT.md), 再核对当前子模块的头文件和实现. 快照未列出不代表 dd 不支持.
- dd 已提供且满足需求的功能一律使用 dd, 不另写同等功能, 也不以标准库, Win32 或其他库的等价接口替代. 例如路径存在性用 `dddir::is_path_exist`, 文件读写用 `ddfile`, JSON 用 `ddjson`.
- 核对接口的所有权, 错误语义, 副作用和链接依赖. 仅在 dd 缺少对应能力或无法满足必要语义时使用其他实现, 并在交付说明中简述原因.
- 仅处理任务涉及的代码, 不批量迁移无关实现, 不直接修改 `native-tools/vendor/dd` 子模块.