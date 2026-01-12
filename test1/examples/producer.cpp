#include "ipc/ipc_channel.hpp"
#include <iostream>
#include <string>
#include <chrono>
#include <cstring>
#include <windows.h>

int main() {
    ipc::IPCChannel ch;
    try {
        ch.create("my_ipc_channel", 1024);
    } catch (const std::exception &e) {
        std::cerr << "create failed: " << e.what() << "\n";
        return 1;
    }
    const char *msg = "hello from producer";
    for (uint64_t i = 0; i < 1000; ++i) {
        bool ok = ch.send(msg, (uint32_t)strlen(msg)+1, i);
        if (!ok) std::cerr << "send failed at " << i << "\n";
        Sleep(1);
    }
    std::cout << "producer done\n";
    return 0;
}
