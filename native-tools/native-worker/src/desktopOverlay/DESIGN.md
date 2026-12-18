# 桌面覆盖功能解耦设计

状态: 已实现. 业务入口与窗口过程合并为 BoardWindow 和 MouseTraceWindow, 不额外引入 Feature 层. 严格编译, 隔离 worker 链接及 .test/test-board-operations.bat 回归通过. 真实鼠标手感和多屏 DPI 交互仍需手动验证.

## 目标

- 白板和鼠标轨迹各自拥有窗口过程和专用 renderer, 不共用窗口或通过通用 Render 的独占模式协调.
- DesktopOverlayService 不再继承窗口类, 只负责共享钩子, 配置入口, 输入广播及功能开关编排.
- 双击唤醒键等业务识别留在白板功能内. 白板通过回调请求 service 执行开关, service 不实现按键序列算法.
- 两个功能当前均使用 service 的低级鼠标和键盘钩子. 拆分窗口不等于改为窗口鼠标消息驱动绘制.
- 保持现有 GDI+, layered window, 10ms 定时器和主线程执行模型, 不引入 DirectComposition, 新线程或消息队列.
- 保持现有配置协议和输入消费语义. 白板与轨迹使用独立 active 状态互斥运行, 非 active 时释放窗口和绘制资源, 不保留 pause 状态.

## 目录

以下路径相对 desktopOverlay. 文件名为目标命名, 同名 .h/.cpp 配对按需创建.

```text
desktopOverlay/
  desktopOverlayService.h/.cpp
  graphics/
    llHookInputCapture.h/.cpp
    iDrawer.h
    surface.h/.cpp
    render.h/.cpp
    gdiPlus.h
  boardDrawer/
    boardConfig.h/.cpp
    boardWindow.h/.cpp
    boardRender.h/.cpp
    boardWakeKey.h
    boardOperationDrawer.h
    penDrawer.h/.cpp
    rectangleDrawer.h/.cpp
    DESIGN.md
  mouseTraceDrawer/
    mouseTrailConfig.h/.cpp
    mouseTraceWindow.h/.cpp
    mouseTraceRender.h/.cpp
    mouseTraceDrawer.h/.cpp
```

graphics 保留现有 desktopOverlay 命名空间, 不因移动目录额外迁移命名空间. 它不包含任何业务功能头文件. 白板与轨迹目录之间禁止相互 include.

删除共享 config.h/.cpp. 两个业务目录各自用独立配置文件定义并解析自己的配置, service 只按消息 ID 解析并直接分发, 不保存配置副本. 不改变现有配置消息的线格式.

## 配置归属

- boardDrawer/boardConfig.h/.cpp 定义 BoardConfig 和 DrawButton.
- mouseTraceDrawer/mouseTrailConfig.h/.cpp 定义 MouseTrailConfig 和 TriggerMode, 保留 isEnabled.
- 配置是独立值类型, 不嵌套在窗口类中. drawer 和操作只依赖本业务配置和输入契约, 不依赖业务窗口或 service.
- 各配置提供静态 parseConfig, 私有原始 Data 和 _toConfig, 先校验原始类型和范围再收窄. service 不实现字段解析, 不引入第二个共享配置模块.
- 删除 WindowConfig 类型及 setWindowConfig 接口. 穿透样式, 命中状态和光标由各业务窗口直接维护, 不再包装成共享配置或进入协议.
- 光标句柄仍为借用, 由系统或具体白板操作持有. 窗口使用期间 owner 必须有效, 释放操作前先替换窗口所用光标.

配置由各窗口独立保存, 初始使用默认值. service 不定义聚合 Config, 不保存 _config, 不提供 _applyConfig 转发层. onPipeMessage 根据消息 ID 解析成功后直接调用对应窗口的 applyConfig, 不重新应用另一业务的配置. MouseTrailConfig 保留 isEnabled 及禁用快照. 白板 JSON null 转为 BoardConfig 默认值, 不再表示禁用. dd 解析器不支持顶层标量, BoardConfig 解析使用单元素数组包装并校验数量, 不使用字符串相等判断替代 JSON 解析.

配置应用和 active 模式独立. 构造时白板非 active, 轨迹 active; 默认禁用的轨迹不分配资源. 白板监听当前或默认唤醒键, 首次配置后共享钩子保留到服务析构. active 切换和资源释放不改写配置. 配置应用失败直接向上传播, 不恢复旧快照或执行首次失败清理.

## 所有权

```text
DesktopOverlayService
  owns LLHookInputCapture (最多一份)
  owns BoardWindow : dd::ddnative_window
    owns BoardRender
      owns GDI+ lifetime, presentation/history Surfaces, current operation and undo/redo geometry
  owns MouseTraceWindow : dd::ddnative_window
    owns MouseTraceRender
      owns GDI+ lifetime, one Surface and a concrete MouseTraceDrawer member
```

- 功能入口与窗口过程类合并, 是业务资源和生命周期的 owner. 两个入口是具体类型, 不增加 Feature 包装层, 功能注册表或插件基类.
- 两个 Window 分别继承 dd::ddnative_window, 使用独立 HWND, 标题和定时器. 复用 dd 注册的窗口类, 由 dd 的实例链分发到各自 win_proc. 各自只认识所属功能, 不引用另一个功能或 service, 不提供错误回调. 白板通过激活变更回调报告会话开关; 轨迹不提供关闭回调.
- BoardWindow 直接持有 BoardRender, 不再经过通用 Render 或借用 BoardDrawer. BoardRender 不继承 IDrawer, 负责操作和最终窗口像素提交.
- MouseTraceWindow 只持有 MouseTraceRender, 通过 apply/onMouseEvent/onKeyboardEvent 调用业务, 不单独持有或借用 MouseTraceDrawer. 后者是 MouseTraceRender 的具体成员, 无注册容器或公开查找接口.
- graphics/render.h/.cpp 提供共同抽象基类 Render, 每个实例独立持有 ddexec_guard 和展示 Surface. 基类先于派生类图形成员构造, 后于其销毁, guard 又晚于展示 Surface 销毁. graphics/gdiPlus.h 保留 inline requireGraphics 和 initGdiPlus, 支持可选错误上下文.
- 销毁业务资源前停止其定时器, 替换仍借用操作资源的光标并销毁窗口, 最后销毁 renderer. service 退出时先停止共享钩子, 避免回调访问已释放入口.
- 所有操作继续在现有主线程执行. LLHookInputCapture 的 thread_local 单实例限制不变, 不允许每个窗口各装一份钩子.

## 职责

### DesktopOverlayService

不再持有 HWND, Render, WindowConfig 或窗口命中状态, 不实现 win_proc, init_window 和绘制定时器.

负责:

- 将 onMessage 重命名为 onPipeMessage, 明确这是管道消息入口, 不与各业务的窗口消息处理混用. 保留参数和返回值语义, 同步修改声明, 定义和所有调用点.
- 通过 onPipeMessage 接收现有配置消息, 调用对应业务的解析和校验入口并直接应用到该窗口, 不保存聚合配置副本.
- 管理两个具体功能入口和唯一 LLHookInputCapture.
- 首次有效配置时安装共享钩子, 保留默认白板唤醒监听直到服务析构.
- 将全局鼠标和键盘事件无条件传给两个业务的窗口输入入口, 不按 active 或配置状态选择接收方.
- 响应白板发出的激活变更回调, 打开或关闭白板, 不单独调用唤醒识别接口.
- 构造时设置轨迹 active. _onBoardActive 先设置白板 active, 再将轨迹设为相反状态. 配置消息入口不切换 active 或调用 release.
- 不集中承接窗口和钩子的运行错误, 删除 _fail 和错误回调链.

service 是状态转换的编排者, 不复制业务 active 标记. 两个窗口保存默认配置和 active 状态, 提供 applyConfig 与 setActive/isActive. applyConfig 不切换模式, 仅保存配置并同步当前模式需要的资源; 非 active 时不创建资源. setActive(false) 释放 HWND 和专用 renderer, 析构负责最终清理, 无 release API. 白板继续观察唤醒键; 轨迹的启用条件直接读取配置 isEnabled, 触发状态只属于具体 drawer.

### BoardWindow

BoardWindow 是白板业务入口, 在 boardDrawer 目录内维护窗口过程, 唤醒识别, 会话状态和 BoardRender.

- 白板始终有当前或默认配置, 不表示会话正在打开. 唤醒监听不能依赖可见 HWND 存在.
- onKeyboardEvent 更新按键状态并调用 BoardWakeKey. 命中唤醒时通过激活变更回调请求编排并返回消费. 不暴露单独的唤醒观察入口, 不直接引用 service.
- 提供由 service 调用的激活/关闭入口. 打开时按配置创建 BoardRender 和窗口; 关闭时替换借用光标并立即销毁窗口和 BoardRender, 同时释放会话与历史, 保留唤醒能力.
- 快捷键识别保留在 BoardWindow, 操作管理属于 BoardRender, 不进入 service.
- BoardWindow 负责白板 win_proc, 定时绘制, 窗口命中, 光标和显示范围通知, 并提供接收钩子事件的普通成员函数.
- BoardWindow 使用 BoardRender::toLocal 转换鼠标坐标一次, 再调用其输入入口. 同一键盘事件的状态更新和双击识别只执行一次, 不在渲染层再次识别.
- BoardRender 由原 BoardDrawer 改名, 不引用 service 或轨迹实现. 它持有展示 Surface, 延迟创建的 history Surface, 当前操作和撤销重做几何. 脏帧清为 alpha-1 后合成历史缓存并直接绘制当前操作, 干净帧不提交. 完成操作通过局部临时 Surface 增量合成到历史; 撤销使缓存失效, 下一帧按剩余历史重建. 左键固定创建铅笔, 右键固定创建方框, 不保留工具选择接口或状态.
- 操作光标回调交给本功能入口/窗口直接应用, 不再经过 WindowConfig 或跨层修改 service.

按键状态不能因为窗口销毁或非 active 而停止观察. BoardWindow 复用 BoardWakeKey 已有按下/抬起记录查询修饰键, 不保存 dd::ddkeyboard 或第二份完整键盘状态. 不能在继续吞掉 Ctrl 的同时仅依赖 GetAsyncKeyState 识别 Ctrl+Z/Y.

### MouseTraceWindow

- MouseTraceWindow 是轨迹业务入口, 保存默认或已解析配置和 active 模式, 管理窗口过程与 MouseTraceRender, 不持有独立 enabled, PhysicalKey, held 状态或 drawer 指针.
- 始终接收 service 广播的输入, 仅在 renderer 存在时通过它转发鼠标和键盘事件. 资源要求 active 且配置 isEnabled; active 模式在配置禁用时仍可保留. 具体 drawer 决定是否需要 HOLD 才能采样. 非 active 不持有窗口或 renderer, 也不保存输入事件.
- MouseTraceWindow 负责自己的 win_proc, 10ms 绘制定时器, 显示范围通知以及钩子输入分发.
- 轨迹窗口始终穿透且不激活, 不设置白板命中背景, 不负责拦截点击或切换白板.
- setActive(false) 停止定时器并销毁窗口和 MouseTraceRender, 不改写配置; setActive(true) 在配置启用时按最新快照创建, 从新笔画开始. 非 active 更新配置不创建绘制资源. active 时 applyConfig 可根据启用条件创建或销毁资源, 不改变 active 模式.
- MouseTraceRender 的具体 MouseTraceDrawer 成员保留采样, 淡出, 粒子和几何绘制算法. 不引用白板类型.
- PhysicalKey 和 held 状态由 MouseTraceDrawer 持有, 在 onKeyboardEvent 中匹配物理键并更新. 抬起时结束笔画但保留淡出几何. drawer 销毁时不保存 HOLD 状态, 重建时通过 GetAsyncKeyState 初始化; 非 active 期间被白板吞掉的按键可能读不到, 此时等待后续键盘事件. ALWAYS 模式不依赖 held.

### 专用 renderer 与 IDrawer

graphics/Render 是 MouseTraceRender 和 BoardRender 的共同抽象基类. 两个派生类仍位于各自业务目录, 不引入注册机制.

- 两者直接接收领域配置及输入. Render 基类管理每个实例的 GDI+ 生命周期, 展示 Surface, 桌面范围和显式脏状态, 提供 displayBounds()/toLocal(), 画布分配和窗口提交. 派生类保留 draw/isDirty 和范围变化处理, 维持各自清屏与脏状态重置时机.
- isDirty() 汇总显式失效与当前业务脏状态. draw(HWND) 成功提交返回 true, 干净帧直接返回 false. markDirty(bool) 设置显式脏状态, true 使下一帧失效, false 清除该标记, 不靠重复应用配置刷新.
- MouseTraceRender 直接绘制内部唯一 drawer, 将返回范围与上次范围合并. 空内容仍提交透明像素清除旧画面, 合并范围为空时提交全画布, 包括 Surface 重建后.
- BoardRender 每个脏帧重建命中背景, 合成历史缓存并绘制当前操作. 仅在完成或恢复操作时追加历史像素, 撤销后重建缓存. 普通预览和显式展示失效不重画历史, 缓存不包含命中背景, 不累积半透明像素.
- BoardRender 缓存历史内容边界, 将历史与当前操作的合并范围同 _presentedRect 求并集后提交, 成功后保存当前范围. 撤销和清空保留旧范围直至擦除; Surface 重建后的首帧和前后均为空的帧仍完整提交, 不改变 alpha-1 命中背景.
- renderer 不提供 hide/show/raise 或保存可见性. 所属窗口在提交成功后无激活显示并置顶, 干净帧不改变窗口状态; 非 active 销毁资源.
- IDrawer 只定义 clear, isDirty, draw 和显示范围通知. 配置和输入保留在具体业务类型, BoardRender 本身不继承 IDrawer.
- 派生类资源和基类展示 Surface 均先于基类 ddexec_guard 销毁. 各实例独立持有图形资源, 不共享全局图形 owner.

业务窗口再次 active 时按当前配置创建专用 renderer. 尺寸与 DPI 继续使用物理虚拟桌面坐标, 不引入缩放换算.

## 输入路径

### 鼠标

```text
WH_MOUSE_LL
  -> LLHookInputCapture 规范化
  -> DesktopOverlayService 依次调用两个业务
  -> MouseTraceWindow / BoardWindow 的钩子输入成员函数
  -> 各自判断 active 和触发条件
  -> 转为所属画布局部坐标
  -> 本功能 renderer -> 具体 drawer/当前操作
  -> 消费结果返回钩子
```

- service 先调用轨迹, 再调用白板, 不做模式判断或短路. 非 active 的业务入口各自忽略鼠标交互, 不创建资源.
- 各功能窗口使用所属 renderer 的 toLocal() 转换坐标一次, 正确处理负屏幕原点. renderer 不再次转换.
- LLHookInputCapture 在业务回调后无条件放行 MOVE. 即使白板返回消费, 系统光标仍能移动.
- 非 MOVE 继续依据业务返回值决定是否返回 1. service 不复制具体工具的按钮规则.
- 当前不将钩子输入 PostMessage 成 WM_MOUSEMOVE, 不增加异步分发或第二套采样来源.
- 窗口收到的普通鼠标消息仅用于本窗口的默认处理/屏蔽, 不再次驱动 drawer. 否则钩子放行的 MOVE 会被重复采样.

### 键盘与开关

每个钩子键盘事件按如下顺序处理:

1. service 无条件先调用 MouseTraceWindow::onKeyboardEvent, 再调用 BoardWindow::onKeyboardEvent. 轨迹窗口仅在 renderer 存在时通过它转发给具体 drawer, 非 active 时直接忽略, 不跨 drawer 生命周期保留状态.
2. BoardWindow 按当前或默认配置更新按键记录并识别双击, 不依赖 HWND 是否已创建或显示. 命中后通过回调请求 service 切换两个业务的 active 状态.
3. 非切换事件由 BoardWindow 继续按自身 active 状态处理快捷键和当前操作; 未激活时放行. 状态更新和唤醒识别每个事件只执行一次.
4. BoardWindow 返回开启/关闭唤醒事件及其他 active 键盘事件已消费, service 直接返回该结果, 不实现键匹配或状态选择.

状态观察与交互消费是两件事. active 轨迹的具体 drawer 可观察同一键盘事件更新自己的触发状态, 不改变消费结果. service 和 MouseTraceWindow 不实现具体触发键匹配算法.

alpha-1 背景仅解决鼠标命中, 不会获取键盘焦点. 两个窗口仍保持 WS_EX_NOACTIVATE, 因此本次不能以窗口接收键盘消息代替低级钩子的键盘消费.

## 窗口行为

| 项目 | 白板窗口 | 轨迹窗口 |
| --- | --- | --- |
| HWND/Render | 各自独立 | 各自独立 |
| 基础样式 | layered, topmost, toolwindow, noactivate | layered, topmost, toolwindow, noactivate |
| 鼠标命中 | 首帧完成后取消穿透, 返回 HTCLIENT | 始终穿透, 返回 HTTRANSPARENT |
| 背景 | 最终展示 Surface 的 alpha-1 命中背景 | 透明背景 |
| 光标 | 本功能根据操作回调维护 | 不覆盖底层窗口光标 |
| 定时器 | 显示会话期间驱动自身 Render | 运行期间驱动自身 Render 和淡出 |
| 窗口鼠标消息 | 不重复驱动工具 | 不重复采样 |

白板先准备首帧再启用窗口命中, 沿用现有次序. 关闭时立即停止窗口命中, 替换借用光标并销毁 HWND 和 Render, 不保留历史像素缓存. service 顺序设置白板和轨迹的相反 active 状态, 切换期间允许资源短暂共存, 完成后至多一个业务 active.

## 生命周期

| 事件 | service 编排 | 功能内部动作 |
| --- | --- | --- |
| 只启用轨迹 | 保持共享钩子, 启动轨迹 | 轨迹创建自身窗口/Render 并运行 |
| 仅配置白板 | 保持共享钩子和白板唤醒入口 | 白板默认关闭, 不因配置存在而显示 |
| 双击唤醒键打开 | 停用轨迹, 激活白板 | 释放轨迹 HWND/Render/drawer, 白板开始新会话 |
| 再次双击关闭 | 停用白板, 按最新配置激活轨迹 | 释放白板 HWND/Render/drawer, 轨迹重新创建并从新笔画开始 |
| 白板期间关闭轨迹配置 | 更新轨迹配置, 不影响白板 | 关闭白板后不恢复轨迹 |
| 白板配置为 null | 保存并应用默认白板配置, 不切换 active | 当前会话保持原模式, 后续使用默认唤醒键和样式 |
| 轨迹禁用且白板非 active | 保留共享钩子和默认白板监听 | 无窗口或绘制资源, 配置保留 |
| 显示范围实际变化 | 白板关闭结果通知 service 协调轨迹 | 各窗口刷新自身范围, 清理失效几何 |

配置启用和业务 active 状态不得合并成同一个标记. 两个业务均在非 active 时释放绘制资源并保留配置; 白板保留唤醒观察, 轨迹的 HOLD 状态随 drawer 销毁. 关闭白板不能覆盖用户刚修改的轨迹配置.

白板 WM_CLOSE 通过激活变更回调通知 service 编排. 轨迹显式忽略 WM_CLOSE, 不改变 HWND, Render 或配置, 禁用仍走配置入口. 不在窗口回调中同步删除当前 Window 对象. 资源 owner 的释放点必须保证当前 win_proc 返回前对象仍有效. WM_NCDESTROY 只处理本窗口句柄状态, 不关闭另一个功能或 PostQuitMessage.

重复显示范围通知不得重复清空会话或反复切换模式. 白板显示变化引起关闭时, 由 BoardWindow 通知 service 编排, 不能由 BoardRender 私自改变 active 状态.

## 错误边界

本设计不新增或修改失败触发的重试, 回滚, 重建, 降级或备用路径. 不允许白板失败后自动切到轨迹, 或单个窗口失败后吞错继续.

- 配置和初始化错误仍通过原请求失败向上传播.
- 钩子及窗口回调中的运行错误由各自边界捕获后调用 std::terminate, 不再回调 service, 不让异常越过 Win32 回调边界. 配置应用错误向上传播且保留新配置及已取得的资源, 由后续正常析构释放.
- 实现时迁移既有错误路径, 不在拆分过程中自行决定新的失败后清理或持久化副作用. 如必须改变现有失败行为, 先单独说明触发条件和影响并获得确认.

## 构建与验证

正式构建使用 graphics/render.cpp, mouseTraceDrawer/mouseTraceRender.cpp 和 boardDrawer/boardRender.cpp, 不保留 boardDrawer/boardDrawer.cpp. graphics/gdiPlus.h 为 inline 头文件.

.test/test-overlay-refactor.bat 严格编译生产源文件, 执行真实窗口帧像素, 输入和生命周期回归, 并链接隔离 worker. 不替换运行中的生产程序, 不安装真实系统钩子或注入桌面输入. 测试临时 Surface 必须早于 renderer 的 GDI+ guard 销毁.

## 验收

- 原生 C++20 `/W4 /WX` 编译通过, 正式构建源文件列表使用移动后的路径.
- service 不继承 ddnative_window 或持有 renderer/HWND; 两个业务各有独立窗口过程和专用 renderer.
- service 管道消息入口统一为 onPipeMessage, 不再保留旧 onMessage 名称或兼容转发方法, 消息处理结果不变.
- Render 基类只共享图形资源和提交能力, 不提供 drawer 注册 API. 两个专用 renderer 直接提供配置和输入入口, 窗口不借用 drawer.
- 两个业务目录不互相 include, BoardRender 不引用 service 或轨迹类型.
- 共享 config.h/.cpp 和 WindowConfig 已移除. 两业务各自定义并解析领域配置, 由各自窗口保存, service 不保留聚合 Config, graphics 不依赖业务配置.
- 验证轨迹禁用仅释放自身资源, 白板 null 使用默认配置; active 切换不改写配置, 非 active 不保留 HWND/Render/drawer. 原配置消息仍可正常解析.
- 共享钩子始终最多一份, 首次配置后保留到服务析构以监听默认白板唤醒键, 不额外创建线程.
- 分别测试仅轨迹, 仅白板监听, 双功能配置, 双击开关, 白板期间更新轨迹配置和全部禁用.
- 钩子回归验证 MOVE 始终先分发再放行, 点击/滚轮/键盘消费保持既有规则, 首次打开和关闭的触发键不重复处理.
- 验证物理桌面坐标只转换一次, 包括负原点, 显示范围变化以及重复通知.
- 白板固定左右键工具, 跨键续作, 透明预览和撤销重做像素测试通过. 展示与历史 Surface 在普通预览中复用, 完成只追加新操作, 撤销后重建, 重做到未失效缓存时只追加, 清空释放历史缓存; 半透明像素不累积.
- 轨迹既有采样限制, 淡出和粒子算法不变; 非 active 时释放几何和 HOLD 状态, 重新激活不连接旧笔画, 按异步键盘状态初始化新 drawer. 验证物理键匹配, ALWAYS 无需按键和非 active 输入不重放. 非 active 配置更新不分配绘制资源.
- 实际窗口测试验证 active 时创建 HWND 和定时器, 非 active 时销毁, 首帧命中, 不抢焦点, 光标释放和反复重建后的资源计数. HWND 销毁后可能被系统复用, 不以历史句柄数值是否相等判断资源独立性. 无输入注入的测试替身验证钩子分发, 真实桌面交互另行手动确认.
- 所有测试和 probe 继续放在 native-worker 的忽略目录 .test 内, 不进入产品源码目录或 data.