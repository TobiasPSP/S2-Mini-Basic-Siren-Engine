#pragma once
#include <Arduino.h>
#include <esp_now.h>
#include <esp_random.h>
#include <esp_wifi.h>

#if __has_include("pairing.local.h")
#include "pairing.local.h"
#else
#include "pairing.example.h"
#endif

namespace radio {
constexpr uint32_t Heartbeat_ms = 1000;
constexpr uint32_t Timeout_ms = 5000;
constexpr uint32_t Retry_ms = 150;
constexpr uint32_t CommandLifetime_ms = 2000;
enum class Kind : uint8_t { Hello = 1, Welcome, Heartbeat, Immediate, TwoCycles, Ack };
enum class State : uint8_t { Silent, Playing, Finishing, AudioError };
struct Packet {
    uint32_t playerSession;
    uint32_t remoteSession;
    uint32_t sequence;
    uint8_t version;
    Kind kind;
    State state;
    uint8_t reserved;
};
static_assert(sizeof(Packet) == 16);
inline bool newer(uint32_t candidate, uint32_t previous) {
    return candidate != previous && uint32_t(candidate - previous) < 0x80000000U;
}
inline bool valid(const Packet &p) {
    return p.version == 1 && p.reserved == 0;
}
inline Packet message(Kind kind, uint32_t player, uint32_t remote, uint32_t sequence = 0,
                      State state = State::Silent) {
    return {player, remote, sequence, 1, kind, state, 0};
}
inline bool setup(const uint8_t (&mac)[6], wifi_interface_t iface, esp_now_recv_cb_t receive) {
    const uint8_t unset[6]{};
    const uint8_t unsetKey[16]{};
    if (!memcmp(unset, mac, sizeof(unset)) || !memcmp(unsetKey, pairing::LocalKey, sizeof(unsetKey)) ||
        !memcmp(unsetKey, pairing::PrimaryKey, sizeof(unsetKey))) {
        Serial.println("ESP-NOW pairing is unset. See pairing.example.h.");
        return false;
    }
    if (esp_now_init() != ESP_OK) return false;
    esp_now_peer_info_t peer{};
    memcpy(peer.peer_addr, mac, sizeof(mac));
    memcpy(peer.lmk, pairing::LocalKey, sizeof(peer.lmk));
    peer.channel = pairing::Channel;
    peer.ifidx = iface;
    peer.encrypt = true;
    if (esp_now_set_pmk(pairing::PrimaryKey) != ESP_OK || esp_now_add_peer(&peer) != ESP_OK ||
        esp_now_register_recv_cb(receive) != ESP_OK) {
        esp_now_deinit();
        return false;
    }
    return true;
}
inline void send(const uint8_t (&mac)[6], const Packet &packet) {
    esp_now_send(mac, reinterpret_cast<const uint8_t *>(&packet), sizeof(packet));
}
inline uint32_t session() {
    const auto value = esp_random();
    return value ? value : 1;
}
}


