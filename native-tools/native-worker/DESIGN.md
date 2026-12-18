# 通用 NativeWorker

## 当前范围

实现通用原生 Worker 的初始化, 退出及 C++ 调用 TS 的 hello 示例, 传输层不绑定键鼠领域. Mouse & Keyboard 分类下的 Mouse Trail 页面通过现有 Config RPC 保存完整配置, Backend 根据配置驱动 Worker 需求并在 INIT 后同步原生配置. Worker 接收和校验配置, 由 DesktopOverlayService 的私有运行时抓取输入并绘制本地轨迹, 不提供专用 Renderer RPC. 应用启动时只在已保存的业务配置需要 Worker 时创建进程.

- main/src/backend/services/nativeWorker/nativeWorker.ts 中的 NativeWorker 拥有进程, 服务端命名管道, 连接和进程状态, 暴露 start(), stop(), send(), onMessage(), respond(), getState() 和 dispose(). 底层不设置生命周期队列, 由 Service 统一串行化完整业务流程. 它负责分帧和在途回复匹配, 不引用业务 ID 或处理器. 请求和回复均检查 4096 字节 payload 上限.
- NativeWorker 的 start(), stop() 和 dispose() 均不接收业务回调. start() 在管道连接后标记 running 并返回 PID 和 token, 此时尚未执行 INIT. stop() 只关闭连接并等待退出; dispose() 同样执行停止流程并禁止后续启动. 业务调用方负责先完成 SHUTDOWN 再停止进程.
- Backend 的 NativeWorkerService 提供内部 init(), shutdown(), getState() 和 dispose(), 持有 NativeWorker 和 MouseTrailService 子 Service, 统一处理 INIT/SHUTDOWN, 身份和结果校验, 以及 C++ 发来的 HELLO 路由与回复. Service 自身的队列串行化需求变更和完整业务启停流程, 单独记录初始化进度, 防止并发调用打断握手或在 INIT 失败后自动重发. 暂不建立动态注册表或引用计数框架.
- nativeWorkerProtocol.ts 与 NativeWorker 和业务 Service 一同归 main 所有, 不放入 common.
- 公共 PipeSocket 负责管道连接和长度分帧. App 持有一个 PipeSocket, 在主线程注册窗口处理器, 在管道线程循环收包, 同步派发请求并回复. NativeWorkerService 持有 token, 初始化状态和退出标志, 负责生命周期协议和反向握手.
- 现有 CLI, UAC Broker 和 PipeBridgeSocket 不改动. 公共管道层抽象仍暂缓.

## 业务需求与进程

NativeWorkerFeatureService 是被观察对象的基类, 构造函数接收返回 Promise<void> 的 onConfigChangeHandler 和仅开放 send() 的父 Service 能力. 子类必须实现 isWorkerRequired(); onMessage(id, message) 默认返回 false, 不提供进程启动回调. 配置观察者属于父 Service, 子 Service 持有并调用该 handler, 不由父级传入修改子状态的闭包. 基类不提供入队函数, 不接触底层 NativeWorker 或直接启停进程.

MouseTrailService 继承该基类, 通过 getMouseTrailService() 获取. 配置契约与 serializer 位于 common/config/mouseTrail.ts, 默认关闭, 包含触发模式, 物理按键, 颜色, 宽度, 持续时间, 透明度和粒子开关. 页面通过已有 Config RPC 保存完整配置, ConfigManager 验证并原子写入 data/config/mouseTrail.json, 成功后通知 BackendApplication. 不另建持久化或 Worker RPC 通道.

BackendApplication 在启动时读取配置并等待 applyConfig() 完成, 后续每次成功保存后再次应用. applyConfig() 的顺序是克隆快照, 立即执行 this._config = snapshot, await onConfigChangeHandler(this), 然后调用父级 send(). isWorkerRequired() 立即反映新配置, 不维护独立启用状态. handler 只观察并协调进程需求, 不返回就绪标志; 能否发送由父级 send() 判断. 等待 handler 期间被替代的旧快照不再发送, 防止旧通知晚完成覆盖最新配置. 实际发送的配置必须获得空确认; 未发送的正常停止状态以 null 区分. 子 Service 不调用进程启停或 INIT/SHUTDOWN. 页面加载或卸载不决定进程生命周期.

```typescript
const config = gConfigManager.get(MOUSE_TRAIL_CONFIG_KEY);
await gNativeWorkerService.getMouseTrailService().applyConfig(config);
```

NativeWorkerService 维护 readonly NativeWorkerFeatureService[] 列表, 生命周期逻辑仅通过基类的 isWorkerRequired() 汇总当前需求, 只有构造和类型化获取入口知道具体子类. 观察者收到启用通知时立即取消旧关闭计时, 再排队协调生命周期: 任一子 Service 需要进程时执行 start + INIT, 全部无需求且进程运行时安排 3 秒后的 SHUTDOWN + stop. 未启动时关闭开关不会创建定时器或进程. 重复启用复用已初始化进程; 尚未开始发送的连续配置可合并为最新快照, 不要求短暂启用已经被停用覆盖的进程.

不提供进程启动通知或启动后的自动配置重发. 触发启动的 applyConfig() 在观察者等待 INIT 完成后发送自身快照. 显式 shutdown() 后再次 init() 只完成进程生命周期, 需要后续 applyConfig() 才发送业务配置. 已有进程时发送本次仍有效的变更, 包括关闭配置, 不因其他业务仍需要 Worker 而漏发关闭.

NativeWorkerService.send() 将子 Service 的消息加入父级唯一队列, 执行时核验进程状态, PID, 错误状态和 INIT 状态, 防止检查后等待队列造成状态陈旧. 正常停止且尚未初始化时返回 null, 不启动进程或发送; 未完成初始化, 异常进程或已释放状态直接拒绝, 不吞错继续. 实际回复保持 Buffer, 不用空 Buffer 伪造未发送时的成功. INIT/SHUTDOWN 在已持有队列的操作内直接调用底层 send(), 不再次入队. Mouse Trail 收到非空成功结果时只抛 Error, 不将进程标记为异常或主动断连; 父级不向子 Service 暴露 rejectResponse(). INIT 身份和 SHUTDOWN 结果校验仍保留底层拒绝路径. handler 或 send 失败只传播错误, 不恢复已更新的子 Service 配置.

定时器不占用队列等待, 到期后才入队复查是否仍无需求, 并确认自身未被取消或替换. 重复关闭不重置已有期限. 重新启用会取消计时, 已入队的旧关闭任务也不能关闭重新启用后的进程. 显式 init()/shutdown() 取消待关闭计时; shutdown()/dispose() 不等待 3 秒, dispose() 同时拒绝后续子 Service 变更.

已保存的启用配置不等于实际运行状态. 应用关闭配置完成表示需求已更新, 已初始化的 Worker 已确认关闭配置并释放轨迹资源, 并按需安排关闭, 不表示进程已经退出. Config RPC 保存成功不等待异步进程应用完成. 初始配置应用失败使 Backend 初始化失败; 后续保存触发的应用错误和延迟关闭错误记录到 console.error, 不回滚已保存配置, 不自动重试或强杀; 初始化失败后也不会自动重发 INIT. 配置同步被拒绝或确认无效时直接传播错误, 不自动重发. 页面显示加载和保存错误, 加载失败保持只读, 保存失败保留编辑值而不自动回滚或重试.

## 包格式

每包为 `[uint32 payloadLength][uint32 id][message]`. 所有 uint32 均为 little-endian. payloadLength 不包含自身的 4 字节, 包含 id. 请求 payload 长度为 4-4096 字节.

回复使用相同 id, message 为 `[uint8 success][result]`. success 只允许 0 或 1, 回复 payload 长度为 5-4096 字节. success=0 时 result 为原生处理器的错误文本, Backend 只传播固定错误说明.

| ID | 操作 | 请求 message | 成功 result | 接收方处理器 |
| --- | --- | --- | --- | --- |
| 1 | INIT | 空 | uint32 PID + 32 字节 ASCII token | C++ NativeWorkerService::_handleInit |
| 2 | SHUTDOWN | 空 | 空, 刷新回复后退出 | C++ NativeWorkerService::_handleShutdown |
| 3 | MOUSE_TRAIL_UPDATE_CONFIG | UTF-8 JSON | 空 | C++ DesktopOverlayService::onMessage |
| 4 | DESKTOP_BOARD_UPDATE_CONFIG | UTF-8 JSON | 空 | C++ DesktopOverlayService::onMessage |
| 0x80000001 | HELLO, C++ 调 TS | 空 | UTF-8 字符串 hello | main 的 NativeWorkerService |

一个连接同一时间只有一个 TS 发起的请求在途. C++ 反向调用使用独立 ID, 不与该请求的回复混淆, 不增加 requestId 或通用 RPC 方法名. NativeWorker 匹配在途请求的回复 ID, 其他消息交给 onMessage 回调, 由 Service 按业务 ID 路由. NativeWorker 校验回复 success, Service 校验对应结果结构; 空请求不允许尾随字节.

## 初始化

1. NativeWorkerService 构造时注册 onMessage 回调, 不自动创建进程. 内部 init() 进入 Service 队列, 已初始化且进程运行时直接完成; 否则等待 NativeWorker.start(), 不创建第二个进程.
2. NativeWorker 生成随机 token 并监听本次启动专用的 Windows 命名管道.
3. NativeWorker 使用 ApplicationPaths 提供的固定可执行文件路径, 以固定参数数组传入管道路径和 token. 不提权, 不开启网络监听服务.
4. C++ Worker 连接一次管道. NativeWorker.start() 完成并返回 PID 和 token, NativeWorkerService 随后通过 send() 发送 INIT.
5. C++ NativeWorkerService::_handleInit() 拒绝重复初始化和非空消息, 通过自身的 _sendHello() 调用 TS 并校验结果, 然后返回自身 PID 和启动 token. TS NativeWorkerService 校验二者后才标记业务初始化完成; 底层 running 状态仅表示进程已连接.
6. 生命周期初始化不通知子 Service 或重发配置. 观察者触发的初始化完成后, 原 applyConfig() 继续调用父级 send(), 由发送入口检查状态并发送本次快照.

初始化请求不向未验证的连接发送 token. PID 和 token 将连接绑定到本次启动, 不构成不同 Windows 用户之间的安全沙箱.

## C++ 调用 TS

1. C++ 的 NativeWorkerService::_sendHello() 在同一管道发送 HELLO 空消息并等待回复.
2. TS 的 NativeWorker 即使正在等待 INIT 回复, 仍将不同 ID 的消息交给 onMessage 回调. NativeWorkerService 按 HELLO ID 分发到自身的 hello 处理方法.
3. NativeWorkerService 验证消息为空并通过 respond() 回复 hello 字符串; NativeWorker 只负责沿用指定 ID 和成功标志封包.
4. C++ 校验回复 ID, 成功标志和字符串, 确认往返完成后才继续 INIT. TS 普通拒绝会作为 INIT 失败向上传播, 不自动重发 HELLO 或重新初始化.

hello 是身份确认完成前的纯通信示例, 只能返回固定字符串, 不读写业务状态或调用系统能力. 后续具有权限或副作用的 host 调用必须在身份确认后开放, 不能直接沿用这个初始化时机.

## 子 Service 消息分发

NativeWorker 先匹配在途请求的回复, 其余消息进入 NativeWorkerService 注册的 onMessage 回调. 父 Service 优先处理自身的 HELLO, 其他请求按基类列表顺序调用子 Service 的 onMessage(id, message).

返回值同步表达是否认领消息, 不代表处理成功. 第一个返回 true 的子 Service 负责处理及所需回复, 后续子 Service 不再收到该请求, 不做广播. 全部返回 false 时沿用底层未知消息拒绝逻辑; 处理器抛错直接传播, 不转交其他子 Service 重试. INIT/SHUTDOWN 的回复不进入子 Service 分发. MouseTrailService 当前继承默认实现, 不认领任何消息.

C++ 侧由 NativeWorkerService::onPipeMessage() 先处理生命周期消息, 其余消息在 INIT 校验后交给子 Service 的 onPipeMessage(), 不按每个业务函数添加父级转发函数. getDesktopOverlayService() 返回持有的 DesktopOverlayService 引用. 子 Service 返回 std::optional<Bytes>, std::nullopt 表示未认领, 已认领结果即使 Bytes 为空也表示成功; 业务拒绝抛错, 不尝试其他处理器. 未认领消息由父 Service 拒绝. DesktopOverlayService 自行识别 MOUSE_TRAIL_UPDATE_CONFIG 并调用私有 handleUpdateConfig(). 当前只有一个原生子 Service, 不建立动态注册表或继承体系.

## 退出

1. NativeWorkerService.shutdown() 与 init() 进入同一 Service 队列, 不并发执行完整业务初始化和关闭流程.
2. 对已初始化且运行中的进程, NativeWorkerService 先通过 send() 发送 SHUTDOWN. shutdown handler 要求已经初始化且消息为空, 标记退出并返回空结果.
3. C++ 主循环写入并刷新确认包后退出. NativeWorkerService 验证结果确实为空, 再通知 NativeWorker 预期正常关闭, 正常 EOF 不报告为连接故障.
4. NativeWorkerService 随后等待 NativeWorker.stop() 关闭连接并确认 ChildProcess close. 预期退出即使发生在 stop() 调用前也不报告为意外退出. shutdown() 后允许下一次显式 init(); dispose() 后不再接受 init().

BackendApplication 正常退出时先注销配置监听, 再调用 dispose(). 没有前端或 Renderer 生命周期绑定; 启动时根据保存配置决定是否需要 init(), 不无条件启动.

## 错误边界

- 连接和单次请求期限为 10 秒. 超时或 I/O 错误只报告失败, 不重启, 重连或重发.
- 无效帧或身份属于输入拒绝, 不接管该连接. handler 的普通拒绝直接传播, 不自动改写业务状态.
- 退出超时不强杀. 正常显式 shutdown/dispose 负责连接关闭与等待进程退出, 不新增失败驱动的资源重建或备用路径.
- Worker 遇到管道 EOF 或 I/O 错误时返回非零退出码, 不进入重连循环.
- 任何后续恢复, 回滚, 重试或强制终止策略仍须单独确认.

## 覆盖窗口配置

MOUSE_TRAIL_UPDATE_CONFIG 同时承载启用, 更新和关闭, 不拆分操作 ID. C++ NativeWorkerService 拒绝 INIT 前的配置请求; DesktopOverlayService 校验所有字段后才应用原生运行时并替换进程内配置, 不再次落盘. 未收到配置时不构造替代默认配置. hold 模式另外校验物理按键能否映射为 Windows 输入, 不可映射时直接拒绝, 不替换成默认键.

每个 message 是一个完整的 UTF-8 JSON 对象, 不含终止符. 仅替换对应功能的配置. `ddjson` 解析后按字段读取原始类型, 校验范围后再转换为运行时类型.

- 两者都需要 `color` (#RRGGBB), `width` (整数 1-24), `opacity` (整数 10-100).
- 轨迹还需要 `isEnabled` 和 `hasParticles` (布尔值), `triggerMode` (hold 或 always), `triggerKey` (物理键名), `duration` (整数 100-2000). `shouldForceUac` 仅供 Backend 使用.
- 画板还需要 `wakeKey` (可映射的物理键名) 和 `drawButton` (left, right 或 both).

triggerKey 与共享 serializer 一致, 匹配 `[A-Za-z][A-Za-z0-9]{0,63}`, 并拒绝 Unidentified. TS 发送前使用共享 serializer 校验; C++ 独立检查长度, 枚举, 字符和范围. 校验失败回复 success=0, 不修改已接收配置; 成功回复空 result. TS 检查成功 result 为空, 普通拒绝或异常确认均不触发自动重发或回滚.

后续多个原生能力可以共用一个 Worker, 按实际使用者管理生命周期. 当前不为尚未实现的功能建立注册表或引用计数框架.

## 轨迹运行时

- 原生实现集中在 src/desktopOverlay/. DesktopOverlayService 持有共享钩子和两个具体窗口, 不持有窗口句柄或绘制资源. MouseTraceWindow 使用轨迹目录中的 MouseTraceRender; BoardWindow 直接持有 BoardRender. 两者继承 graphics/Render, 由基类管理各实例独立的 GDI+, 展示 Surface, 坐标和窗口提交. 白板另用 history Surface 缓存已完成操作, 普通预览只合成缓存, 完成时增量追加, 撤销后重建历史像素. 目录现状见 [AI_CONTEXT.md](src/desktopOverlay/AI_CONTEXT.md).
- 进程入口在主线程创建常驻 HWND_MESSAGE 窗口, 随后启动 pipe 线程运行串行收包及回包循环, 主线程运行 Win32 消息循环. pipe 线程通过 SendMessageW 将栈上的请求交给主线程调用 NativeWorkerService::onPipeMessage(), 接收结果或异常后再回复管道. INIT 的反向 HELLO 握手在主线程 handler 中完成, 此时 pipe 线程等待同步派发返回. DesktopOverlayService 只保存一份已接受配置, 启停和更新均直接在所属主线程完成. 关闭配置释放资源后确认成功, 不退出消息循环, 也不等待 Backend 的 3 秒进程空闲计时. SHUTDOWN 回复并 flush 后, pipe 线程通知主线程退出, 主线程再 join; pipe I/O 错误同样通知主线程, join 后继续向入口传播, 不重连或重试.
- WH_MOUSE_LL 记录鼠标移动的物理坐标; WH_KEYBOARD_LL 使用 scanCode 和 extended 标志区分物理键, 少量特殊键按 virtualKey 识别. 钩子始终 CallNextHookEx, 不屏蔽键鼠操作, 不做绘制或外部 I/O. 控件启用时读取按键当前状态, 后续由键盘事件维护 hold 状态.
- 时间戳基于 steady_clock, 以最多 250Hz 记录轨迹, 历史上限 512 点和 256 粒子. 松开按键只停止发射, 尾迹按配置持续时间自然消失; 再次按下开始独立笔画, 不连接旧尾迹. 粒子沿运动发射并随时间偏移, 开关关闭时清空粒子.
- 主线程设置 per-monitor DPI awareness, 创建 layered, transparent, topmost, toolwindow, noactivate 的窗口. 各 renderer 使用全虚拟桌面尺寸的预乘 alpha DIB 和 UpdateLayeredWindowIndirect, 合并前后局部内容范围提交. 轨迹空帧也提交透明像素而不隐藏; 白板清为 alpha-1 命中背景后合成历史与当前操作, 不叠加上次预览. 首次提交和前后内容均为空时提交全画布. 支持负坐标, 不进行内容驱动的尺寸或原点调整.
- 正常停用或服务析构时在主线程卸载钩子, 销毁窗口和定时器. 启动错误直接回复失败. `ddwin_msg_loop` 在 GetMessage 返回 -1 时继续取消息, 不读取退出码. 管道未完成时循环提前结束或绘制异常仍记录 stderr 并非零退出.
- 本实现是独立编写的 Win32/GDI+ 代码, 仅查阅 oink 的轨迹概念, 未引入其源码或依赖. 非提权进程不覆盖 UAC 安全桌面, 不保证独占全屏覆盖; 混合 DPI 多屏切换仍需人工验证.

## 鼠标抓取

## 绘制