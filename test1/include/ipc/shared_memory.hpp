#pragma once
#include <string>
#include <cstddef>

namespace ipc {

class SharedMemory {
public:
    SharedMemory() = default;
    ~SharedMemory();

    void create(const std::string &name, size_t size);
    void open(const std::string &name, size_t size);
    void close();

    void *data() const { return m_data; }
    size_t size() const { return m_size; }

private:
    void *m_data = nullptr;
    size_t m_size = 0;
    void *m_handle = nullptr; // HGLOBAL-like handle stored opaquely
    std::string m_name;
};

} // namespace ipc
