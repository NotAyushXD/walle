// Walle face renderer: draws animated robot faces into a 128x64 one-bit canvas.
// Pure C++ with no ESP-IDF or LVGL dependencies, so it can be tested on a host.
#ifndef WALLE_FACE_RENDERER_H
#define WALLE_FACE_RENDERER_H

#include <cstdint>

namespace walle {

constexpr int kFaceWidth = 128;
constexpr int kFaceHeight = 64;

// The first 21 match the emotion names the Xiaozhi server sends ("llm" messages).
enum class Face : uint8_t {
    kNeutral,
    kHappy,
    kLaughing,
    kFunny,
    kSad,
    kAngry,
    kCrying,
    kLoving,
    kEmbarrassed,
    kSurprised,
    kShocked,
    kThinking,
    kWinking,
    kCool,
    kRelaxed,
    kDelicious,
    kKissy,
    kConfident,
    kSleepy,
    kSilly,
    kConfused,
    kSpeaking,
    kCount,
};

constexpr int kFaceCount = static_cast<int>(Face::kCount);

const char* FaceName(Face face);
// Returns false (and leaves *out unchanged) for names that are not faces.
bool FaceFromName(const char* name, Face* out);

class FaceCanvas {
public:
    FaceCanvas() { Clear(); }

    void Clear();
    bool Get(int x, int y) const;
    void Set(int x, int y, bool on);

    // Drawing colour for the primitives below: true lights pixels, false clears them.
    void SetInk(bool on) { ink_ = on; }

    void FillRoundRect(float x, float y, float w, float h, float r);
    void FillCircle(float cx, float cy, float r);
    void FillEllipse(float cx, float cy, float rx, float ry);
    // Thick segment with round caps.
    void Line(float x0, float y0, float x1, float y1, float width);
    void Polyline(const float* xy, int points, float width);
    // Arc from a0 to a1 (radians, clockwise on screen, like HTML canvas).
    void Arc(float cx, float cy, float r, float a0, float a1, float width);
    void FillPolygon(const float* xy, int points);
    // Tiny built-in glyphs: 'z' and '?'.
    void Glyph(char ch, int x, int y, int scale);

private:
    uint8_t px_[kFaceHeight][kFaceWidth];
    bool ink_ = true;
};

struct FaceState {
    Face face = Face::kNeutral;
    bool talking = false;    // animate the mouth as if speaking
    bool listening = false;  // look straight ahead instead of glancing around
};

// Clears the canvas and draws one frame of the face at time t_ms.
void RenderFace(FaceCanvas& canvas, const FaceState& state, uint32_t t_ms);

}  // namespace walle

#endif  // WALLE_FACE_RENDERER_H
