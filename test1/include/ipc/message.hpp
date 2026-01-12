#pragma once
#include <cstdint>

namespace ipc {

struct MessageHeader {
    uint32_t size;     // payload size
    uint32_t type;     // message type
    uint64_t sequence; // sequence number
};

constexpr size_t MAX_MESSAGE_SIZE = 4096; // 4KB
constexpr size_t MESSAGE_SLOT_SIZE = MAX_MESSAGE_SIZE + sizeof(MessageHeader);

} // namespace ipc
