#pragma once
#include <Arduino.h>
#include <IPAddress.h>
extern "C" {
#include <lwip/raw.h>
}

// One asynchronous IPv4 Echo request; callbacks never allocate or yield.
class IcmpPing {
public:
    bool start(const IPAddress& ip, uint32_t timeout);
    bool active() const { return pcb != nullptr; }
    bool poll(bool& success, uint32_t& elapsed);
    void cancel();
private:
    raw_pcb* pcb = nullptr;
    ip_addr_t target{};
    uint8_t token[8]{};
    uint32_t started = 0, timeoutMs = 0;
    volatile bool received = false;
    volatile uint32_t rtt = 0;
    static u8_t receive(void* arg, raw_pcb*, pbuf* packet, const ip_addr_t* source);
};
