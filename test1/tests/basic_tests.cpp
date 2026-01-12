#include "ipc/ipc_channel.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <cstring>

using namespace std;

int main() {
    const string chan = "basic_chan";
    ipc::IPCChannel prod, cons;
    try {
        prod.create(chan, 1024);
        cons.connect(chan, 1024);
    } catch (const exception &e) {
        cerr << "setup failed: " << e.what() << "\n";
        return 1;
    }

    // 1) 单消息传输
    const char *msg = "hello-basic";
    if (!prod.send(msg, (uint32_t)strlen(msg)+1, 1)) { cerr<<"send failed\n"; return 2; }
    char buf[ipc::MAX_MESSAGE_SIZE]; uint32_t sz=0; uint64_t seq=0;
    if (!cons.receive(buf, sz, seq, 1000)) { cerr<<"receive failed\n"; return 3; }
    if (string(buf) != string(msg)) { cerr<<"content mismatch\n"; return 4; }
    cout<<"Single message: PASS\n";

    // 2) 多消息顺序测试（10条）
    for (uint64_t i=0;i<10;++i) {
        uint64_t n = i;
        char p[16]; memcpy(p, &n, sizeof(n));
        if (!prod.send(p, sizeof(n), n)) { cerr<<"send fail at "<<i<<"\n"; return 5; }
    }
    for (uint64_t i=0;i<10;++i) {
        char out[16]; uint32_t osz=0; uint64_t oseq=0;
        if (!cons.receive(out, osz, oseq, 1000)) { cerr<<"receive fail order at "<<i<<"\n"; return 6; }
        uint64_t val; memcpy(&val, out, sizeof(val));
        if (val != i) { cerr<<"order mismatch at "<<i<<" got "<<val<<"\n"; return 7; }
    }
    cout<<"Order 10 messages: PASS\n";

    // 3) 4KB 大消息测试
    vector<char> big(ipc::MAX_MESSAGE_SIZE);
    for (size_t i=0;i<big.size();++i) big[i] = (char)(i & 0xFF);
    if (!prod.send(big.data(), (uint32_t)big.size(), 1)) { cerr<<"send big fail\n"; return 8; }
    vector<char> outbig(ipc::MAX_MESSAGE_SIZE);
    uint32_t bsz=0; uint64_t bseq=0;
    if (!cons.receive(outbig.data(), bsz, bseq, 2000)) { cerr<<"receive big fail\n"; return 9; }
    if (bsz != ipc::MAX_MESSAGE_SIZE) { cerr<<"big size mismatch "<<bsz<<"\n"; return 10; }
    if (memcmp(outbig.data(), big.data(), bsz) != 0) { cerr<<"big data mismatch\n"; return 11; }
    cout<<"4KB large message: PASS\n";

    cout<<"BASIC TESTS ALL PASSED\n";
    return 0;
}
