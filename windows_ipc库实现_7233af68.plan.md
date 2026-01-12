---
name: Windows IPC库实现
overview: 设计并实现一个基于Windows共享内存和事件同步的高性能IPC库，包含核心类封装、生产者-消费者示例、以及性能测试框架。
todos: []
---

# Windows 高性能 IPC 库实现计划

## 架构设计

### 核心组件

1. **SharedMemory** - 封装 Windows 共享内存

   - 使用 `CreateFileMapping` / `OpenFileMapping` 创建/打开
   - 使用 `MapViewOfFile` 映射到进程地址空间
   - RAII 管理，自动清理资源
   - 支持指定大小和命名

2. **Event** - 封装 Windows 事件对象

   - 使用 `CreateEvent` / `OpenEvent` 创建/打开
   - 支持信号/重置操作
   - RAII 管理

3. **IPCChannel** - 高级通信通道

   - 组合 `SharedMemory` + `Event`（读/写事件对）
   - 提供结构化数据读写接口
   - 支持固定消息块（如每条消息<=4KB）的数据结构传输
   - 自动同步机制



### 数据流设计

```
生产者进程                   共享内存区域                  消费者进程
┌─────────────┐              ┌──────────────┐            ┌─────────────┐
│ IPCChannel  │───写入数据───▶│ 缓冲区(循环) │◀───读取数据──│ IPCChannel  │
│ (Producer)  │              │ + 元数据     │            │ (Consumer)  │
│             │───设置写事件─▶│              │◀───等待读事件─│             │
│             │◀──等待写完成─│              │───设置读完成─▶│             │
└─────────────┘              └──────────────┘            └─────────────┘
```

## 文件结构

```
IPC/
├── CMakeLists.txt              # 主构建文件
├── README.md                    # 项目说明
├── include/
│   └── ipc/
│       ├── shared_memory.h   # SharedMemory 类
│       ├── event.h           # Event 类
│       ├── ipc_channel.h     # IPCChannel 类
│       └── ipc.h             # 统一头文件
├── src/                         # 实现文件（如需）
│   └── (可选，如果非 header-only)
├── examples/
│   ├── CMakeLists.txt
│   ├── producer.cpp            # 生产者示例
│   └── consumer.cpp            # 消费者示例
├── tests/
│   ├── CMakeLists.txt
│   ├── test_shared_memory.cpp  # SharedMemory 单元测试
│   ├── test_event.cpp          # Event 单元测试
│   └── test_channel.cpp        # IPCChannel 单元测试
└── benchmarks/
    ├── CMakeLists.txt
    ├── benchmark_ipc.cpp       # IPC 性能对比测试
    └── compare_pipe.cpp        # 与命名管道对比
```

## 实现细节

### SharedMemory 类 (`include/ipc/shared_memory.hpp`)

```cpp
class SharedMemory {
    // 创建/打开共享内存
    // RAII 管理映射和文件映射句柄
    // 提供 GetAddress() / GetSize() 访问接口
};
```

### Event 类 (`include/ipc/event.hpp`)

```cpp
class Event {
    // 创建/打开事件
    // Signal() / Wait() / Reset() 操作
    // 支持超时等待
};
```

### IPCChannel 类 (`include/ipc/ipc_channel.hpp`)

```cpp
template<typename T>
class IPCChannel {
    // 初始化共享内存和事件对
    // Write(const T& data) - 写入数据并通知
    // Read(T& data) - 等待并读取数据
    // 支持循环缓冲区或单元素传输
};
```

### 生产者-消费者示例 (`examples/`)

- **producer.cpp**: 创建 IPCChannel，循环写入结构化数据（如包含时间戳的数据结构）
- **consumer.cpp**: 连接 IPCChannel，循环读取并处理数据
- 演示完整的同步流程和错误处理

### 性能测试 (`benchmarks/`)

- 延迟测试：测量单次数据传输延迟
- 吞吐量测试：测量单位时间内传输的数据量
- 对比基准：与命名管道、本地 socket 等传统 IPC 方式对比

## 技术要点

1. **零拷贝设计**: 直接映射共享内存，避免数据拷贝
2. **RAII 资源管理**: 所有 Windows 句柄自动释放
3. **异常安全**: 关键错误抛异常，可恢复错误返回状态码
4. **模板化接口**: 支持任意 POD 结构体传输
5. **同步机制**: 双事件（读就绪/写完成）实现高效同步
6. **命名约定**: 使用统一的前缀命名共享内存和事件对象

## CMake 配置

- C++17 标准
- 编译为静态库（或 header-only）
- 支持 Debug/Release 配置
- 集成 Google Test（测试）和 Google Benchmark（性能测试）