---
description: "条件分支格式约定. 编写或修改 C/C++, JavaScript, TypeScript 和 Vue 中的 if, else if, else 时, 强制使用花括号和同行左花括号."
applyTo: "**/*.c,**/*.cc,**/*.cpp,**/*.cxx,**/*.h,**/*.hpp,**/*.hxx,**/*.inl,**/*.js,**/*.jsx,**/*.mjs,**/*.cjs,**/*.ts,**/*.tsx,**/*.vue"
---

# 条件分支格式

- `if`, `else if` 和 `else` 的分支体必须使用 `{}` 包围, 即使只有一条语句或提前 `return` 也不例外.
- 左花括号 `{` 必须与对应的 `if (...)`, `else if (...)` 或 `else` 同行, 不得另起一行.
- 分支体必须另起一行并按当前文件约定缩进, 不得将整个分支压成单行.
- 连续分支使用 `} else if (...) {` 和 `} else {`, `else if` 或 `else` 不得另起一行.
- 新增或修改的条件分支遵循本规则, 不为此批量格式化无关代码.

正确示例:

```cpp
if (m_hWnd) {
  return true;
}

if (isActive) {
  activate();
} else if (isEnabled) {
  prepare();
} else {
  deactivate();
}
```

禁止示例:

```cpp
if (m_hWnd) return true;
if (m_hWnd) { return true; }

if (m_hWnd)
{
  return true;
}
```