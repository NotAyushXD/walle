// Full-screen animated face on top of the stock 128x64 OLED UI.
// The stock text UI shows through whenever there is a system message
// (activation code, Wi-Fi setup, errors), so nothing important is hidden.
#ifndef WALLE_FACE_DISPLAY_H
#define WALLE_FACE_DISPLAY_H

#include "display/oled_display.h"
#include "face_renderer.h"

#include <cstdint>
#include <string>

class WalleFaceDisplay : public OledDisplay {
public:
    WalleFaceDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                     int height, bool mirror_x, bool mirror_y, bool demo_on_boot);

    void SetupUI() override;
    bool SetEmotion(const char* emotion) override;
    void SetStatus(const char* status) override;
    void SetChatMessage(const char* role, const char* content) override;
    void ClearChatMessages() override;

    // Shows a face for hold_ms, ignoring emotions from replies meanwhile.
    bool ShowFace(const char* name, uint32_t hold_ms);
    // Cycles through every face once, for checking them on the real screen.
    void StartDemo();

private:
    static void OnTimer(lv_timer_t* timer);
    void Tick();
    void UpdateVisibility();
    void SetCaption(const char* text);
    void ShrinkFace();
    uint32_t Now() const;

    lv_obj_t* canvas_ = nullptr;
    lv_obj_t* caption_ = nullptr;
    bool captioned_ = false;  // a line of text is on screen under the face
    uint16_t* pixels_ = nullptr;
    lv_timer_t* timer_ = nullptr;
    walle::FaceCanvas face_canvas_;
    uint8_t last_frame_[walle::kFaceHeight][walle::kFaceWidth / 8] = {};

    walle::Face emotion_ = walle::Face::kNeutral;
    bool talking_ = false;
    bool listening_ = false;
    bool standby_ = false;
    bool system_text_ = false;
    bool demo_pending_ = false;
    int demo_index_ = -1;
    uint32_t demo_step_at_ = 0;
    uint32_t hold_until_ = 0;
    walle::Face held_face_ = walle::Face::kNeutral;
    uint32_t last_activity_ = 0;
};

#endif  // WALLE_FACE_DISPLAY_H
