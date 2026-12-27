#include "face_display.h"

#include "assets/lang_config.h"

#include <cstring>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <misc/cache/instance/lv_image_cache.h>

#define TAG "WalleFace"

namespace {
constexpr uint32_t kFrameMs = 80;                 // ~12 frames per second
constexpr uint32_t kSleepAfterMs = 5 * 60 * 1000;  // sleepy face after 5 idle minutes
constexpr uint32_t kDemoStepMs = 2500;
// The monochrome LVGL port lights a pixel when its colour is dark.
constexpr uint16_t kLit = 0x0000;
constexpr uint16_t kOff = 0xFFFF;
}  // namespace

WalleFaceDisplay::WalleFaceDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel,
                                   int width, int height, bool mirror_x, bool mirror_y,
                                   bool demo_on_boot)
    : OledDisplay(panel_io, panel, width, height, mirror_x, mirror_y),
      demo_pending_(demo_on_boot) {}

uint32_t WalleFaceDisplay::Now() const {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

void WalleFaceDisplay::SetupUI() {
    OledDisplay::SetupUI();
    if (width_ != walle::kFaceWidth || height_ != walle::kFaceHeight) {
        ESP_LOGW(TAG, "Face needs a %dx%d screen; keeping the stock UI", walle::kFaceWidth,
                 walle::kFaceHeight);
        return;
    }

    DisplayLockGuard lock(this);
    const size_t bytes = walle::kFaceWidth * walle::kFaceHeight * sizeof(uint16_t);
    pixels_ = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (pixels_ == nullptr) {
        pixels_ = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_8BIT));
    }
    if (pixels_ == nullptr) {
        ESP_LOGE(TAG, "No memory for the face canvas; keeping the stock UI");
        return;
    }
    for (int i = 0; i < walle::kFaceWidth * walle::kFaceHeight; ++i) {
        pixels_[i] = kOff;
    }
    memset(last_frame_, 0, sizeof(last_frame_));

    canvas_ = lv_canvas_create(lv_screen_active());
    lv_canvas_set_buffer(canvas_, pixels_, walle::kFaceWidth, walle::kFaceHeight,
                         LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(canvas_, 0, 0);
    lv_obj_remove_flag(canvas_, LV_OBJ_FLAG_CLICKABLE);

    last_activity_ = Now();
    timer_ = lv_timer_create(OnTimer, kFrameMs, this);
    UpdateVisibility();
    ESP_LOGI(TAG, "Face display ready (%d faces)", walle::kFaceCount);
}

bool WalleFaceDisplay::SetEmotion(const char* emotion) {
    // Keep the stock icon in sync for when the text UI is showing.
    OledDisplay::SetEmotion(emotion);
    ESP_LOGI(TAG, "Emotion: %s", emotion != nullptr ? emotion : "(none)");

    DisplayLockGuard lock(this);
    walle::Face face = walle::Face::kNeutral;
    // Status icons such as "gear" or "link_cloud" are not faces: show neutral.
    walle::FaceFromName(emotion, &face);
    if (face != walle::Face::kNeutral) {
        demo_pending_ = false;
        demo_index_ = -1;  // a real reaction ends the demo
    }
    emotion_ = face;
    last_activity_ = Now();
    return true;
}

void WalleFaceDisplay::SetStatus(const char* status) {
    OledDisplay::SetStatus(status);
    if (status == nullptr) {
        return;
    }

    DisplayLockGuard lock(this);
    talking_ = strcmp(status, Lang::Strings::SPEAKING) == 0;
    listening_ = strcmp(status, Lang::Strings::LISTENING) == 0;
    standby_ = strcmp(status, Lang::Strings::STANDBY) == 0;
    last_activity_ = Now();
    if (talking_ || listening_) {
        demo_pending_ = false;
        demo_index_ = -1;
    } else if (standby_ && demo_pending_) {
        demo_pending_ = false;
        demo_index_ = 0;
        demo_step_at_ = Now();
        ESP_LOGI(TAG, "Face demo: %s", walle::FaceName(walle::Face::kNeutral));
    }
}

void WalleFaceDisplay::SetChatMessage(const char* role, const char* content) {
    OledDisplay::SetChatMessage(role, content);
    if (role != nullptr && strcmp(role, "system") == 0) {
        DisplayLockGuard lock(this);
        system_text_ = content != nullptr && content[0] != '\0';
        UpdateVisibility();
    }
}

void WalleFaceDisplay::ClearChatMessages() {
    OledDisplay::ClearChatMessages();
    DisplayLockGuard lock(this);
    system_text_ = false;
    UpdateVisibility();
}

bool WalleFaceDisplay::ShowFace(const char* name, uint32_t hold_ms) {
    walle::Face face;
    if (!walle::FaceFromName(name, &face)) {
        return false;
    }
    DisplayLockGuard lock(this);
    held_face_ = face;
    hold_until_ = Now() + hold_ms;
    demo_pending_ = false;
    demo_index_ = -1;
    last_activity_ = Now();
    return true;
}

void WalleFaceDisplay::StartDemo() {
    DisplayLockGuard lock(this);
    demo_pending_ = false;
    demo_index_ = 0;
    demo_step_at_ = Now();
    last_activity_ = Now();
    ESP_LOGI(TAG, "Face demo: %s", walle::FaceName(walle::Face::kNeutral));
}

void WalleFaceDisplay::UpdateVisibility() {
    if (canvas_ == nullptr) {
        return;
    }
    if (system_text_) {
        lv_obj_add_flag(canvas_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(canvas_, LV_OBJ_FLAG_HIDDEN);
    }
}

void WalleFaceDisplay::OnTimer(lv_timer_t* timer) {
    // LVGL timers run inside the LVGL task, which already holds the display lock.
    static_cast<WalleFaceDisplay*>(lv_timer_get_user_data(timer))->Tick();
}

void WalleFaceDisplay::Tick() {
    if (canvas_ == nullptr || system_text_) {
        return;
    }
    const uint32_t now = Now();

    if (demo_index_ >= 0 && now - demo_step_at_ >= kDemoStepMs) {
        demo_step_at_ = now;
        if (++demo_index_ >= walle::kFaceCount) {
            demo_index_ = -1;
            ESP_LOGI(TAG, "Face demo finished");
        } else {
            ESP_LOGI(TAG, "Face demo: %s", walle::FaceName(static_cast<walle::Face>(demo_index_)));
        }
    }

    walle::FaceState state;
    state.talking = talking_;
    state.listening = listening_;
    if (demo_index_ >= 0) {
        state.face = static_cast<walle::Face>(demo_index_);
    } else if (hold_until_ != 0 && static_cast<int32_t>(hold_until_ - now) > 0) {
        state.face = held_face_;
    } else if (standby_ && now - last_activity_ > kSleepAfterMs) {
        state.face = walle::Face::kSleepy;
    } else {
        state.face = emotion_;
    }
    walle::RenderFace(face_canvas_, state, now);

    // Only push a frame to the screen when a pixel actually changed.
    bool changed = false;
    for (int y = 0; y < walle::kFaceHeight; ++y) {
        for (int bx = 0; bx < walle::kFaceWidth / 8; ++bx) {
            uint8_t bits = 0;
            for (int i = 0; i < 8; ++i) {
                if (face_canvas_.Get(bx * 8 + i, y)) {
                    bits |= 0x80 >> i;
                }
            }
            if (bits != last_frame_[y][bx]) {
                last_frame_[y][bx] = bits;
                changed = true;
            }
        }
    }
    if (!changed) {
        return;
    }
    for (int y = 0; y < walle::kFaceHeight; ++y) {
        for (int x = 0; x < walle::kFaceWidth; ++x) {
            pixels_[y * walle::kFaceWidth + x] = face_canvas_.Get(x, y) ? kLit : kOff;
        }
    }
    lv_image_cache_drop(lv_canvas_get_draw_buf(canvas_));
    lv_obj_invalidate(canvas_);
}
