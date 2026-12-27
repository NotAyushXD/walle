// Walle desk robot board: ESP32-S3 breadboard build with an animated face.
// Based on bread-compact-wifi (same audio and OLED pins).
#include "application.h"
#include "button.h"
#include "codecs/no_audio_codec.h"
#include "config.h"
#include "face_display.h"
#include "face_renderer.h"
#include "led/single_led.h"
#include "mcp_server.h"
#include "walle_console.h"
#include "wifi_board.h"

#include <string>

#include <driver/i2c_master.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_log.h>

#define TAG "WalleBoard"

class WalleBoard : public WifiBoard {
private:
    i2c_master_bus_handle_t display_i2c_bus_ = nullptr;
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    Display* display_ = nullptr;
    WalleFaceDisplay* face_ = nullptr;
    Button boot_button_;
    Button touch_button_;

    void InitializeDisplayI2c() {
        i2c_master_bus_config_t bus_config = {
            .i2c_port = (i2c_port_t)0,
            .sda_io_num = DISPLAY_SDA_PIN,
            .scl_io_num = DISPLAY_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags =
                {
                    .enable_internal_pullup = 1,
                },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &display_i2c_bus_));
    }

    void InitializeDisplay() {
        esp_lcd_panel_io_i2c_config_t io_config = {
            .dev_addr = 0x3C,
            .scl_speed_hz = 400 * 1000,
            .control_phase_bytes = 1,
            .dc_bit_offset = 6,
            .lcd_cmd_bits = 8,
            .lcd_param_bits = 8,
            .on_color_trans_done = nullptr,
            .user_ctx = nullptr,
            .flags =
                {
                    .dc_low_on_data = 0,
                    .disable_control_phase = 0,
                },
        };
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(display_i2c_bus_, &io_config, &panel_io_));

        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = GPIO_NUM_NC;
        panel_config.bits_per_pixel = 1;
        esp_lcd_panel_ssd1306_config_t ssd1306_config = {
            .height = static_cast<uint8_t>(DISPLAY_HEIGHT),
        };
        panel_config.vendor_config = &ssd1306_config;
        ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(panel_io_, &panel_config, &panel_));

        ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_));
        if (esp_lcd_panel_init(panel_) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to initialize the OLED; check SDA/SCL wiring");
            display_ = new NoDisplay();
            return;
        }
        ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_, false));
        ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_, true));

        face_ = new WalleFaceDisplay(panel_io_, panel_, DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                     DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, WALLE_FACE_DEMO_ON_BOOT);
        display_ = face_;
        ESP_LOGI(TAG, "SSD1306 OLED ready on GPIO%d/GPIO%d", DISPLAY_SDA_PIN, DISPLAY_SCL_PIN);
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
        // Tap the touch sensor to start or stop a conversation, like the wake word.
        touch_button_.OnClick([]() { Application::GetInstance().ToggleChatState(); });
    }

    void InitializeTools() {
        if (face_ == nullptr) {
            return;
        }
        auto& mcp = McpServer::GetInstance();
        std::string names;
        for (int i = 0; i < walle::kFaceCount; ++i) {
            names += i ? ", " : "";
            names += walle::FaceName(static_cast<walle::Face>(i));
        }
        WalleFaceDisplay* face = face_;
        mcp.AddTool("self.screen.show_face",
                    "Show a facial expression on the robot's screen for a few seconds. Use it when "
                    "the user asks to see a face or expression. `face` must be one of: " +
                        names + ".",
                    PropertyList({Property("face", kPropertyTypeString)}),
                    [face](const PropertyList& properties) -> ToolResult {
                        auto name = properties["face"].value<std::string>();
                        if (!face->ShowFace(name.c_str(), 8000)) {
                            return std::unexpected("Unknown face: " + name);
                        }
                        return true;
                    });
        mcp.AddTool("self.screen.face_demo",
                    "Show every facial expression the robot has, one after another (about a "
                    "minute). Use it when the user asks to see all faces.",
                    PropertyList(), [face](const PropertyList&) -> ToolResult {
                        face->StartDemo();
                        return true;
                    });
    }

public:
    WalleBoard()
        : boot_button_(BOOT_BUTTON_GPIO), touch_button_(TOUCH_BUTTON_GPIO, true) {
        InitializeDisplayI2c();
        InitializeDisplay();
        InitializeButtons();
        InitializeTools();
        StartWalleConsole(face_);
    }

    Led* GetLed() override {
        static SingleLed led(BUILTIN_LED_GPIO);
        return &led;
    }

    AudioCodec* GetAudioCodec() override {
        static NoAudioCodecSimplex audio_codec(
            AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE, AUDIO_I2S_SPK_GPIO_BCLK,
            AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK,
            AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
        return &audio_codec;
    }

    Display* GetDisplay() override { return display_; }
};

DECLARE_BOARD(WalleBoard);
