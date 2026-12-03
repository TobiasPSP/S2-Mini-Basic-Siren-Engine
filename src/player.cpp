#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include <driver/i2s_std.h>
#include <atomic>

#include "button.h"
#include "protocol.h"
#include "pcm.h"
#include "web_page.h"

namespace {
using radio::Kind;
using radio::State;
using radio::Packet;
constexpr int BclkPin = 35, WsPin = 37, DataPin = 33;
constexpr uint32_t SampleRate_Hz = 44100;
constexpr uint32_t Block_frames = 128;
constexpr uint32_t DmaBlocks = 4;
constexpr int SampleDivisor = 8;  // Conservative fixed starting level.
constexpr char AccessPoint[] = "Standalone Player";
extern const uint8_t clipStart[] asm("_binary_audio_clip_pcm_start");
extern const uint8_t clipEnd[] asm("_binary_audio_clip_pcm_end");

Button immediate{1}, twoCycles{3}, highToggle{39, true};
WebServer web(80);
QueueHandle_t radioInbox, webInbox, webReply, completedBlocks;
std::atomic<State> publicState{State::Silent};
uint32_t clip_frames;
uint64_t submitted_frames, transmitted_frames;
uint32_t cursor_frames;
uint32_t playerSession, remoteSession, lastHeartbeatSequence, lastCommand, lastHeartbeat_ms;
bool heartbeatValid, remoteRun;
String apPassword;
i2s_chan_handle_t audio;
State state = State::Silent;

bool IRAM_ATTR sent(i2s_chan_handle_t, i2s_event_data_t *, void *) {
    BaseType_t wake = pdFALSE;
    const uint8_t token = 1;
    xQueueSendFromISR(completedBlocks, &token, &wake);
    return wake == pdTRUE;
}

bool IRAM_ATTR sendOverflow(i2s_chan_handle_t, i2s_event_data_t *, void *) {
    BaseType_t wake = pdFALSE;
    const uint8_t token = 0;
    xQueueSendFromISR(completedBlocks, &token, &wake);
    return wake == pdTRUE;
}

void setState(State next) {
    state = next;
    publicState.store(next);
}

void stop(State next = State::Silent) {
    if (audio) {
        i2s_channel_disable(audio);
        i2s_del_channel(audio);
        audio = nullptr;
    }
    remoteRun = false;
    setState(next);
}

bool setupAudio() {
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = DmaBlocks;
    channel.dma_frame_num = Block_frames;
    channel.auto_clear_after_cb = true;
    if (i2s_new_channel(&channel, &audio, nullptr) != ESP_OK) return false;
    i2s_std_config_t config{};
    config.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SampleRate_Hz);
    config.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    config.gpio_cfg.mclk = I2S_GPIO_UNUSED;
    config.gpio_cfg.bclk = gpio_num_t(BclkPin);
    config.gpio_cfg.ws = gpio_num_t(WsPin);
    config.gpio_cfg.dout = gpio_num_t(DataPin);
    config.gpio_cfg.din = I2S_GPIO_UNUSED;
    if (i2s_channel_init_std_mode(audio, &config) != ESP_OK) return false;
    i2s_event_callbacks_t callbacks{};
    callbacks.on_sent = sent;
    callbacks.on_send_q_ovf = sendOverflow;
    return i2s_channel_register_event_callback(audio, &callbacks, nullptr) == ESP_OK;
}

void fill(int16_t (&out)[Block_frames * 2]) {
    const uint64_t limit_frames = state == State::Finishing ? pcm::minimumFrames(clip_frames) : UINT64_MAX;
    pcm::fillStereo<Block_frames>(out, clipStart, clip_frames, cursor_frames, submitted_frames,
                                  limit_frames, SampleDivisor);
}

void start(bool byRemote) {
    submitted_frames = transmitted_frames = cursor_frames = 0;
    xQueueReset(completedBlocks);
    if (!setupAudio()) return stop(State::AudioError);
    setState(State::Playing);
    for (uint32_t i = 0; i < DmaBlocks; ++i) {
        int16_t block[Block_frames * 2];
        size_t loaded_bytes = 0;
        fill(block);
        if (i2s_channel_preload_data(audio, block, sizeof(block), &loaded_bytes) != ESP_OK ||
            loaded_bytes != sizeof(block)) return stop(State::AudioError);
    }
    if (i2s_channel_enable(audio) != ESP_OK) return stop(State::AudioError);
    remoteRun = byRemote;
}

void requestStop() {
    if (transmitted_frames >= pcm::minimumFrames(clip_frames)) stop();
    else setState(State::Finishing);
}

void toggle(Kind action, bool byRemote) {
    if (!audio) start(byRemote);
    else if (action == Kind::Immediate) stop();
    else if (state != State::Finishing) requestStop();
}

void accountOutput() {
    uint8_t value;
    while (xQueueReceive(completedBlocks, &value, 0) == pdTRUE) {
        if (!value) {
            stop(State::AudioError);
            return;
        }
        transmitted_frames += Block_frames;
    }
    if (state == State::Finishing && transmitted_frames >= pcm::minimumFrames(clip_frames)) stop();
}

void fillNext() {
    int16_t block[Block_frames * 2];
    size_t written_bytes = 0;
    fill(block);
    if (i2s_channel_write(audio, block, sizeof(block), &written_bytes, 25) != ESP_OK ||
        written_bytes != sizeof(block)) stop(State::AudioError);
}

void receive(const esp_now_recv_info_t *info, const uint8_t *data, int size) {
    if (!info || size != sizeof(Packet) || memcmp(info->src_addr, pairing::RemoteStaMac, 6)) return;
    Packet packet;
    memcpy(&packet, data, sizeof(packet));
    if (radio::valid(packet)) xQueueSend(radioInbox, &packet, 0);
}

void processRadio(uint32_t now_ms) {
    Packet packet;
    for (unsigned attempt = 0; attempt < 8 && xQueueReceive(radioInbox, &packet, 0) == pdTRUE; ++attempt) {
        if (packet.kind == Kind::Hello && packet.remoteSession) {
            if (remoteSession != packet.remoteSession && (!heartbeatValid || !remoteRun)) {
                remoteSession = packet.remoteSession;
                lastCommand = lastHeartbeatSequence = 0;
                heartbeatValid = false;
            }
            if (remoteSession == packet.remoteSession) {
                radio::send(pairing::RemoteStaMac, radio::message(Kind::Welcome, playerSession, remoteSession, 0, state));
            }
            continue;
        }
        if (packet.playerSession != playerSession || packet.remoteSession != remoteSession || !remoteSession) continue;
        if (packet.kind == Kind::Heartbeat && radio::newer(packet.sequence, lastHeartbeatSequence)) {
            lastHeartbeatSequence = packet.sequence;
            lastHeartbeat_ms = now_ms;
            heartbeatValid = true;
        } else if (heartbeatValid && (packet.kind == Kind::Immediate || packet.kind == Kind::TwoCycles)) {
            if (radio::newer(packet.sequence, lastCommand)) {
                lastCommand = packet.sequence;
                toggle(packet.kind, true);
            }
            radio::send(pairing::RemoteStaMac, radio::message(Kind::Ack, playerSession, remoteSession,
                                                              packet.sequence, state));
        }
    }
}

void replyState(State reported) {
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "application/json", "{\"state\":" + String(static_cast<unsigned>(reported)) + "}");
}

void serve(void *) {
    const char *headers[] = {"Host", "X-Player-Control"};
    web.collectHeaders(headers, 2);
    auto validHost = [] {
        const auto ip = WiFi.softAPIP().toString();
        const auto host = web.header("Host");
        return host == ip || host == ip + ":80";
    };
    web.on("/", HTTP_GET, [validHost] {
        if (!validHost()) return web.send(403);
        web.sendHeader("Cache-Control", "no-store");
        web.sendHeader("X-Frame-Options", "DENY");
        web.send_P(200, "text/html; charset=utf-8", Page);
    });
    web.on("/state", HTTP_GET, [validHost] {
        if (!validHost()) return web.send(403);
        replyState(publicState.load());
    });
    web.on("/toggle", HTTP_POST, [validHost] {
        if (!validHost() || web.header("X-Player-Control") != "1") return web.send(403);
        const uint8_t signal = 1;
        State result;
        xQueueReset(webReply);
        if (xQueueSend(webInbox, &signal, 0) != pdTRUE ||
            xQueueReceive(webReply, &result, pdMS_TO_TICKS(350)) != pdTRUE) return web.send(503);
        replyState(result);
    });
    web.begin();
    for (;;) {
        web.handleClient();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void printConnection() {
    Serial.printf("AP: %s\nPassword: %s\nControl: http://%s/\nPlayer AP MAC: %s\n",
                  AccessPoint, apPassword.c_str(), WiFi.softAPIP().toString().c_str(), WiFi.softAPmacAddress().c_str());
}

String accessPassword() {
    Preferences prefs;
    if (prefs.begin("player-ap")) {
        const auto saved = prefs.getString("password");
        if (saved.length() == 16) return saved;
    }
    char password[17];
    snprintf(password, sizeof(password), "%08lx%08lx",
             static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()));
    prefs.putString("password", password);
    return password;
}
}

void setup() {
    Serial.begin(115200);
    immediate.begin();
    twoCycles.begin();
    highToggle.begin();
    clip_frames = (reinterpret_cast<uintptr_t>(clipEnd) - reinterpret_cast<uintptr_t>(clipStart)) / 2;
    radioInbox = xQueueCreate(16, sizeof(Packet));
    webInbox = xQueueCreate(1, sizeof(uint8_t));
    webReply = xQueueCreate(1, sizeof(State));
    completedBlocks = xQueueCreate(16, sizeof(uint8_t));
    if (!clip_frames || !radioInbox || !webInbox || !webReply || !completedBlocks) {
        setState(State::AudioError);
        for (;;) delay(1000);
    }
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP);
    apPassword = accessPassword();
    if (WiFi.softAP(AccessPoint, apPassword.c_str(), pairing::Channel)) {
        printConnection();
        playerSession = radio::session();
        const bool paired = radio::setup(pairing::RemoteStaMac, WIFI_IF_AP, receive);
        Serial.println(paired ? "ESP-NOW ready." : "ESP-NOW unavailable.");
        if (xTaskCreate(serve, "web", 6144, nullptr, 1, nullptr) != pdPASS) Serial.println("Web task unavailable.");
    } else {
        Serial.println("Could not start the access point. Local buttons remain available.");
    }
    start(false);
}

void loop() {
    const uint32_t now_ms = millis();
    if (Serial.available() && Serial.read() == '?') printConnection();
    if (audio) accountOutput();
    if (heartbeatValid && uint32_t(now_ms - lastHeartbeat_ms) >= radio::Timeout_ms) {
        heartbeatValid = false;
        if (remoteRun && state == State::Playing) requestStop();
    }
    if (immediate.pressed(now_ms)) toggle(Kind::Immediate, false);
    const bool highPress = highToggle.pressed(now_ms);
    if (twoCycles.pressed(now_ms) || highPress) toggle(Kind::TwoCycles, false);
    processRadio(now_ms);
    uint8_t webSignal;
    if (xQueueReceive(webInbox, &webSignal, 0) == pdTRUE) {
        toggle(Kind::TwoCycles, false);
        xQueueOverwrite(webReply, &state);
    }
    if (audio) fillNext();
    else delay(2);
}
