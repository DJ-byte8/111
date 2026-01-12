#pragma once
#include "ipc/message.hpp"
#include <cstddef>
#include <cstdint>
#include <atomic>

namespace ipc {

// Ring buffer header placed at the beginning of the shared memory region.
// Align to cache-line to avoid false sharing between producer/consumer.
struct alignas(64) RingBufferHeader {
    std::atomic<uint64_t> read_pos;
    std::atomic<uint64_t> write_pos;
    uint64_t buffer_size;
    uint64_t slot_size;
    char reserved[32];
};

class RingBuffer {
public:
    RingBuffer() = default;
    ~RingBuffer() = default;

    // Initialize ring buffer over provided shared-memory base address.
    // total_size must be >= sizeof(RingBufferHeader) + slots * MESSAGE_SLOT_SIZE
    void initialize(void *base, size_t total_size, uint64_t slots);

    // single-producer: write one message atomically. Returns false if buffer full.
    bool write(const void *data, uint32_t size, uint64_t sequence);
    // single-consumer: read one message atomically. Returns false if empty.
    bool read(void *out_buf, uint32_t &out_size, uint64_t &out_sequence);

private:
    RingBufferHeader *hdr = nullptr;
    char *m_slots = nullptr; // pointer to first slot (after header)
};

} // namespace ipc
