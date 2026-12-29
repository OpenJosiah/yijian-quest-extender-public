# 核心扩展系统 · 任务事件队列

完成任务 101 时，规则又完成了 303。如果队列里已经有接取 202 的通知，三条事件应该按什么顺序执行？如果 303 又让 101 重新完成，是否会无限循环？

[任务状态模型](include/Quest/QuestStateEventModel.hpp)来自核心扩展系统 v2.0.1。它只接收任务编号和状态，队列中不保存引擎对象。重复通知不会触发第二次，同一任务从接取变为完成则会保留两个事件。

## 跑一次连锁

需要 CMake 3.20 及以上和支持 C++20 的编译器。在源码目录中执行

```shell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

在 Windows 上使用 Visual Studio 多配置生成器时运行 `build\Release\quest_demo.exe`。使用 Ninja 或 Make 单配置生成器时运行 `./build/quest_demo`。

[示例](demo.cpp)用三个虚构编号演示一条连锁。运行后会看到

```text
101 finished
202 requested
303 finished
```

101 产生的新事件排在队尾。303 试图重新完成 101 时，本轮队列已经登记过这次完成，处理到这里结束。

## 接入顺序

| 阶段 | 调用 | 作用 |
| --- | --- | --- |
| 读取记录 | `seed` | 建立状态基线，不发事件 |
| 状态变化 | `observe` | 更新基线，只将接取、失败和完成放入队列 |
| 消费 | `pop` | 按到达顺序取下一条，处理过程中允许追加 |
| 清除记录 | `forget` | 移除基线，保留已排队的通知与本轮去重记录 |
| 队列排空 | `finish_chain` | 允许下一轮再触发同一事件 |
| 切换存档 | `reset` | 丢弃上一份存档的基线、队列和本轮记录 |

模型由单个调用方串行驱动。[十组回归用例](tests/QuestStateEventModelTests.cpp)覆盖重复通知、即时完成、链式触发、读档和切档。

## 同系列

[便利性扩展](https://github.com/OpenJosiah/yijian-convenience-extender-public)　/　[蓝图工坊](https://github.com/OpenJosiah/yijian-blueprint-workshop-public)　/　[万象工坊](https://github.com/OpenJosiah/yijian-fx-studio-public)　/　[联机扩展](https://github.com/OpenJosiah/yijian-online-extender-public)

本仓库收录《逸剑风云决》非官方 Mod 工具链的部分源码。不包含游戏接入、具体任务和奖励配置。可以离线运行示例和测试。未附开源许可证，其他用途请先联系作者。
