#pragma once
#include <string>
#include <cstdint>

namespace ipc {

// Use a portable constant for infinite timeout so headers don't need <windows.h>.
static constexpr uint32_t WAIT_INFINITE = 0xFFFFFFFFu;

class Event {
public:
    Event() = default;
    ~Event();

    void create(const std::string &name, bool manual_reset = false);
    void open(const std::string &name);
    void close();

    void signal();
    bool wait(uint32_t timeout_ms = WAIT_INFINITE);
    void reset();

private:
    void* m_handle = nullptr;
    std::string m_name;
};

} // namespace ipc
