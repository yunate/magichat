# 可编辑绘制操作

当前实现: `BoardOperationDrawer` -> [EditableDrawer](editableDrawer.h) -> [RectangleDrawer](rectangleDrawer.cpp). 通用层不保存矩形或顶点数组. 铅笔仍直接继承 `BoardOperationDrawer`.

## 编辑契约

| 子类接口 | 职责 |
| --- | --- |
| `drawControl(surface)` | 绘制控制线和控制点, 返回裁剪后的绘制范围 |
| `hitTest(position)` | 返回命中点, `NONE`, `MOVE` 或 `RESIZE` 操作类型, 以及对应光标 |
| `onMove(offset)` | 按相邻事件的增量移动所有点 |
| `onResize(hit, offset)` | 由具体工具解释 `hit.controlIndex`, 根据位移更新几何 |

[EditableDrawer](editableDrawer.cpp) 在按下时记录 `_hitTest`, `_previousPoint` 和 `_dragButton`. 拖动时用当前位置减去 `_previousPoint`, 调用 `onMove` 或 `onResize` 后再更新 `_previousPoint`. 拖动中不重新命中, 匹配抬起时处理最后一次偏移.

`EditHitTest` 记录命中位置和控制点编号, 不规定控制点的几何含义. 矩形用编号区分角点和边中点并决定缩放轴, 折线可以直接用顶点下标.

`RectangleDrawer` 只保存当前 `_start` 和 `_end`. 无状态的 [RectEditControl](rectEditControl.h) 根据两个端点绘制虚线框和八个控制点, 执行命中检测, 平移和缩放. `hit.point` 保留施加正圆约束前的控制点位置, 避免连续移动时丢失长边的位移. 正圆创建和角点缩放取短边, 边中点缩放固定对边中点. 创建时退化成点或线则直接提交.

松手后仍可编辑当前图形. 点击画布空白时结束当前操作, 由同一次按下按左右键绑定开启下一笔. 工具栏按下不启动新笔. 铅笔保留单点, 零面积图形和长度不足 3 px 的箭头或直线不入历史, 不清空重做分支. `Ctrl+Z` 先结束当前操作再撤销最新一笔, 绘制和拖动中也适用. `Ctrl+Y` 恢复最终内容而不显示控制框. `Esc` 丢弃当前操作, 保留重做分支.

<details>
<summary>已弃用的矩形中间层提案, 不代表当前实现</summary>

## 核心决策

一次操作可以包含一次创建和多次编辑. 松开鼠标只结束当前拖动, 提交操作才调用 `onFinish()`. 此前实例始终由 `BoardRender::_currentDrawer` 持有, 不修改历史缓存.

`EditableBoardOperationDrawer` 只管理编辑交互, 不持有 `RECT _editRect`, 也不要求子类提供矩形. `hitTest()` 回答命中了什么, 具体几何子类决定拖动它意味着什么. 例如矩形角点用于缩放, 折线顶点用于改变折线路径.

```mermaid
classDiagram
    IDrawer <|-- BoardOperationDrawer
    BoardOperationDrawer <|-- PenDrawer
    BoardOperationDrawer <|-- EditableBoardOperationDrawer
    EditableBoardOperationDrawer <|-- RectEditableBoardOperationDrawer
    RectEditableBoardOperationDrawer <|-- RectangleDrawer
    EditableBoardOperationDrawer <|-- PolylineDrawer
    class EditableBoardOperationDrawer {
        <<abstract>>
    }
    class RectEditableBoardOperationDrawer {
        <<abstract>>
    }
    class PolylineDrawer {
        <<future>>
    }
```

| 类型 | 拥有的数据和行为 | 不负责 |
| --- | --- | --- |
| `BoardOperationDrawer` | 现有操作生命周期, 样式快照, 脏标记, 光标回调 | 编辑几何和历史管理 |
| `EditableBoardOperationDrawer` | 创建与编辑阶段, 悬停目标, 拖动目标, 按钮和按下坐标, 输入与绘制顺序 | 控制点数量, 坐标存储, 点线命中算法和变换规则 |
| `RectEditableBoardOperationDrawer` | 唯一的当前 `RECT _editRect`, 拖动前矩形快照, 八个控制点, 四条边, 移动和缩放 | 方框, 圆形或椭圆的实际着色 |
| `RectangleDrawer` | `shape`, `filled`, 正圆约束, GDI+ 内容绘制 | 重复保存 `_start`, `_end` 或维护第二份矩形 |
| `PenDrawer` | 现有自由笔画 | 不接入编辑状态机 |

`RectEditableBoardOperationDrawer` 中的 Rect 描述编辑框, 不是内容. 圆和椭圆也使用矩形编辑框. 未来折线可直接继承通用编辑基类, 以顶点数组作为唯一几何数据.

## 命中契约

以下为建议的 C++ 接口草图, 仅供继承链内部使用. `BoardRender` 仍只依赖 [BoardOperationDrawer](boardOperationDrawer.h).

```cpp
enum class EditHitKind { NONE, POINT, SEGMENT };

struct EditHit {
  EditHitKind kind = EditHitKind::NONE;
  std::size_t index = 0;
};

struct EditDrag {
  EditHit target;
  POINT origin;
  MouseButton button;
};
```

- `kind` 表示几何类别, `index` 在该类别内由子类解释. `NONE` 时忽略编号. 不把 `MOVE`, `RESIZE` 或 `TOP_LEFT` 放进通用命中枚举.
- 输入是 `BoardRender::toLocal()` 转换后的画布局部像素坐标. `hitTest(POINT) const` 无副作用, 不设置光标, 不改变几何, 不依赖上一帧是否已经画出控制点.
- 拖动目标按值保存, 不保存顶点指针或迭代器. 从按下到匹配抬起期间保持编号稳定, 不在移动中重新命中或改变拓扑. 悬停结果只用于反馈, 按下时必须重新命中.
- 子类从同一份几何生成可见控制点和命中区域. 优先点, 再线, 最后空白. 多个点重叠取最近者, 距离相同按固定编号排序. 可见点建议 7x7 px, 命中范围 11x11 px, 线段命中容差 4 px. 这些是首版建议值, 不加入持久化配置.

| 几何 | `POINT` | `SEGMENT` | `NONE` |
| --- | --- | --- | --- |
| 矩形编辑框 | 八个缩放柄之一 | 四条有限边之一, 拖动整体 | 内部和外部空白均不命中 |
| 折线示例 | 第 i 个顶点, 仅移动该点 | 第 i 到 i+1 个顶点间的有限线段, 可定义为整体平移 | 不把折线包围矩形当成可拖动边 |

## 通用编辑基类

```cpp
class EditableBoardOperationDrawer : public BoardOperationDrawer {
public:
  bool onMouseEvent(const MouseEvent& event) final;
  RECT draw(Surface& surface) final;
  void onFinish() final;
  void clear() final;

protected:
  using BoardOperationDrawer::BoardOperationDrawer;
  virtual bool onCreateMouseEvent(const MouseEvent& event) = 0;
  void enterEditing();
  virtual EditHit hitTest(POINT position) const = 0;
  virtual HCURSOR cursorFor(EditHit hit) const = 0;
  virtual void beginEdit(const EditDrag& drag) = 0;
  virtual void updateEdit(const EditDrag& drag, POINT position) = 0;
  virtual void endEdit() = 0;
  virtual RECT drawContent(Surface& surface) = 0;
  virtual RECT drawControls(Surface& surface) = 0;
  virtual void clearGeometry() = 0;
};
```

`drawContent()` 和 `drawControls()` 的 `RECT` 返回值是绘制像素范围, 服从 `IDrawer` 契约, 不是编辑模型. 折线即使没有矩形编辑框, 也可以返回所有线段和控制点覆盖的像素范围.

| 阶段 | 输入 | 动作 |
| --- | --- | --- |
| `CREATING` | 创建所需的按下, 移动, 抬起 | 转发给 `onCreateMouseEvent()`. 子类在有效开始时调用一次 `onBegin()`, 几何就绪时调用 `enterEditing()` |
| `EDITING` | 移动 | 命中并更新悬停光标. 不改变几何 |
| `EDITING` | 左键或右键按下命中点或线 | 保存 `EditDrag`, 调用 `beginEdit()` 保存几何快照, 进入 `DRAGGING` |
| `DRAGGING` | 移动 | 调用 `updateEdit()`, 用按下时的快照和总位移计算结果 |
| `DRAGGING` | 匹配按钮抬起 | 先处理最终坐标, 再调用 `endEdit()`, 释放快照并回到 `EDITING`, 重新命中更新光标 |
| `EDITING` | 左键或右键按下未命中 | `onFinish()` 并返回 `false`, 让同一次按下启动下一笔 |
| 当前操作 | 工具栏首次按下 | 使用已有 `finishCurrentOperation()` 提交, 工具栏仍接收点击 |

完成以继承的 `isFinished()` 为准, 不重复维护完成标志. `DRAGGING` 时其他按钮不能抢占或结束拖动. `onFinish()` 结束仍在进行的编辑手势, 清理悬停与快照, 保留最终几何, 调用父类 `onFinish()` 恢复十字光标. `clear()` 释放交互状态并清理几何, 不提交历史. 仅移入工具栏不提交, 从画板开始的拖动经过工具栏仍由画板接收匹配抬起.

通用层不假设首次抬起就进入编辑. 矩形子类可以首次抬起即就绪, 折线子类可以在多次点击后才调用 `enterEditing()`. `cursorFor()` 返回借用的系统光标, 由基类通过 `setCursor()` 应用. 进入编辑时立即恢复可见光标, 不等待下一次移动.

## 矩形编辑框

`RectEditableBoardOperationDrawer` 在创建阶段记录起点和按钮. 创建结束后只保留规范化矩形作为当前几何, 通过 protected 只读访问器供 `RectangleDrawer::drawContent()` 使用. 控制点按以下顺序从矩形计算, 不单独存储八份坐标.

```text
0 NW -------- 1 N -------- 2 NE
  |                          |
7 W                        3 E
  |                          |
6 SW -------- 5 S -------- 4 SE
```

| 命中 | 拖动规则 | 系统光标 |
| --- | --- | --- |
| 0, 4 | 固定对角点, 调整两轴 | `IDC_SIZENWSE` |
| 2, 6 | 固定对角点, 调整两轴 | `IDC_SIZENESW` |
| 1, 5 | 固定对边, 调整高度 | `IDC_SIZENS` |
| 3, 7 | 固定对边, 调整宽度 | `IDC_SIZEWE` |
| 边 0, 1, 2, 3 | 依次为上, 右, 下, 左. 按总位移平移四边 | `IDC_SIZEALL` |
| 未命中 | 不移动当前图形 | `IDC_CROSS` |

- 角点和边中点用暗色中心及白色描边绘制. 四条边可以只参与命中, 不画可见辅助线. 圆和椭圆命中包围框的边, 不是曲线本身. 实心图形内部也不触发移动.
- 拖动从按下前的矩形快照计算, 保留鼠标与控制点中心的偏移, 防止第一帧跳动. 越过对边时允许翻转, 归一化输出矩形, 不更换原始拖动目标. 角点翻转后按当前对角方向更新光标.
- 矩形层负责约束计算, 具体图形只声明是否锁定正方形. 方框和椭圆自由缩放. 正圆创建和角点缩放固定对角, 取宽高中较短的一边. 正圆边中点缩放固定对边中点, 取拖动轴长度作为边长, 另一轴以原中心对称伸缩.
- 几何允许零宽或零高, 不用 `IsRectEmpty()` 判断操作是否存在. 保留现有点和线的绘制. 建议首版对创建时已退化为点或线的图形直接提交, 避免重叠控制点遮住内容. 缩放中经过零尺寸仍保留手势, 允许继续翻转.

## 事件交接与历史

[BoardRender](boardRender.cpp) 目前忽略 `onMouseEvent()` 的返回值. 建议保留 `bool` 签名, 只在下列条件同时满足时把同一事件交给新操作一次:

1. 事件到达前已有当前操作, 且事件为有效左键或右键按下.
2. 旧操作返回 `false`, 表示没有消费本次输入.
3. 旧操作已 `isFinished()`, 并由 `finishOperation()` 移入历史.

此时按当前 `left` 或 `right` 配置创建下一笔, 传入原始按下事件并检查其完成状态. 不递归分发. 返回 `false` 但尚未完成时仍保留原实例, 防止误切换多阶段工具. 这里的消费仅指操作之间的交接, 不改变 [BoardWindow](boardWindow.cpp) 对系统输入的拦截规则.

例如右键画框, 松开后左键拖角缩放, 再用左键点击空白处画笔. 前两次手势属于同一方框实例, 最后一次按下先提交方框再开始铅笔, 不需要额外点击. 点击工具栏则只提交, 不在画板启动新笔.

`draw()` 先画内容, 仅在未完成的 `EDITING` 和 `DRAGGING` 阶段叠加控制点, 返回两者裁剪到画布后的并集. 控制点显示或消失也要触发重绘. 沿用[现有历史缓存](DESIGN.md)的前后帧范围并集清除旧像素. 已完成实例再次 `draw()` 时只画内容, 不将编辑标记写进历史. 整次创建和多次编辑只占一个历史项.

## 待确认的快捷键

当前 `BoardRender::undo()` 和 `redo()` 在存在当前操作时直接返回. 引入编辑阶段后, 用户松开鼠标时仍有当前操作. 建议在 `EDITING` 下 `Ctrl+Z` 先提交再撤销当前图形, `Ctrl+Y` 可恢复最终几何但不恢复控制点. `Esc` 建议丢弃未提交图形并保留之前的重做分支. 创建或拖动中是否允许取消需单独确认. 这些是交互建议, 不属于现有行为.

## 验收场景

- 方框首次抬起出现八个控制点. 按下任一控制点不会创建新笔, 其他按钮抬起不打断拖动. 仅收到按下和抬起也使用最终坐标.
- 覆盖八个点, 四条边, 点线重叠, 边线延长线, 实心内部和画布边缘. 缩小或移动后原位置无控制点残影.
- 正圆角点及边中点缩放始终等宽高, 椭圆允许改变比例. 反向拖动, 跨过对边和退化图形行为可预测.
- 空白按下只创建一次后续操作. 工具栏悬停不提交, 点击提交. 编辑拖动跨过工具栏释放不丢失.
- 多次移动和缩放后提交, 撤销及重做仅处理一个历史项. 历史缓存增量追加与完整重建像素一致, 均无控制点.
- 在 `native-tools/native-worker/.test/` 使用不含矩形编辑框的多点测试 drawer, 验证多次点击创建, 点与线的独立命中语义, 以及未完成时返回 `false` 不触发新操作.

</details>