#include "ipc/ipc_channel.hpp"
#include <windows.h>
#include <iostream>
#include <string>
#include <cstring>

int main(int argc, char **argv) {
    if (argc < 2) { std::cerr << "usage: proc_producer_loop <chan>\n"; return 1; }
    std::string chan = argv[1];
    ipc::IPCChannel prod;
    try { prod.create(chan, 1024); }
    catch (const std::exception &e) { std::cerr << e.what() << "\n"; return 2; }
    const char payload[] = "loop-msg";
    uint64_t i = 0;
    while (true) {
        prod.send(payload, (uint32_t)sizeof(payload), i++);
        Sleep(1);
    }
    return 0;
}
