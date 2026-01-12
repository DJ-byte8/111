# Windows IPC 共享内存示例库

最小实现，包含 SharedMemory、Event、RingBuffer、IPCChannel，以及 producer/consumer 示例。

构建（在 Windows 上使用 MSVC 或 MinGW）：

```bash
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

运行：先启动 `producer`，再启动 `consumer`（或相反，consumer 会等待数据）。
