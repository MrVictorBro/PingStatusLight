#include "IcmpPing.h"
#include <cstring>
extern "C" {
#include <lwip/ip.h>
#include <lwip/prot/ip.h>
#include <lwip/inet_chksum.h>
#include <lwip/pbuf.h>
}

bool IcmpPing::start(const IPAddress& ip, uint32_t timeout) {
    cancel();
    IP_ADDR4(&target, ip[0], ip[1], ip[2], ip[3]);
    pcb = raw_new_ip_type(IPADDR_TYPE_V4, IP_PROTO_ICMP);
    if (!pcb) return false;
    raw_recv(pcb, receive, this);
    static uint16_t sequence = 0;
    ++sequence;
    const uint16_t id = uint16_t(ESP.getChipId());
    const uint32_t nonce = micros();
    token[0] = id >> 8; token[1] = id;
    token[2] = sequence >> 8; token[3] = sequence;
    for (uint8_t i=0; i<4; ++i) token[4+i] = uint8_t(nonce >> (24-8*i));
    alignas(4) uint8_t request[12] = {8, 0, 0, 0}; // ICMP Echo Request
    memcpy(request+4, token, sizeof(token));
    const uint16_t checksum = inet_chksum(request, sizeof(request));
    memcpy(request+2, &checksum, sizeof(checksum));
    pbuf* packet = pbuf_alloc(PBUF_IP, sizeof(request), PBUF_RAM);
    if (!packet) { cancel(); return false; }
    received = false; rtt = 0; timeoutMs = timeout; started = millis();
    err_t error = pbuf_take(packet, request, sizeof(request));
    if (error == ERR_OK) error = raw_sendto(pcb, packet, &target);
    pbuf_free(packet);
    if (error != ERR_OK) { cancel(); return false; }
    return true;
}

u8_t IcmpPing::receive(void* arg, raw_pcb*, pbuf* packet, const ip_addr_t* source) {
    auto* self = static_cast<IcmpPing*>(arg);
    if (!packet || !source || !ip_addr_cmp(source, &self->target)) return 0;
    uint8_t first;
    if (pbuf_copy_partial(packet, &first, 1, 0) != 1 || (first >> 4) != 4) return 0;
    const uint16_t offset = (first & 0x0F) * 4;
    alignas(4) uint8_t reply[12];
    if (offset < 20 || pbuf_copy_partial(packet, reply, sizeof(reply), offset) != sizeof(reply)) return 0;
    if (reply[0] != 0 || reply[1] != 0 || memcmp(reply+4, self->token, sizeof(self->token)) ||
        inet_chksum(reply, sizeof(reply)) != 0) return 0;
    if (!self->received) {
        self->rtt = millis() - self->started;
        self->received = true;
    }
    pbuf_free(packet);
    return 1;
}

bool IcmpPing::poll(bool& success, uint32_t& elapsed) {
    if (!pcb) return false;
    const uint32_t age = millis() - started;
    if (!received && age < timeoutMs) return false;
    success = received && rtt <= timeoutMs;
    elapsed = success ? rtt : timeoutMs;
    cancel();
    return true;
}
void IcmpPing::cancel() {
    if (pcb) { raw_remove(pcb); pcb = nullptr; }
    received = false;
}
