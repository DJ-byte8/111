---
name: Windows IPC 共享内存库
overview: 设计并实现一个基于 Windows 共享内存和事件同步的高性能 IPC 库，包含零拷贝传输、无锁环形缓冲区、现代 C++ API，以及生产者-消费者示例和性能测试。
todos:
  - id: setup_project
    content: 创建项目目录结构和 CMakeLists.txt 构建配置
    status: pending
  - id: implement_message
    content: 实现消息结构定义（MessageHeader、消息大小常量）
    status: pending
  - id: implement_shared_memory
    content: 实现 SharedMemory 类，封装 Windows 共享内存 API（CreateFileMapping、MapViewOfFile）
    status: pending
    dependencies:
      - implement_message
  - id: implement_event
    content: 实现 Event 类，封装 Windows 事件 API（CreateEvent、SetEvent、WaitForSingleObject）
    status: pending
  - id: implement_ring_buffer
    content: 实现 RingBuffer 类，包含无锁单生产者-单消费者环形缓冲区逻辑（原子操作、内存屏障）
    status: pending
    dependencies:
      - implement_message
      - implement_shared_memory
  - id: implement_ipc_channel
    content: 实现 IPCChannel 高级 API，组合 SharedMemory、RingBuffer 和 Event
    status: pending
    dependencies:
      - implement_ring_buffer
      - implement_event
  - id: create_producer_consumer_example
    content: 创建生产者-消费者示例程序（producer.cpp 和 consumer.cpp）
    status: pending
    dependencies:
      - implement_ipc_channel
  - id: create_benchmark
    content: 创建性能测试程序（benchmark.cpp），包含吞吐量和延迟测试
    status: pending
    dependencies:
      - implement_ipc_channel
  - id: create_readme
    content: 编写 README.md 文档，包含使用说明、API 文档和构建指南
    status: pending
---

# Windows 高性能 IPC 库实现计划

## 项目结构

```
test1/
├── CMakeLists.txt              # 主构建配置
├── include/                    # 公共头文件
│   ├── ipc/
│   │   ├── shared_memory.hpp   # SharedMemory 类
│   │   ├── event.hpp           # Event 类
│   │   ├── ring_buffer.hpp     # RingBuffer 类
│   │   ├── ipc_channel.hpp     # IPCChannel 高级 API
│   │   └── message.hpp         # 消息结构定义
│   └── ipc.hpp                 # 统一包含头
├── src/                        # 实现文件
│   ├── shared_memory.cpp
│   ├── event.cpp
│   ├── ring_buffer.cpp
│   └── ipc_channel.cpp
├── examples/                   # 示例程序
│   ├── CMakeLists.txt
│   ├── producer.cpp            # 生产者进程
│   └── consumer.cpp            # 消费者进程
├── tests/                      # 性能测试
│   ├── CMakeLists.txt
│   └── benchmark.cpp           # 吞吐量和延迟测试
└── README.md                   # 使用文档
```

## 核心组件设计

### 1. SharedMemory 类 (`include/ipc/shared_memory.hpp`)

- **职责**: 封装 `CreateFileMapping` 和 `MapViewOfFile`
- **API**:
    - `create(name, size)`: 创建共享内存区域
    - `open(name, size)`: 打开已存在的共享内存
    - `get_data()`: 获取映射内存指针
    - `get_size()`: 获取大小
    - RAII 自动管理资源释放

### 2. Event 类 (`include/ipc/event.hpp`)

- **职责**: 封装 `CreateEvent` 和事件操作
- **API**:
    - `create(name, manual_reset)`: 创建事件对象
    - `open(name)`: 打开已存在的事件
    - `signal()`: 设置事件（SetEvent）
    - `wait(timeout)`: 等待事件（WaitForSingleObject）
    - `reset()`: 重置事件（ResetEvent）

### 3. RingBuffer 类 (`include/ipc/ring_buffer.hpp`)

- **职责**: 实现无锁单生产者-单消费者环形缓冲区
- **设计要点**:
    - 缓冲区大小必须为 2 的幂次方（使用位运算优化取模）
    - 使用 `std::atomic` 管理读写指针
    - 使用内存屏障（`std::memory_order_acquire/release`）保证顺序
    - 消息槽结构：`[header(16B) | payload(4KB)]`
- **API**:
    - `write(data, size)`: 写入消息（生产者）
    - `read(buffer, max_size)`: 读取消息（消费者）
    - `is_empty()` / `is_full()`: 状态查询

### 4. Message 结构 (`include/ipc/message.hpp`)

```cpp
struct MessageHeader {
    uint32_t size;        // 消息大小（不含 header）
    uint32_t type;        // 消息类型
    uint64_t sequence;    // 序列号
};
constexpr size_t MAX_MESSAGE_SIZE = 4096;  // 4KB
constexpr size_t MESSAGE_SLOT_SIZE = MAX_MESSAGE_SIZE + sizeof(MessageHeader);
```

### 5. IPCChannel 类 (`include/ipc/ipc_channel.hpp`)

- **职责**: 高级 API，组合 SharedMemory、RingBuffer 和 Event
- **设计**:
    - 共享内存布局：`[RingBuffer 元数据 | RingBuffer 数据区]`
    - 使用两个事件：`data_ready`（数据就绪）和 `space_available`（空间可用，可选）
- **API**:
    - `create(name, buffer_size)`: 创建通道（生产者）
    - `connect(name)`: 连接通道（消费者）
    - `send(data, size)`: 发送消息
    - `receive(buffer, max_size, timeout)`: 接收消息
    - `wait_for_data(timeout)`: 等待数据到达

## 实现细节

### 环形缓冲区内存布局

```
共享内存区域:
[RingBufferHeader (64B)]
  - read_pos (atomic<uint64_t>)
  - write_pos (atomic<uint64_t>)
  - buffer_size (uint64_t)
  - slot_size (uint64_t)
[消息槽数组]
  - Slot[0]: [Header(16B) | Payload(4KB)]
  - Slot[1]: [Header(16B) | Payload(4KB)]
  - ...
```

### 无锁同步机制

- **写入流程**（生产者）:

    1. 检查 `write_pos - read_pos < buffer_size`（使用原子读取）
    2. 计算写入位置：`write_pos % buffer_size`
    3. 写入消息数据
    4. 使用 `memory_order_release` 更新 `write_pos`
    5. 发送 `data_ready` 事件

- **读取流程**（消费者）:

    1. 等待 `data_ready` 事件
    2. 检查 `read_pos < write_pos`（使用原子读取）
    3. 计算读取位置：`read_pos % buffer_size`
    4. 使用 `memory_order_acquire` 读取消息
    5. 使用 `memory_order_release` 更新 `read_pos`

### 错误处理

- 使用异常或错误码返回（现代 C++ 风格，优先异常）
- Windows API 错误转换为 C++ 异常或错误码
- 资源泄漏防护（RAII）

## 示例程序

### Producer-Consumer 示例 (`examples/`)

- **producer.cpp**: 创建 IPCChannel，循环发送结构化数据（如包含时间戳和数据的消息）
- **consumer.cpp**: 连接 IPCChannel，循环接收并处理消息
- 演示多进程启动和通信

### 性能测试 (`tests/benchmark.cpp`)

- **吞吐量测试**: 测量每秒传输的消息数（MB/s）
- **延迟测试**: 测量单次消息往返时间（微秒级）
- **对比测试**: 与命名管道（Named Pipe）或 Socket 对比（可选）

## 构建配置

### CMakeLists.txt 要点

- 设置 C++17 标准
- Windows 平台检测
- 生成静态库和动态库选项
- 安装规则（头文件和库文件）
- 示例和测试的可选构建

## 技术要点

1. **零拷贝**: 通过内存映射直接访问共享区域，避免内核拷贝
2. **无锁设计**: 单生产者-单消费者场景下使用原子操作，避免互斥锁开销
3. **内存对齐**: 确保消息槽和原子变量按缓存行对齐（64 字节）
4. **错误恢复**: 处理进程异常退出后的资源清理
5. **线程安全**: 明确 API 的线程安全保证（单生产者/单消费者模型）

## 文件依赖关系

```
ipc_channel.hpp
  ├── ring_buffer.hpp
  │   ├── message.hpp
  │   └── shared_memory.hpp
  └── event.hpp

所有实现文件对应各自的头文件
```