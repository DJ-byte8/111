// SharedMemory: thin RAII wrapper around Windows file-mapping APIs.
#include "ipc/shared_memory.hpp"
#include <windows.h>
#include <stdexcept>
#include <sstream>

namespace ipc {

SharedMemory::~SharedMemory() { close(); }

void SharedMemory::create(const std::string &name, size_t size) {
    if (m_data) close();
    std::string mapName = "Local\\" + name;
    HANDLE h = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, (DWORD)(size>>32), (DWORD)(size & 0xFFFFFFFF), mapName.c_str());
    if (!h) {
        DWORD e = GetLastError();
        std::ostringstream ss; ss << "CreateFileMapping failed: " << e;
        throw std::runtime_error(ss.str());
    }
    void* p = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, size);
    if (!p) {
        CloseHandle(h);
        DWORD e = GetLastError();
        std::ostringstream ss; ss << "MapViewOfFile failed: " << e;
        throw std::runtime_error(ss.str());
    }
    m_handle = h;
    m_data = p;
    m_size = size;
    m_name = name;
}

void SharedMemory::open(const std::string &name, size_t size) {
    if (m_data) close();
    std::string mapName = "Local\\" + name;
    HANDLE h = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, mapName.c_str());
    if (!h) {
        DWORD e = GetLastError();
        std::ostringstream ss; ss << "OpenFileMapping failed: " << e;
        throw std::runtime_error(ss.str());
    }
    void* p = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, size);
    if (!p) {
        CloseHandle(h);
        DWORD e = GetLastError();
        std::ostringstream ss; ss << "MapViewOfFile failed: " << e;
        throw std::runtime_error(ss.str());
    }
    m_handle = h;
    m_data = p;
    m_size = size;
    m_name = name;
}

void SharedMemory::close() {
    if (m_data) {
        UnmapViewOfFile(m_data);
        m_data = nullptr;
    }
    if (m_handle) {
        CloseHandle((HANDLE)m_handle);
        m_handle = nullptr;
    }
    m_size = 0;
}

} // namespace ipc
