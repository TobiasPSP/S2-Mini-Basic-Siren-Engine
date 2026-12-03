#include <Arduino.h>
#include <WiFi.h>
#include "button.h"
#include "protocol.h"

namespace {
using radio::Kind;
using radio::Packet;
Button immediate{0}, twoCycles{1};
QueueHandle_t replies, presses;
uint32_t localSession, playerSession, sequence, lastHello_ms, lastHeartbeat_ms;
bool ready;
struct Pending {
    uint32_t sequence, started_ms, sent_ms;
    Kind kind;
} pending{};

void receive(const esp_now_recv_info_t *info, const uint8_t *data, int size) {
    if (!info || size != sizeof(Packet) || memcmp(info->src_addr, pairing::PlayerApMac, 6)) return;
    Packet reply;
    memcpy(&reply, data, sizeof(reply));
    if (radio::valid(reply)) xQueueSend(replies, &reply, 0);
}

void processReplies(uint32_t now_ms) {
    Packet reply;
    while (xQueueReceive(replies, &reply, 0) == pdTRUE) {
        if (reply.remoteSession != localSession || !reply.playerSession) continue;
        if (reply.kind == Kind::Welcome) {
            if (playerSession && playerSession != reply.playerSession) {
                pending = {};
                xQueueReset(presses);
            }
            if (playerSession != reply.playerSession) lastHeartbeat_ms = now_ms - radio::Heartbeat_ms;
            playerSession = reply.playerSession;
        } else if (reply.kind == Kind::Ack && reply.playerSession == playerSession &&
                   pending.sequence && pending.sequence == reply.sequence) {
            Serial.printf("Confirmed, player state %u\n", unsigned(reply.state));
            pending = {};
        }
    }
}

uint32_t nextSequence() {
    if (!++sequence) ++sequence;
    return sequence;
}
}

void setup() {
    Serial.begin(115200);
    immediate.begin();
    twoCycles.begin();
    presses = xQueueCreate(4, sizeof(Kind));
    replies = xQueueCreate(8, sizeof(Packet));
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    Serial.printf("Remote STA MAC: %s\n", WiFi.macAddress().c_str());
    if (!presses || !replies || esp_wifi_set_channel(pairing::Channel, WIFI_SECOND_CHAN_NONE) != ESP_OK) return;
    WiFi.setSleep(false);
    localSession = radio::session();
    lastHello_ms = millis() - radio::Heartbeat_ms;
    ready = radio::setup(pairing::PlayerApMac, WIFI_IF_STA, receive);
}

void loop() {
    if (Serial.available() && Serial.read() == '?') Serial.printf("Remote STA MAC: %s\n", WiFi.macAddress().c_str());
    if (!ready) {
        delay(100);
        return;
    }
    const uint32_t now_ms = millis();
    processReplies(now_ms);
    const bool immediatePressed = immediate.pressed(now_ms);
    const bool twoCyclesPressed = twoCycles.pressed(now_ms);
    if (playerSession && (immediatePressed || twoCyclesPressed)) {
        const auto kind = immediatePressed ? Kind::Immediate : Kind::TwoCycles;
        if (xQueueSend(presses, &kind, 0) != pdTRUE) Serial.println("Command queue is full.");
    }
    if (uint32_t(now_ms - lastHello_ms) >= radio::Heartbeat_ms) {
        lastHello_ms = now_ms;
        radio::send(pairing::PlayerApMac, radio::message(Kind::Hello, 0, localSession));
    }
    if (playerSession && uint32_t(now_ms - lastHeartbeat_ms) >= radio::Heartbeat_ms) {
        lastHeartbeat_ms = now_ms;
        radio::send(pairing::PlayerApMac, radio::message(Kind::Heartbeat, playerSession, localSession, nextSequence()));
    }
    if (pending.sequence && uint32_t(now_ms - pending.started_ms) >= radio::CommandLifetime_ms) {
        pending = {};
        Serial.println("Command unconfirmed. Check the player before trying again.");
    }
    if (!pending.sequence) {
        Kind kind;
        if (xQueueReceive(presses, &kind, 0) == pdTRUE) {
            pending = {nextSequence(), now_ms, now_ms - radio::Retry_ms, kind};
        }
    }
    if (pending.sequence && uint32_t(now_ms - pending.sent_ms) >= radio::Retry_ms) {
        pending.sent_ms = now_ms;
        radio::send(pairing::PlayerApMac, radio::message(pending.kind, playerSession, localSession, pending.sequence));
    }
    delay(3);
}
