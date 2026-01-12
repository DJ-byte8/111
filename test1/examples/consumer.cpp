#include "ipc/ipc_channel.hpp"
#include <iostream>
#include <thread>

int main() {
    ipc::IPCChannel ch;
    try {
        ch.connect("my_ipc_channel", 1024);
    } catch (const std::exception &e) {
        std::cerr << "connect failed: " << e.what() << "\n";
        return 1;
    }
    char buf[ipc::MAX_MESSAGE_SIZE];
    uint32_t size = 0;
    uint64_t seq = 0;
    for (int i = 0; i < 1000; ++i) {
        bool ok = ch.receive(buf, size, seq, 5000);
        if (ok) {
            std::cout << "recv[" << seq << "]: " << buf << "\n";
        } else {
            std::cout << "receive timeout/empty" << "\n";
        }
    }
    return 0;
}
