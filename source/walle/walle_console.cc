#include "walle_console.h"

#include "application.h"
#include "assets/lang_config.h"
#include "face_display.h"
#include "face_renderer.h"

#include <cstring>
#include <string>

#include <driver/uart.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define TAG "WalleConsole"

namespace {

constexpr uart_port_t kPort = UART_NUM_0;
constexpr size_t kMaxLine = 200;

WalleFaceDisplay* g_face = nullptr;
std::string g_pending;  // text waiting for the device to reach standby

const char* StateName(DeviceState state) {
    switch (state) {
        case kDeviceStateStarting: return "starting up";
        case kDeviceStateWifiConfiguring: return "in Wi-Fi setup mode";
        case kDeviceStateConnecting: return "connecting to the AI";
        case kDeviceStateListening: return "listening";
        case kDeviceStateSpeaking: return "speaking";
        case kDeviceStateUpgrading: return "updating";
        case kDeviceStateActivating: return "logging in to the server";
        default: return "busy";
    }
}

std::string FaceList() {
    std::string names;
    for (int i = 0; i < walle::kFaceCount; ++i) {
        names += i ? " " : "";
        names += walle::FaceName(static_cast<walle::Face>(i));
    }
    return names;
}

// The text goes into a JSON string unescaped, so keep it to plain printable text.
std::string CleanText(const std::string& in) {
    std::string out;
    for (char c : in) {
        if (c == '"' || c == '\\') {
            out += '\'';
        } else if (static_cast<unsigned char>(c) >= 0x20) {
            out += c;
        }
    }
    return out;
}

void HandleLine(std::string line) {
    while (!line.empty() && (line.back() == ' ' || line.back() == '\r')) {
        line.pop_back();
    }
    if (line.empty()) {
        return;
    }
    const size_t space = line.find(' ');
    const std::string cmd = line.substr(0, space);
    const std::string arg = space == std::string::npos ? "" : line.substr(space + 1);

    if (cmd == "face" && g_face != nullptr) {
        if (g_face->ShowFace(arg.c_str(), 8000)) {
            ESP_LOGI(TAG, "Showing face: %s", arg.c_str());
        } else {
            ESP_LOGW(TAG, "Unknown face '%s'. Faces: %s", arg.c_str(), FaceList().c_str());
        }
    } else if (cmd == "faces" && g_face != nullptr) {
        g_face->StartDemo();
    } else if (cmd == "emotion" && g_face != nullptr) {
        g_face->SetEmotion(arg.c_str());
    } else if (cmd == "sound") {
        // Speaker test: popup (short beep), success (chime) or welcome (English voice).
        auto& app = Application::GetInstance();
        if (arg == "welcome") {
            app.PlaySound(Lang::Sounds::OGG_WELCOME);
        } else if (arg == "success") {
            app.PlaySound(Lang::Sounds::OGG_SUCCESS);
        } else {
            app.PlaySound(Lang::Sounds::OGG_POPUP);
        }
        ESP_LOGI(TAG, "Playing sound: %s", arg.empty() ? "popup" : arg.c_str());
    } else if (cmd == "say" && !arg.empty()) {
        auto& app = Application::GetInstance();
        const std::string text = CleanText(arg);
        if (app.GetDeviceState() != kDeviceStateIdle) {
            g_pending = text;
            ESP_LOGI(TAG, "Still %s; will send when ready", StateName(app.GetDeviceState()));
            return;
        }
        ESP_LOGI(TAG, "Sending to AI: %s", text.c_str());
        app.WakeWordInvoke(text);
    } else {
        ESP_LOGI(TAG, "Commands: face <name> | faces | emotion <name> | sound [welcome|success] | say <text>");
        ESP_LOGI(TAG, "Faces: %s", FaceList().c_str());
    }
}

void ConsoleTask(void*) {
    std::string line;
    uint8_t buf[64];
    bool announced_ready = false;
    while (true) {
        auto& app = Application::GetInstance();
        if (app.GetDeviceState() == kDeviceStateIdle) {
            if (!announced_ready) {
                announced_ready = true;
                ESP_LOGI(TAG, "Ready");
            }
            if (!g_pending.empty()) {
                ESP_LOGI(TAG, "Sending to AI: %s", g_pending.c_str());
                app.WakeWordInvoke(g_pending);
                g_pending.clear();
            }
        }
        const int n = uart_read_bytes(kPort, buf, sizeof(buf), pdMS_TO_TICKS(100));
        for (int i = 0; i < n; ++i) {
            const char c = static_cast<char>(buf[i]);
            if (c == '\n' || c == '\r') {
                if (!line.empty()) {
                    HandleLine(line);
                    line.clear();
                }
            } else if (line.size() < kMaxLine) {
                line += c;
            }
        }
    }
}

}  // namespace

void StartWalleConsole(WalleFaceDisplay* face) {
    g_face = face;
    if (!uart_is_driver_installed(kPort)) {
        if (uart_driver_install(kPort, 512, 0, 0, nullptr, 0) != ESP_OK) {
            ESP_LOGE(TAG, "Could not open the serial port for commands");
            return;
        }
    }
    xTaskCreate(ConsoleTask, "walle_console", 4096, nullptr, 3, nullptr);
    ESP_LOGI(TAG, "Type 'help' on the serial port for test commands");
}
