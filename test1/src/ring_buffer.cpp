#include "ipc/ring_buffer.hpp"
#include <cstring>
#include <cassert>

namespace ipc {

void RingBuffer::initialize(void *base, size_t total_size, uint64_t slots) {
    assert(base != nullptr);
    hdr = reinterpret_cast<RingBufferHeader*>(base);
    hdr->read_pos.store(0, std::memory_order_relaxed);
    hdr->write_pos.store(0, std::memory_order_relaxed);
    hdr->buffer_size = slots;
    hdr->slot_size = MESSAGE_SLOT_SIZE;
    char *p = reinterpret_cast<char*>(base);
    m_slots = p + sizeof(RingBufferHeader);
}

bool RingBuffer::write(const void *data, uint32_t size, uint64_t sequence) {
    if (!hdr || !m_slots) return false;
    if (size > MAX_MESSAGE_SIZE) return false;
    uint64_t read_pos = hdr->read_pos.load(std::memory_order_acquire);
    uint64_t write_pos = hdr->write_pos.load(std::memory_order_relaxed);
    if ((write_pos - read_pos) >= hdr->buffer_size) return false; // full
    uint64_t index = write_pos % hdr->buffer_size;
    char *slot = m_slots + index * hdr->slot_size;
    MessageHeader mh;
    mh.size = size;
    mh.type = 0;
    mh.sequence = sequence;
    memcpy(slot, &mh, sizeof(mh));
    memcpy(slot + sizeof(mh), data, size);
    // publish the new write_pos so consumer can see the written data
    hdr->write_pos.fetch_add(1, std::memory_order_release);
    return true;
}

bool RingBuffer::read(void *out_buf, uint32_t &out_size, uint64_t &out_sequence) {
    if (!hdr || !m_slots) return false;
    uint64_t read_pos = hdr->read_pos.load(std::memory_order_relaxed);
    uint64_t write_pos = hdr->write_pos.load(std::memory_order_acquire);
    if (read_pos >= write_pos) return false; // empty
    uint64_t index = read_pos % hdr->buffer_size;
    char *slot = m_slots + index * hdr->slot_size;
    MessageHeader mh;
    memcpy(&mh, slot, sizeof(mh));
    if (mh.size > MAX_MESSAGE_SIZE) return false;
    memcpy(out_buf, slot + sizeof(mh), mh.size);
    out_size = mh.size;
    out_sequence = mh.sequence;
    // advance read_pos after data has been consumed
    hdr->read_pos.fetch_add(1, std::memory_order_release);
    return true;
}

} // namespace ipc
