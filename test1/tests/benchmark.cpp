#include "ipc/ipc_channel.hpp"
#include <windows.h>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cstring>

struct BenchParams {
    uint64_t count;
    uint64_t slots;
    uint64_t *latencies; // ns
    HANDLE ready_event;
};

// High-resolution timestamp (ticks)
inline uint64_t now_ticks() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return (uint64_t)v.QuadPart;
}

DWORD WINAPI consumer_thread(LPVOID pv) {
    BenchParams *p = reinterpret_cast<BenchParams*>(pv);
    try {
        ipc::IPCChannel ch;
        ch.connect("bench_chan", p->slots);
        // signal ready
        SetEvent(p->ready_event);

        uint32_t out_size = 0;
        uint64_t seq = 0;
        for (uint64_t i = 0; i < p->count; ++i) {
            char buf[128];
            bool ok = ch.receive(buf, out_size, seq, 5000);
            if (!ok) {
                // timeout or error
                p->latencies[i] = UINT64_MAX;
                continue;
            }
            // payload is uint64_t tick
            uint64_t sent_tick = 0;
            if (out_size >= sizeof(uint64_t)) memcpy(&sent_tick, buf, sizeof(uint64_t));
            uint64_t recv_tick = now_ticks();
            // convert ticks -> ns later in main (need frequency)
            p->latencies[i] = recv_tick - sent_tick;
        }
    } catch (const std::exception &e) {
        std::cerr << "consumer exception: " << e.what() << "\n";
    }
    return 0;
}

int main() {
    const uint64_t COUNT = 200000;
    const uint64_t SLOTS = 65536;

    // allocate result array
    uint64_t *latencies = new uint64_t[COUNT];
    ZeroMemory(latencies, COUNT * sizeof(uint64_t));

    BenchParams params;
    params.count = COUNT;
    params.slots = SLOTS;
    params.latencies = latencies;
    params.ready_event = CreateEventA(nullptr, FALSE, FALSE, "bench_ready_event");
    if (!params.ready_event) {
        std::cerr << "CreateEvent failed\n";
        return 1;
    }

    // create channel (producer)
    ipc::IPCChannel producer;
    try {
        producer.create("bench_chan", SLOTS);
    } catch (const std::exception &e) {
        std::cerr << "producer.create failed: " << e.what() << "\n";
        return 1;
    }

    // start consumer thread
    HANDLE th = CreateThread(nullptr, 0, consumer_thread, &params, 0, nullptr);
    if (!th) {
        std::cerr << "CreateThread failed\n";
        return 1;
    }

    // wait for consumer to connect
    WaitForSingleObject(params.ready_event, 5000);

    LARGE_INTEGER freq_li;
    QueryPerformanceFrequency(&freq_li);
    double tick_to_ns = 1e9 / double(freq_li.QuadPart);

    // produce messages
    const uint32_t payload_size = sizeof(uint64_t);
    char payload[64];
    uint64_t start_tick = now_ticks();
    for (uint64_t i = 0; i < COUNT; ++i) {
        uint64_t t = now_ticks();
        memcpy(payload, &t, sizeof(t));
        // busy retry if full
        while (!producer.send(payload, payload_size, i)) {
            Sleep(0);
        }
    }
    uint64_t end_tick = now_ticks();

    // wait for consumer to finish
    WaitForSingleObject(th, INFINITE);

    double elapsed_sec = double(end_tick - start_tick) * tick_to_ns / 1e9;
    double msgs_per_sec = double(COUNT) / elapsed_sec;
    double mb_per_sec = (double(COUNT) * payload_size) / (1024.0 * 1024.0) / elapsed_sec;

    // convert ticks to ns and compute stats
    std::vector<uint64_t> v;
    v.reserve(COUNT);
    for (uint64_t i = 0; i < COUNT; ++i) {
        if (latencies[i] == UINT64_MAX) continue;
        uint64_t ns = uint64_t(double(latencies[i]) * tick_to_ns + 0.5);
        v.push_back(ns);
    }

    if (!v.empty()) {
        std::sort(v.begin(), v.end());
        uint64_t min = v.front();
        uint64_t max = v.back();
        double sum = 0.0;
        for (auto x : v) sum += double(x);
        double avg = sum / v.size();
        uint64_t p50 = v[v.size() * 50 / 100];
        uint64_t p99 = v[std::min<size_t>(v.size()-1, v.size()*99/100)];

        std::cout << "Messages: " << COUNT << "\n";
        std::cout << "Elapsed (producer send): " << elapsed_sec << " s\n";
        std::cout << "Throughput: " << msgs_per_sec << " msg/s, " << mb_per_sec << " MB/s\n";
        std::cout << "Latency (ns) min/avg/p50/p99/max: " << min << "/" << avg << "/" << p50 << "/" << p99 << "/" << max << "\n";
    } else {
        std::cout << "No latency samples collected.\n";
    }

    CloseHandle(params.ready_event);
    delete[] latencies;
    return 0;
}
