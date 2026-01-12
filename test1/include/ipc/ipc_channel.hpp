#pragma once
#include "ipc/shared_memory.hpp"
#include "ipc/event.hpp"
#include "ipc/ring_buffer.hpp"
#include <string>
#include <cstdint>

namespace ipc {

class IPCChannel {
public:
    IPCChannel() = default;
    ~IPCChannel() = default;

    // producer creates
    void create(const std::string &name, uint64_t slots = 1024);
    // consumer connects
    void connect(const std::string &name, uint64_t slots = 1024);

    bool send(const void *data, uint32_t size, uint64_t sequence = 0);
    bool receive(void *out_buf, uint32_t &out_size, uint64_t &out_sequence, uint32_t timeout_ms = WAIT_INFINITE);

private:
    SharedMemory shm;
    Event data_ready;
    RingBuffer rb;
    uint64_t m_slots = 0;
    std::string m_name;
};

} // namespace ipc
