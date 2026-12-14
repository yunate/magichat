# dd 功能快照

快照基于 `dd` 子模块 `3f400aa`. 原生构建前由 [update-dd.bat](update-dd.bat) 同步上游 `main`, 同步失败时停止构建. 下表路径相对 [dd/projects](dd/projects/), 实际签名和行为以当前源码为准.

## ddbase

| 需求 | 目录和入口 |
| --- | --- |
| 整数别名, 作用域清理, 禁止复制 | `dddef.h`, `ddexec_guard.hpp`, `ddnocopyable.hpp` |
| 路径, 目录, 目录变化监视 | `file/ddpath.h`, `file/dddir.h`, `file/dddir_spyer.h` |
| 文件读写, 大文件, INI | `file/ddfile.h`, `file/ddbig_file_utils.h`, `file/ddini_file.h` |
| 文件流, 内存流, 流视图 | `stream/ddfile_stream.h`, `stream/ddmemory_stream.h`, `stream/ddstream_view.h` |
| 字符串, JSON, URL, 树 | `str/ddstr.h`, `str/ddjson.h`, `str/ddurl.hpp`, `str/ddtree.h` |
| 序列化 | `pickle/ddpickle.h`, `pickle/ddidata_parser.h` |
| 命令行, 环境, 时间, 日志, 错误码 | `ddcmd_line_utils.h`, `ddenvironment.h`, `ddtime.h`, `ddlog.hpp`, `dderror_code.h` |
| 位图, 颜色, 数学, 随机数 | `ddbitmap.h`, `ddcolor.h`, `ddmath.h`, `ddrandom.h` |
| 任务队列, 线程, 事件, 异步, 协程 | `thread/ddtask_queue.h`, `thread/ddtask_thread.h`, `thread/ddevent.h`, `thread/ddasync.h`, `coroutine/ddcoroutine.h` |
| IOCP, 共享内存 | `iocp/ddiocp.h`, `windows/ddshared_memory.h`, `ipc/ddshared_memory_ipc.h` |
| 进程, 注册表, COM, 资源 | `windows/ddprocess.h`, `windows/ddregister.h`, `windows/ddcom_utils.h`, `windows/ddresource_util.h` |
| TCP, UDP, TLS, DNS, HTTP | `network/ddtcp.h`, `network/ddudp.h`, `network/ddtls.h`, `network/dddns_factory.h`, `network/http/` |

## ddwin

| 需求 | 目录和入口 |
| --- | --- |
| 原生窗口, 消息循环, 窗口工具 | `ddnative_window.h`, `ddmsg_loop.h`, `ddwindow_utils.hpp` |
| 窗口键鼠消息 | `ddkeyboard.h`, `ddmouse.h` |
| 控件, 布局, 样式 | `control/ddwindow.h`, `style/ddlayout.h`, `style/ddstyle.h` |
| Direct2D 绘制 | `graphics/d2d/ddd2d.h`, `graphics/d2d/ddd2d_render_target.h` |

## 接入注意事项

- `ddkeyboard::on_msg` 对带扫描码的 Ctrl, Shift 和 Alt 按下及抬起消息区分左右键. 通用唤醒键匹配由调用方处理.
- [build-ddbase.bat](build-ddbase.bat) 只构建 `ddbase`. 使用 `ddwin` 时还需单独构建并链接, 参见 [NativeWorker 构建脚本](../native-worker/src/build-native.bat). `ddhook`, `ddpra`, `ddtools` 是独立项目.
- [dddir.h](dd/projects/ddbase/file/dddir.h) 的 `dddir::is_path_exist` 接受宽字符串路径. Windows 下可直接传 `path.native()`.
- [ddfile.cpp](dd/projects/ddbase/file/ddfile.cpp) 的 `ddfile::create_or_open(path, true)` 仍使用 `OPEN_ALWAYS`, 缺失时可能创建文件. 事先检查存在性不能消除并发删除的竞态. 返回的对象由调用方释放, 可用 `std::unique_ptr<ddfile>` 管理. `read` 返回实际读取字节数.
- [ddjson.h](dd/projects/ddbase/str/ddjson.h) 的 `ddjson::parse` 返回解析结果. 检查 `successful` 后读取 `jv`, 先用 `is_obj` 或 `is_s64` 等确认类型, 再调用对应的 `as_*`.