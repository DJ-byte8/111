#include "ipc/event.hpp"
#include <windows.h>
#include <stdexcept>
#include <sstream>

namespace ipc {

Event::~Event() { close(); }

void Event::create(const std::string &name, bool manual_reset) {
    if (m_handle) close();
    std::string ename = "Local\\" + name;
    HANDLE h = CreateEventA(nullptr, manual_reset ? TRUE : FALSE, FALSE, ename.c_str());
    if (!h) {
        DWORD e = GetLastError();
        std::ostringstream ss; ss << "CreateEvent failed: " << e;
        throw std::runtime_error(ss.str());
    }
    m_handle = h;
    m_name = name;
}

void Event::open(const std::string &name) {
    if (m_handle) close();
    std::string ename = "Local\\" + name;
    HANDLE h = OpenEventA(EVENT_ALL_ACCESS, FALSE, ename.c_str());
    if (!h) {
        DWORD e = GetLastError();
        std::ostringstream ss; ss << "OpenEvent failed: " << e;
        throw std::runtime_error(ss.str());
    }
    m_handle = h;
    m_name = name;
}

void Event::close() {
    if (m_handle) {
        CloseHandle((HANDLE)m_handle);
        m_handle = nullptr;
    }
}

void Event::signal() {
    if (!m_handle) return;
    SetEvent((HANDLE)m_handle);
}

bool Event::wait(uint32_t timeout_ms) {
    if (!m_handle) return false;
    DWORD r = WaitForSingleObject((HANDLE)m_handle, timeout_ms);
    return r == WAIT_OBJECT_0;
}

void Event::reset() {
    if (!m_handle) return;
    ResetEvent((HANDLE)m_handle);
}

} // namespace ipc
