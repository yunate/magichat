# Command 教程

Command 用于保存和运行 PowerShell, Node.js/TypeScript, Python 与 CMD 脚本. 每个 Command Item 包含脚本类型, 脚本内容和参数组, 并可以继承上级 Folder 参数与当前选中的 Workspace Env 参数组.

## 创建和运行 Command

1. 在左侧 Command Tree 中创建 Folder 或 Item.
2. 打开 Item, 选择脚本类型并编写脚本.
3. 根据需要展开 Parameter Group, 添加 Macro 参数.
4. 保存 Item.
5. 点击 Run. MagicHat 会在当前 Item 的 Terminal 中同步执行脚本.

Command 支持以下脚本类型:

- `powershell`: PowerShell 脚本.
- `node`: JavaScript 或 TypeScript 编译后的 JavaScript 脚本.
- `python`: Python 脚本.
- `cmd`: Windows batch 脚本.

## 设置自定义 Root

Command Root 是包含一个或多个 Workspace 目录的绝对路径. Root 本身不是 Workspace; Root 下的每个一级目录才是一个 Workspace.

1. 进入 Command 页面, 点击标题栏右侧的设置按钮.
2. 在 `Root paths` 中点击 `Add root`.
3. 在 `Key` 中填写一个唯一名称, 例如 `tutorial`.
4. 在 `Path` 中填写 Root 的绝对目录. 路径不能为空.
5. 选中新 Root 左侧的单选框.
6. 关闭设置面板. MagicHat 会保存设置并切换到选中的 Root.

只有当前选中的 Root 会显示在 Command Tree 中. 内置 `default` Root 的 Key 和 Path 不能修改或删除; 自定义 Root 需要先切换到其他 Root 后才能删除.

仓库提供了一个可直接使用的教程 Root:

```text
<MagicHat repository>\tutorials\command-root
```

设置时应选择 `command-root` 目录, 不要选择它下面的 `tutorial` 目录. 配置成功后, Workspace 选择器中会出现 `tutorial`.

### 教程 Root 内容

`tutorial` Workspace 包含以下示例:

- `set-env`: 分别使用 PowerShell, CMD, Node.js 和 Python 调用 `mhsetenv`.
- `targets/show env.mh`: 显示当前选中的 Workspace Env 参数组中的 `tutorial.name` 和 `tutorial.source`.
- `call`: 分别使用四种脚本调用路径中包含空格的 `targets/show env.mh`.

建议按以下顺序体验:

1. 运行 `targets/show env.mh`, 查看初始选中的 Workspace Env 参数组.
2. 运行 `set-env` 中任意一个脚本, 更新 `tutorial.source`.
3. 再次运行 `targets/show env.mh`, 确认环境变量已持久化.
4. 运行 `call` 中任意一个脚本, 查看 `mhcall` 的同步调用与后续脚本行为.

## Macro

在脚本或参数值中使用 `mh{key}` 引用 Macro:

```text
mh{project.root}
mh{build-target}
```

`{}` 内允许首尾空格, 例如 `mh{ project.root }`. key 必须以字母或 `_` 开头, 后续可以使用字母, 数字, `_`, `.` 和 `-`.

编辑器在输入 `mh{` 后会显示当前作用域可用的 Macro. 鼠标悬停在 Macro 上可以查看来源和解析值.

Macro 按以下顺序覆盖, 越靠后的作用域优先级越高:

1. 内置路径 Macro.
2. 上级 Folder, 从最外层到最近一层.
3. 当前 Item 选中的 Parameter Group.
4. 当前选中的 Workspace Env 参数组.

禁用的参数不会参与解析. 参数值也可以引用其他 Macro, 但不能引用不存在的 key 或形成循环依赖.

### 内置路径 Macro

| Macro | 默认值 |
| --- | --- |
| `mh{__current__}` | 当前执行的 Command 原始 `.mh` 文件绝对路径, 不是临时执行脚本路径. |
| `mh{__current_folder__}` | 当前 Command 原始 `.mh` 文件所在目录的绝对路径. |
| `mh{__root__}` | 当前 Workspace 目录的绝对路径, 不是包含 Workspace 的 Command Root. |

Windows 路径使用 `\` 分隔符, POSIX 路径保留 `/`, 普通目录末尾不带分隔符. 例如当前 Command 为 `D:\commands\demo\tools\build.mh`, 三个值分别是 `D:\commands\demo\tools\build.mh`, `D:\commands\demo\tools` 和 `D:\commands\demo`.

```powershell
Write-Output "Command: mh{__current__}"
Write-Output "Folder: mh{__current_folder__}"
Set-Location "mh{__root__}"
```

内置值无需配置, 会显示在脚本编辑器的 Macro 补全和悬浮提示中. 同名且启用的自定义参数可以按上述优先级覆盖它们. 参数值也可引用这些内置 Macro; 用于 shell 参数时应为路径加引号.

Node.js 字符串中使用 `` String.raw`mh{__current__}` ``, Python 中使用 `r"mh{__current__}"`, 避免 Windows 路径中的反斜杠被解释为转义字符.

运行已保存的 Command 时, 临时脚本仍写入 MagicHat 的临时目录. 模块查找以 `.mh` 文件所在目录为基准, 不依赖终端的自定义工作目录:

- Node.js 22.15+ (23.x 需 23.5+) 使用 `module.registerHooks` 映射入口. `import` 和 `require` 可以加载同目录文件及沿目录向上查找的 `node_modules` 包. 不支持该 API 的 Node.js 版本仍按临时文件路径解析.
- 使用上述 Node.js 入口映射时, 模块类型也按原始 `.mh` 所在目录的包配置判断, 不使用临时目录上级的 `package.json`. 原始目录所属的包显式声明 `"type": "module"` 或 `"type": "commonjs"` 时遵循该声明; 未声明时保留 Node.js 的原生语法检测. CommonJS 的 `require` 和 ESM 的顶层 `await` 不会因为开发版和安装版临时目录不同而改变含义. 如果原始目录所属的包未声明类型, Node.js 仍可能针对该包发出模块类型警告.
- Python 将 `.mh` 所在目录加入 `sys.path`, 可直接 `import` 同目录模块. `__file__` 仍指向临时脚本.

Folder 和 Workspace Env 编辑器没有当前执行的 Command, 因而只提供 `__root__`. 在它们的参数值中引用 `__current__` 或 `__current_folder__` 时, 要到 Command 编辑器或执行解析时才有对应值, 单独编辑这些作用域时会显示未解析提示. `mhcall` 使用被调用 Command 的路径, 而不是调用方路径.

## CLI

`mhcall` 和 `mhsetenv` 只在 MagicHat 创建的 Terminal 或由其中启动的脚本中可用. Node.js/TypeScript, Python 和 PowerShell 可以直接调用 helper; CMD 必须使用 **`call`** 调用 `mhxxx.cmd`, 否则执行完 helper 后可能无法返回当前 batch 脚本. 单参数 `mhcall` 在前三种语言中都可以写成 `mhcall("...")`.

调用形式概览:

```javascript
// Node.js / TypeScript
mhcall("default/tools/build project.mh");
```

```python
# Python
mhcall("default/tools/build project.mh")
```

```powershell
# PowerShell
mhcall("default/tools/build project.mh")
```

```bat
rem CMD
call mhcall("default/tools/build project.mh")
```

路径包含空格时必须保留引号. CMD 也支持标准 batch 参数形式:

```bat
call mhcall "default/tools/build project.mh"
```

### mhsetenv

`mhsetenv` 立即更新选中的 Macro 参数组. 省略 path 时仍更新当前 Command Workspace 中选中的 Workspace Env 参数组. 指定 path 时, `.` 和 `./` 表示当前 Command 所在 Folder, `..` 和 `../` 表示该 Folder 的上一层, 重复 `../` 继续向上, `__root__` 表示当前 Workspace. 普通路径仍需包含 Workspace 名称, 例如 `default/tools/build project.mh`. 要更新当前 Command 自身的参数组, 使用 `mh{__current__}` 提供的完整路径. Node.js 中应使用下面的 `String.raw` 写法, 防止 Windows 路径中的反斜杠被解释为转义字符.

Node.js/TypeScript 使用对象:

```javascript
mhsetenv({
  BUILD_MODE: "release",
  OUTPUT_DIR: "D:\\Build Output",
}, String.raw`mh{__current__}`);
```

Python 使用字典:

```python
mhsetenv({
    "BUILD_MODE": "release",
    "OUTPUT_DIR": r"D:\Build Output",
}, "../../")
```

PowerShell 使用连续的 key/value 参数:

```powershell
mhsetenv "--path=__root__" "BUILD_MODE" "release" "OUTPUT_DIR" "D:\Build Output"
```

CMD 同样使用连续的 key/value 参数, 并且必须使用 **`call`**:

```bat
call mhsetenv "--path=../" "BUILD_MODE" "release" "OUTPUT_DIR" "D:\Build Output"
```

Node.js/TypeScript, Python 和 PowerShell 中, `mhsetenv` 失败时会抛出异常. CMD 中, `mhsetenv.cmd` 会输出错误并返回非零错误码, 调用方可以使用与 `mhcall.cmd` 相同的 `if errorlevel 1` 或 `|| exit /b %ERRORLEVEL%` 处理方式.

更新成功后, 后续 Command 可以从选中的 Workspace Env 参数组中读取这些 Macro:

```text
mh{BUILD_MODE}
mh{OUTPUT_DIR}
```

### mhgetenv

`mhgetenv` 在运行时读取已保存的 Macro. 不传 path 时读取当前 Workspace 选中的 Environment 参数组, 传 path 时只读取目标自身选中的参数组, 不合并其他作用域. 路径含义与 `mhsetenv` 相同, 同时支持 `--path=.` 和 `--path==.`.

PowerShell:

```powershell
mhcall("B.mh")
$value = mhgetenv "VALUE"
$folderValue = mhgetenv "--path==." "VALUE"
```

Node.js/TypeScript:

```javascript
const value = mhgetenv("VALUE");
const folderValue = mhgetenv("VALUE", ".");
const commandValue = mhgetenv("VALUE", String.raw`mh{__current__}`);
```

Python:

```python
value = mhgetenv("VALUE")
folder_value = mhgetenv("VALUE", ".")
```

CMD 输出原值:

```bat
call mhgetenv "VALUE"
call mhgetenv "--path==." "VALUE"
```

只读取已启用的 Key, 并解析选中参数组内的 Macro 依赖, 不注入内置路径 Macro. 目标路径不存在, Key 不存在或未启用时返回空字符串 `""`, 与已有 Key 的空值不作区分. 路径语法错误, Workspace 不可用, 存储或权限错误, Macro 依赖错误以及 CLI/RPC 失败仍报错. PowerShell, Node.js 和 Python 会抛异常, CMD 返回非零退出码. B 使用不带 path 的 `mhsetenv` 更新 Workspace Environment 后, A 可以使用不带 path 的 `mhgetenv` 读取最新值. B 的局部 Macro 需要显式指定 B 的路径才能读取.

### mhcall

`mhcall` 根据当前 Workspace 中的持久化路径查找 Command Item, 解析 Folder, Item 和选中的 Workspace Env 参数组中的 Macro, 然后同步执行目标脚本.

注意以下行为:

- `mhcall` 只读取已经保存的 Command 内容, 不会执行编辑器中尚未保存的修改.
- 显式相对路径从当前 Command 所在 Folder 解析: `./name.mh` 表示同目录 Item, `../name.mh` 表示上一层目录中的 Item. 例如从 `http-demo/test.mh` 调用同一 Workspace 下的 `http-setup/get token.mh`, 使用 `mhcall("../http-setup/get token.mh")`.
- `.` 和 `./` 表示当前目录, 不能作为 `mhcall` 的 Item 目标. 当前文件使用 `mh{__current__}`, 例如 Node.js 中的 ``mhcall(String.raw`mh{__current__}`)``.
- 不以 `./` 或 `../` 开头的非绝对路径仍需包含 Workspace 名称, 例如 `default/tools/build project.mh`.
- 目标必须是 Item, 不能是 Folder.
- 目标 Command 内容不能为空.
- 调用会等待目标脚本执行结束后再继续.

Node.js/TypeScript, Python 和 PowerShell 中, `mhcall` 准备失败时会抛出异常. 如果调用方不捕获异常, 当前脚本会停止, 后续语句不会执行.

```javascript
try {
  mhcall("default/tools/build project.mh");
} catch (error) {
  console.error("Build Command failed:", error);
}
```

```python
try:
    mhcall("default/tools/build project.mh")
except RuntimeError as error:
    print(f"Build Command failed: {error}")
```

```powershell
try {
  mhcall("default/tools/build project.mh")
}
catch {
  Write-Error "Build Command failed: $_"
}
```

CMD 没有异常机制. `mhcall.cmd` 会把具体错误写入 stderr, 通过 `exit /b` 返回非零错误码, 然后由调用方决定停止还是继续. CMD 默认会继续执行后续语句.

失败时停止当前 batch 脚本:

```bat
call mhcall("default/tools/build project.mh") || exit /b %ERRORLEVEL%

echo This line runs only when mhcall succeeds.
```

自行处理错误并继续:

```bat
call mhcall("default/tools/build project.mh")
if errorlevel 1 (
  echo Build Command failed with exit code %ERRORLEVEL%. 1>&2
)

echo Continue current script.
```

不要在 helper 内使用普通 `exit` 代替 `exit /b`. 普通 `exit` 会关闭整个 CMD 进程, 包括当前 MagicHat Terminal.

## 常见问题

### Command path does not identify an Item

确认路径属于当前选中的 Workspace, 并且指向一个已保存的 Item. 显式相对路径使用当前 Command 所在 Folder 作为基准; 其他非绝对路径需要包含 Workspace 名称.

### Called Command has no content

目标 Item 已找到, 但其持久化脚本内容为空. 填写并保存目标 Item 后重新调用.

### Macro 解析失败

检查 Macro key 是否存在并启用, 参数值之间是否形成循环引用, 以及当前 Item 是否选中了正确的 Parameter Group.