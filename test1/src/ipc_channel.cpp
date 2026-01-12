// IPCChannel: combine SharedMemory + RingBuffer + Event to provide
// a simple single-producer single-consumer IPC channel.
#include "ipc/ipc_channel.hpp"
#include <windows.h>
#include <stdexcept>
#include <cstring>
#include <sstream>

namespace ipc {

void IPCChannel::create(const std::string &name, uint64_t slots) {
    m_name = name;
    m_slots = slots;
    size_t total = sizeof(RingBufferHeader) + slots * MESSAGE_SLOT_SIZE;
    // may throw on failure
    shm.create(name, total);
    // initialize ring buffer in shared memory
    rb.initialize(shm.data(), total, slots);
    data_ready.create(name + "_data_ready", false);
}

void IPCChannel::connect(const std::string &name, uint64_t slots) {
    m_name = name;
    m_slots = slots;
    size_t total = sizeof(RingBufferHeader) + slots * MESSAGE_SLOT_SIZE;
    shm.open(name, total);
    rb.initialize(shm.data(), total, slots);
    data_ready.open(name + "_data_ready");
}

bool IPCChannel::send(const void *data, uint32_t size, uint64_t sequence) {
    bool ok = rb.write(data, size, sequence);
    if (ok) data_ready.signal();
    return ok;
}

bool IPCChannel::receive(void *out_buf, uint32_t &out_size, uint64_t &out_sequence, uint32_t timeout_ms) {
    // try immediate
    if (rb.read(out_buf, out_size, out_sequence)) return true;
    // wait for producer to signal
    if (!data_ready.wait(timeout_ms)) return false;
    return rb.read(out_buf, out_size, out_sequence);
}

} // namespace ipc
