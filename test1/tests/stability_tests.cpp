#include "ipc/ipc_channel.hpp"
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <chrono>

using namespace std;

int test_buffer_full() {
    cout << "=== Buffer Full Test ===\n";
    const string chan = "stability_full_chan";
    ipc::IPCChannel prod;
    // use small slot count so buffer fills quickly
    prod.create(chan, 4);
    const char msg[] = "X";
    int sent = 0;
    // send until send() returns false indicating full
    for (int i=0;i<100000;i++) {
        bool ok = prod.send(msg, 1, i);
        if (!ok) {
            cout << "Buffer reported full after sends=" << sent << "\n";
            return 0;
        }
        sent++;
    }
    cout << "BufferFullTest: did not fill after 100000 sends (unexpected)\n";
    return 1;
}

int test_process_crash() {
    cout << "=== Process Crash Test ===\n";
    const string chan = "stability_crash_chan";
    // compile-time assumption: proc_producer_loop.exe exists in same dir
    wchar_t exePathW[MAX_PATH];
    GetModuleFileNameW(NULL, exePathW, MAX_PATH);
    // form path to proc_producer_loop.exe in same dir
    // convert exePathW to string and replace filename
    char exePathA[MAX_PATH];
    WideCharToMultiByte(CP_UTF8,0,exePathW,-1,exePathA,MAX_PATH,nullptr,nullptr);
    string exePathStr = exePathA;
    size_t pos = exePathStr.find_last_of("\\/");
    string dir = (pos==string::npos)?"":exePathStr.substr(0,pos+1);
    string prodExe = dir + "proc_producer_loop.exe";

    string args = prodExe + " " + chan;

    STARTUPINFOA si{}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    // start producer loop
    if (!CreateProcessA(NULL, &args[0], NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        cerr << "CreateProcess producer_loop failed\n";
        return 1;
    }

    // consumer in this process
    ipc::IPCChannel cons;
    try { cons.connect(chan, 1024); } catch (const exception &e) { cerr<<e.what()<<"\n"; TerminateProcess(pi.hProcess,1); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return 2; }

    // receive a few messages
    char buf[ipc::MAX_MESSAGE_SIZE]; uint32_t sz=0; uint64_t seq=0;
    int got = 0;
    auto start = chrono::steady_clock::now();
    while (got < 50) {
        if (cons.receive(buf, sz, seq, 2000)) { got++; }
        else break;
    }
    cout << "Consumer received "<<got<<" msgs before killing producer"<<"\n";

    // kill producer abruptly
    TerminateProcess(pi.hProcess, 1);
    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);

    // after producer crash, attempt to receive (should timeout and not crash)
    bool ok = cons.receive(buf, sz, seq, 2000);
    if (!ok) {
        cout << "After producer crash consumer timed out as expected. PASS\n";
        return 0;
    }
    cout << "After producer crash consumer still received a message (unexpected)\n";
    return 1;
}

int main() {
    int rc = 0;
    rc |= test_buffer_full();
    rc |= test_process_crash();
    if (rc==0) cout<<"STABILITY TESTS PASSED\n"; else cout<<"STABILITY TESTS SOME FAILED rc="<<rc<<"\n";
    return rc;
}
