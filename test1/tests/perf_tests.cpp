#include "ipc/ipc_channel.hpp"
#include <windows.h>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <numeric>
#include <atomic>

using namespace std;

static uint64_t now_ticks() {
    LARGE_INTEGER v; QueryPerformanceCounter(&v); return (uint64_t)v.QuadPart;
}

static double ticks_to_ns(uint64_t ticks) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); return double(ticks) * (1e9 / double(f.QuadPart));
}

// Helper to get process CPU time in 100-ns units
static uint64_t get_process_cpu_100ns() {
    FILETIME ftCreation, ftExit, ftKernel, ftUser;
    if (!GetProcessTimes(GetCurrentProcess(), &ftCreation, &ftExit, &ftKernel, &ftUser)) return 0;
    ULARGE_INTEGER k{}, u{};
    k.LowPart = ftKernel.dwLowDateTime; k.HighPart = ftKernel.dwHighDateTime;
    u.LowPart = ftUser.dwLowDateTime; u.HighPart = ftUser.dwHighDateTime;
    return k.QuadPart + u.QuadPart;
}

// Round-trip latency: consumer echoes back payload; producer measures RTT per message
void test_roundtrip_latency(size_t iterations) {
    const string chan_req = "perf_rt_req";
    const string chan_rsp = "perf_rt_rsp";
    ipc::IPCChannel prod_req, prod_rsp, cons_req, cons_rsp;
    prod_req.create(chan_req, 8192); // producer -> consumer
    prod_rsp.create(chan_rsp, 8192); // producer reads responses
    cons_req.connect(chan_req, 8192);
    cons_rsp.connect(chan_rsp, 8192);

    // consumer thread: read then echo back (use Win32 thread)
    struct RTArgs { ipc::IPCChannel* cons; size_t iterations; };
    RTArgs *rtargs = new RTArgs{ &cons_req, iterations };
    auto rtproc = [](LPVOID pv)->DWORD {
        RTArgs *a = reinterpret_cast<RTArgs*>(pv);
        ipc::IPCChannel *c = a->cons;
        ipc::IPCChannel rsp;
        // open response channel once
        try { rsp.open("perf_rt_rsp", 8192); } catch (...) { return 1; }
        char buf[ipc::MAX_MESSAGE_SIZE]; uint32_t sz=0; uint64_t seq=0;
        for (size_t i=0;i<a->iterations;i++) {
            while (!c->receive(buf, sz, seq, 1000)) { /* retry */ }
            rsp.send(buf, sz, seq);
        }
        return 0;
    };
    HANDLE h_cons = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)rtproc, rtargs, 0, NULL);
    if (!h_cons) { cerr<<"CreateThread failed\n"; delete rtargs; return; }

    vector<uint64_t> samples; samples.reserve(iterations);
    const uint32_t payload = sizeof(uint64_t);
    for (size_t i=0;i<iterations;i++) {
        uint64_t t = now_ticks();
        char p[sizeof(uint64_t)]; memcpy(p, &t, sizeof(t));
        // send request on req channel
        while (!prod_req.send(p, payload, i)) { /* busy */ }
        // wait for echo on response channel
        char out[ipc::MAX_MESSAGE_SIZE]; uint32_t osz=0; uint64_t oseq=0;
        while (!prod_rsp.receive(out, osz, oseq, 1000)) { /* retry */ }
        uint64_t t2 = now_ticks();
        samples.push_back(t2 - t);
    }

    WaitForSingleObject(h_cons, INFINITE);
    CloseHandle(h_cons);
    delete rtargs;

    // convert to ns and print stats
    vector<double> ns; ns.reserve(samples.size());
    for (auto s: samples) ns.push_back(ticks_to_ns(s));
    sort(ns.begin(), ns.end());
    double sum = accumulate(ns.begin(), ns.end(), 0.0);
    double avg = sum / ns.size();
    cout << "Round-trip latency (ns) count="<<ns.size()
         << " min="<<ns.front() << " avg="<<avg << " p50="<< ns[ns.size()*50/100]
         << " p99="<< ns[min<size_t>(ns.size()-1, ns.size()*99/100)] << " max="<<ns.back()<<"\n";
}

// Throughput: run for duration seconds, consumer drains, producer pushes as fast as possible
void test_throughput_seconds(int duration_seconds) {
    const string chan = "perf_tp_chan";
    ipc::IPCChannel prod, cons;
    prod.create(chan, 8192);
    cons.connect(chan, 8192);

    atomic<uint64_t> consumed{0};
    // consumer thread using Win32
    struct TPArgs { ipc::IPCChannel* cons; atomic<uint64_t>* consumed; int duration; };
    TPArgs *tpargs = new TPArgs{ &cons, &consumed, duration_seconds };
    auto tpproc = [](LPVOID pv)->DWORD {
        TPArgs *a = reinterpret_cast<TPArgs*>(pv);
        ipc::IPCChannel *c = a->cons;
        atomic<uint64_t> *consumedPtr = a->consumed;
        char buf[ipc::MAX_MESSAGE_SIZE]; uint32_t sz=0; uint64_t seq=0;
        uint64_t start_ticks = GetTickCount();
        while ((GetTickCount() - start_ticks) < (uint64_t)a->duration*1000) {
            if (c->receive(buf, sz, seq, 1000)) consumedPtr->fetch_add(1, memory_order_relaxed);
        }
        return 0;
    };
    HANDLE h_tp = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)tpproc, tpargs, 0, NULL);
    if (!h_tp) { cerr<<"CreateThread failed\n"; delete tpargs; return; }

    // measure CPU time before
    uint64_t cpu_before = get_process_cpu_100ns();
    // MinGW may not have GetTickCount64; fall back to GetTickCount
    uint64_t wall_start = GetTickCount();

    uint64_t sent = 0;
    char p[8] = {0};
    while ((GetTickCount() - wall_start) < (uint64_t)duration_seconds*1000) {
        if (prod.send(p, 1, sent)) sent++;
    }

    uint64_t wall_end = GetTickCount();
    uint64_t cpu_after = get_process_cpu_100ns();

    WaitForSingleObject(h_tp, INFINITE);
    CloseHandle(h_tp);
    delete tpargs;

    double elapsed_sec = double(wall_end - wall_start)/1000.0;
    cout << "Throughput: sent="<<sent<<" msgs in "<<elapsed_sec<<" s => "<<(sent/elapsed_sec)<<" msg/s\n";

    // CPU percent: (cpu_after-cpu_before) is in 100ns units
    uint64_t cpu_delta_100ns = cpu_after - cpu_before;
    double cpu_seconds = double(cpu_delta_100ns) * 1e-7; // 100ns -> seconds
    SYSTEM_INFO si; GetSystemInfo(&si);
    uint64_t procs = si.dwNumberOfProcessors;
    double cpu_percent = (cpu_seconds / (elapsed_sec * double(procs))) * 100.0;
    cout << "Process CPU usage approx: "<<cpu_percent<<"% ("<<cpu_seconds<<"s CPU across "<<procs<<" procs)\n";
}

int main() {
    cout<<"Running performance tests...\n";
    test_roundtrip_latency(10000);
    test_throughput_seconds(1);
    return 0;
}
