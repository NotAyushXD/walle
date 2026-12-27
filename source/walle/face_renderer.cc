#include "face_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace walle {

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kL = 40, kR = 88, kY = 27, kMY = 53;  // eye centres and mouth line

const char* const kNames[kFaceCount] = {
    "neutral", "happy",     "laughing", "funny",    "sad",       "angry",  "crying", "loving",
    "embarrassed", "surprised", "shocked", "thinking", "winking", "cool", "relaxed", "delicious",
    "kissy", "confident", "sleepy", "silly", "confused", "speaking",
};

// 5-wide glyph rows, most significant of the low 5 bits is the left pixel.
const uint8_t kGlyphZ[] = {0x1F, 0x02, 0x04, 0x08, 0x1F};
const uint8_t kGlyphQ[] = {0x0E, 0x11, 0x01, 0x06, 0x04, 0x00, 0x04};

struct Ctx {
    FaceCanvas& c;
    float t;      // seconds
    float k;      // blink factor: 1 open, ~0.12 mid-blink
    bool talking;
    bool listening;
};

struct Eye {
    float w = 28, h = 32, r = 8, k = 1, lid = 0, tilt = 0;
    int side = 1;  // +1 left eye (inner corner on its right), -1 right eye
};

void Box(FaceCanvas& c, float cx, float cy, Eye o) {
    const float w = o.w, h = std::max(2.0f, o.h * o.k);
    c.SetInk(true);
    c.FillRoundRect(cx - w / 2, cy - h / 2, w, h, o.r);
    const float d = o.lid * o.k, t = o.tilt * o.k;
    if (d == 0 && t == 0) {
        return;
    }
    const float top = cy - h / 2;
    const float yi = top + d + std::max(t, 0.0f), yo = top + d + std::max(-t, 0.0f);
    const float xi = cx + o.side * (w / 2 + 2), xo = cx - o.side * (w / 2 + 2);
    const float poly[] = {xo, top - 20, xi, top - 20, xi, yi, xo, yo};
    c.SetInk(false);
    c.FillPolygon(poly, 4);
    c.SetInk(true);
}

void Pair(Ctx& x, Eye o, float dx = 0, float dy = 0) {
    o.k = x.k;
    o.side = 1;
    Box(x.c, kL + dx, kY + dy, o);
    o.side = -1;
    Box(x.c, kR + dx, kY + dy, o);
}

void Arch(FaceCanvas& c, float cx, float cy, float w, bool up) {
    if (up) {
        c.Arc(cx, cy + 7, w / 2, kPi * 1.15f, kPi * 1.85f, 5);
    } else {
        c.Arc(cx, cy - 7, w / 2, kPi * 0.15f, kPi * 0.85f, 5);
    }
}

void Chevron(FaceCanvas& c, float cx, float cy, float dir) {
    const float p[] = {cx - 8 * dir, cy - 10, cx + 8 * dir, cy, cx - 8 * dir, cy + 10};
    c.Polyline(p, 3, 5);
}

void Cubic(float* out, int& n, float x0, float y0, float x1, float y1, float x2, float y2, float x3,
           float y3, int steps) {
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / steps, u = 1 - t;
        out[n++] = u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3;
        out[n++] = u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3;
    }
}

void Heart(FaceCanvas& c, float cx, float cy, float s) {
    float p[2 * 26];
    int n = 0;
    p[n++] = cx;
    p[n++] = cy + s * 0.9f;
    Cubic(p, n, cx, cy + s * 0.9f, cx - s * 1.5f, cy - s * 0.1f, cx - s * 0.75f, cy - s * 1.15f, cx,
          cy - s * 0.45f, 12);
    Cubic(p, n, cx, cy - s * 0.45f, cx + s * 0.75f, cy - s * 1.15f, cx + s * 1.5f, cy - s * 0.1f, cx,
          cy + s * 0.9f, 12);
    c.SetInk(true);
    c.FillPolygon(p, n / 2);
}

void Ring(FaceCanvas& c, float cx, float cy, float r, float pupil) {
    c.Arc(cx, cy, r, 0, 2 * kPi, 3);
    c.FillCircle(cx, cy, pupil);
}

void Drop(FaceCanvas& c, float x, float y, float r) {
    c.FillCircle(x, y, r);
    const float p[] = {x - r, y, x, y - r * 2.4f, x + r, y};
    c.FillPolygon(p, 3);
}

// ---- Mouths. While talking, every mouth is replaced by the moving one. ----
enum class Mouth { kSmile, kFrown, kSmirk, kOpen, kO, kFlat, kWave, kTongue, kKiss, kSideFlat };

void DrawMouth(Ctx& x, Mouth m, float arg = 0) {
    FaceCanvas& c = x.c;
    c.SetInk(true);
    if (x.talking) {
        const float level = std::fabs(std::sin(x.t * 13) + std::sin(x.t * 7.3f)) / 2;
        c.FillEllipse(64, kMY, 8, 1.5f + level * 5);
        return;
    }
    switch (m) {
        case Mouth::kSmile:
            c.Arc(64, kMY - 8, 10, kPi * 0.22f, kPi * 0.78f, 3);
            break;
        case Mouth::kFrown:
            c.Arc(64, kMY + 9, 10, kPi * 1.22f, kPi * 1.78f, 3);
            break;
        case Mouth::kSmirk:
            c.Arc(66, kMY - 9, 10, kPi * 0.2f, kPi * 0.62f, 3);
            break;
        case Mouth::kOpen: {
            float p[2 * 14];
            int n = 0;
            p[n++] = 53;
            p[n++] = kMY - 5;
            p[n++] = 75;
            p[n++] = kMY - 5;
            for (int i = 1; i <= 12; ++i) {  // quadratic back to the start
                const float t = i / 12.0f, u = 1 - t;
                p[n++] = u * u * 75 + 2 * u * t * 64 + t * t * 53;
                p[n++] = u * u * (kMY - 5) + 2 * u * t * (kMY + 12 + arg) + t * t * (kMY - 5);
            }
            c.FillPolygon(p, n / 2);
            break;
        }
        case Mouth::kO:
            c.Arc(64, kMY, arg, 0, 2 * kPi, 2.5f);
            break;
        case Mouth::kFlat:
            c.Line(57, kMY, 71, kMY, 3);
            break;
        case Mouth::kSideFlat:
            c.Line(58, kMY, 70, kMY - 1, 3);
            break;
        case Mouth::kWave: {
            const float p[] = {54, kMY, 58, kMY - 2, 62, kMY + 1, 66, kMY - 2, 70, kMY + 1, 74, kMY - 1};
            c.Polyline(p, 6, 2);
            break;
        }
        case Mouth::kTongue: {
            c.Arc(64, kMY - 8, 10, kPi * 0.22f, kPi * 0.78f, 3);
            float p[2 * 13];
            int n = 0;
            for (int i = 0; i <= 12; ++i) {
                const float a = kPi * i / 12;
                p[n++] = 67 + 4 * std::cos(a);
                p[n++] = kMY + 1 + 4 * std::sin(a);
            }
            c.FillPolygon(p, n / 2);
            break;
        }
        case Mouth::kKiss:
            c.Arc(65, kMY - 3, 3, -kPi / 2, kPi / 2, 2);
            c.Arc(65, kMY + 3, 3, -kPi / 2, kPi / 2, 2);
            break;
    }
}

// ---- Extras ----
void Tears(Ctx& x) {
    const float p = std::fmod(x.t * 28, 20.0f);
    Drop(x.c, kL + 9, 44 + p, 2.2f);
    Drop(x.c, kR - 9, 44 + p, 2.2f);
}

void Zzz(Ctx& x) {
    for (int i = 0; i < 3; ++i) {
        const float p = std::fmod(x.t * 0.5f + i / 3.0f, 1.0f);
        if (p >= 0.85f) {
            continue;
        }
        const int scale = i == 2 ? 2 : 1;
        const float bx = 100 + i * 7 + p * 4, by = 24 - p * 14 - i * 3;
        x.c.Glyph('z', static_cast<int>(bx), static_cast<int>(by) - 5 * scale, scale);
    }
}

void Blush(Ctx& x) {
    for (float cx : {kL, kR}) {
        for (float dx : {-6.0f, 0.0f, 6.0f}) {
            x.c.Line(cx + dx - 1, 49, cx + dx + 2, 45, 1.5f);
        }
    }
}

void Sweat(Ctx& x) { Drop(x.c, 114, 12 + std::round(std::fmod(x.t * 6, 4.0f)), 2.6f); }

void Question(Ctx& x) {
    x.c.Glyph('?', 106, 4 + static_cast<int>(std::round(std::sin(x.t * 4))), 2);
}

void Anger(Ctx& x) {
    const float s = 1 + std::round((std::sin(x.t * 8) + 1) / 2), cx = 113, cy = 10;
    for (int a : {-1, 1}) {
        for (int b : {-1, 1}) {
            const float p[] = {cx + a * s, cy + b * (s + 4), cx + a * s, cy + b * s, cx + a * (s + 4),
                               cy + b * s};
            x.c.Polyline(p, 3, 2);
        }
    }
}

void Sparkle(Ctx& x, float cx, float cy) {
    const float s = 2 + std::round((std::sin(x.t * 5) + 1) * 1.5f);
    x.c.Line(cx - s, cy, cx + s, cy, 1.5f);
    x.c.Line(cx, cy - s, cx, cy + s, 1.5f);
}

void FloatHeart(Ctx& x) { Heart(x.c, 112, 20 - std::fmod(x.t * 9, 14.0f), 4); }

void Dots(Ctx& x) {
    const int n = static_cast<int>(x.t * 2.5f) % 4;
    const float d[3][3] = {{101, 13, 1.5f}, {108, 9, 2}, {116, 5, 2.5f}};
    for (int i = 0; i < n; ++i) {
        x.c.FillCircle(d[i][0], d[i][1], d[i][2]);
    }
}

void Glasses(Ctx& x) {
    FaceCanvas& c = x.c;
    c.FillRoundRect(kL - 17, kY - 11, 34, 19, 6);
    c.FillRoundRect(kR - 17, kY - 11, 34, 19, 6);
    c.Line(kL + 17, kY - 7, kR - 17, kY - 7, 3);
    c.SetInk(false);
    c.Line(kL - 8, kY - 6, kL - 3, kY - 1, 2);
    c.SetInk(true);
}

float Glance(const Ctx& x) {
    if (x.listening) {
        return 0;
    }
    static const float kSteps[] = {0, 0, 0, 5, 5, 0, 0, -5, -5, 0};
    return kSteps[static_cast<int>(x.t / 0.9f) % 10];
}

void DrawFace(Ctx& x, Face face) {
    FaceCanvas& c = x.c;
    Eye e;
    switch (face) {
        case Face::kNeutral:
            Pair(x, e, Glance(x));
            if (x.talking) {
                DrawMouth(x, Mouth::kFlat);
            }
            break;
        case Face::kHappy:
            Arch(c, kL, kY, 28, true);
            Arch(c, kR, kY, 28, true);
            DrawMouth(x, Mouth::kSmile);
            break;
        case Face::kLaughing: {
            const float b = std::round(std::fabs(std::sin(x.t * 9)) * 2);
            Arch(c, kL, kY - b, 28, true);
            Arch(c, kR, kY - b, 28, true);
            DrawMouth(x, Mouth::kOpen, b);
            break;
        }
        case Face::kFunny:
            Chevron(c, kL, kY, 1);
            Chevron(c, kR, kY, -1);
            DrawMouth(x, Mouth::kOpen, 0);
            break;
        case Face::kSad:
            e.h = 26, e.tilt = -9;
            Pair(x, e, 0, 3);
            DrawMouth(x, Mouth::kFrown);
            break;
        case Face::kAngry:
            e.h = 28, e.tilt = 11, e.lid = 2;
            Pair(x, e, 0, 2);
            DrawMouth(x, Mouth::kFlat);
            Anger(x);
            break;
        case Face::kCrying:
            e.h = 26, e.tilt = -9;
            Pair(x, e, 0, 3);
            DrawMouth(x, Mouth::kFrown);
            Tears(x);
            break;
        case Face::kLoving: {
            const float s = 12 + std::round(std::sin(x.t * 6) * 1.2f);
            Heart(c, kL, kY, s);
            Heart(c, kR, kY, s);
            DrawMouth(x, Mouth::kSmile);
            break;
        }
        case Face::kEmbarrassed:
            e.w = 26, e.h = 22, e.tilt = -4;
            Pair(x, e, -4, 4);
            Blush(x);
            DrawMouth(x, Mouth::kWave);
            Sweat(x);
            break;
        case Face::kSurprised:
            e.w = 26, e.h = 36, e.r = 12;
            Pair(x, e, 0, -1);
            DrawMouth(x, Mouth::kO, 4);
            break;
        case Face::kShocked: {
            const float j = static_cast<int>(x.t * 14) % 2;
            Ring(c, kL + j, kY, 13, 3);
            Ring(c, kR + j, kY, 13, 3);
            DrawMouth(x, Mouth::kO, 6);
            break;
        }
        case Face::kThinking: {
            Eye l;
            l.k = x.k, l.h = 30, l.lid = 7, l.side = 1;
            Box(c, kL + 5, kY - 2, l);
            Eye r;
            r.k = x.k, r.h = 30, r.side = -1;
            Box(c, kR + 5, kY - 4, r);
            DrawMouth(x, Mouth::kSideFlat);
            Dots(x);
            break;
        }
        case Face::kWinking: {
            Eye l;
            l.k = x.k;
            Box(c, kL, kY, l);
            Arch(c, kR, kY + 2, 26, true);
            DrawMouth(x, Mouth::kSmile);
            break;
        }
        case Face::kCool:
            Glasses(x);
            DrawMouth(x, Mouth::kSmirk);
            Sparkle(x, 112, 8);
            break;
        case Face::kRelaxed: {
            Eye r;
            r.h = 30, r.lid = 14;
            r.side = 1;
            const float dy = std::round(std::sin(x.t * 1.5f));
            Box(c, kL, kY + dy, r);
            r.side = -1;
            Box(c, kR, kY + dy, r);
            DrawMouth(x, Mouth::kSmile);
            break;
        }
        case Face::kDelicious:
            Arch(c, kL, kY, 28, true);
            Arch(c, kR, kY, 28, true);
            DrawMouth(x, Mouth::kTongue);
            break;
        case Face::kKissy:
            Arch(c, kL, kY + 4, 26, false);
            Arch(c, kR, kY + 4, 26, false);
            DrawMouth(x, Mouth::kKiss);
            FloatHeart(x);
            break;
        case Face::kConfident:
            e.h = 30, e.lid = 9;
            Pair(x, e);
            DrawMouth(x, Mouth::kSmirk);
            Sparkle(x, 110, 10);
            break;
        case Face::kSleepy:
            Arch(c, kL, kY + 4, 26, false);
            Arch(c, kR, kY + 4, 26, false);
            DrawMouth(x, Mouth::kO, 2 + std::round(std::sin(x.t * 1.6f) + 1));
            Zzz(x);
            break;
        case Face::kSilly: {
            Eye l;
            l.k = x.k, l.w = 30, l.h = 34, l.r = 10;
            Box(c, kL, kY, l);
            Eye r;
            r.k = x.k, r.w = 14, r.h = 14, r.r = 7;
            Box(c, kR + 2, kY + 4, r);
            DrawMouth(x, Mouth::kTongue);
            break;
        }
        case Face::kConfused: {
            Eye l;
            l.k = x.k, l.h = 30, l.tilt = -6, l.side = 1;
            Box(c, kL, kY, l);
            Eye r;
            r.k = x.k, r.w = 24, r.h = 20, r.side = -1;
            Box(c, kR, kY + 3, r);
            DrawMouth(x, Mouth::kWave);
            Question(x);
            break;
        }
        case Face::kSpeaking:
        case Face::kCount: {
            e.h = 30;
            Pair(x, e, 0, -2);
            const bool was = x.talking;
            x.talking = true;
            DrawMouth(x, Mouth::kFlat);
            x.talking = was;
            break;
        }
    }
}

float SegmentDistance(float px, float py, float x0, float y0, float x1, float y1) {
    const float dx = x1 - x0, dy = y1 - y0;
    const float len2 = dx * dx + dy * dy;
    float t = len2 > 0 ? ((px - x0) * dx + (py - y0) * dy) / len2 : 0;
    t = std::clamp(t, 0.0f, 1.0f);
    const float ex = px - (x0 + t * dx), ey = py - (y0 + t * dy);
    return std::sqrt(ex * ex + ey * ey);
}

int Lo(float v) { return std::max(0, static_cast<int>(std::floor(v))); }
int HiX(float v) { return std::min(kFaceWidth - 1, static_cast<int>(std::ceil(v))); }
int HiY(float v) { return std::min(kFaceHeight - 1, static_cast<int>(std::ceil(v))); }

}  // namespace

const char* FaceName(Face face) {
    const int i = static_cast<int>(face);
    return i >= 0 && i < kFaceCount ? kNames[i] : "neutral";
}

bool FaceFromName(const char* name, Face* out) {
    if (name == nullptr) {
        return false;
    }
    for (int i = 0; i < kFaceCount; ++i) {
        if (std::strcmp(name, kNames[i]) == 0) {
            *out = static_cast<Face>(i);
            return true;
        }
    }
    return false;
}

void FaceCanvas::Clear() { std::memset(px_, 0, sizeof(px_)); }

bool FaceCanvas::Get(int x, int y) const {
    return x >= 0 && y >= 0 && x < kFaceWidth && y < kFaceHeight && px_[y][x];
}

void FaceCanvas::Set(int x, int y, bool on) {
    if (x >= 0 && y >= 0 && x < kFaceWidth && y < kFaceHeight) {
        px_[y][x] = on ? 1 : 0;
    }
}

void FaceCanvas::FillRoundRect(float x, float y, float w, float h, float r) {
    r = std::max(0.0f, std::min({r, w / 2, h / 2}));
    for (int py = Lo(y); py <= HiY(y + h); ++py) {
        for (int px = Lo(x); px <= HiX(x + w); ++px) {
            const float cx = px + 0.5f, cy = py + 0.5f;
            if (cx < x || cx > x + w || cy < y || cy > y + h) {
                continue;
            }
            const float dx = std::max({x + r - cx, 0.0f, cx - (x + w - r)});
            const float dy = std::max({y + r - cy, 0.0f, cy - (y + h - r)});
            if (dx * dx + dy * dy <= r * r) {
                Set(px, py, ink_);
            }
        }
    }
}

void FaceCanvas::FillCircle(float cx, float cy, float r) { FillEllipse(cx, cy, r, r); }

void FaceCanvas::FillEllipse(float cx, float cy, float rx, float ry) {
    if (rx <= 0 || ry <= 0) {
        return;
    }
    for (int py = Lo(cy - ry); py <= HiY(cy + ry); ++py) {
        for (int px = Lo(cx - rx); px <= HiX(cx + rx); ++px) {
            const float dx = (px + 0.5f - cx) / rx, dy = (py + 0.5f - cy) / ry;
            if (dx * dx + dy * dy <= 1) {
                Set(px, py, ink_);
            }
        }
    }
}

void FaceCanvas::Line(float x0, float y0, float x1, float y1, float width) {
    const float hw = width / 2;
    for (int py = Lo(std::min(y0, y1) - hw); py <= HiY(std::max(y0, y1) + hw); ++py) {
        for (int px = Lo(std::min(x0, x1) - hw); px <= HiX(std::max(x0, x1) + hw); ++px) {
            if (SegmentDistance(px + 0.5f, py + 0.5f, x0, y0, x1, y1) <= hw) {
                Set(px, py, ink_);
            }
        }
    }
}

void FaceCanvas::Polyline(const float* xy, int points, float width) {
    for (int i = 1; i < points; ++i) {
        Line(xy[2 * i - 2], xy[2 * i - 1], xy[2 * i], xy[2 * i + 1], width);
    }
}

void FaceCanvas::Arc(float cx, float cy, float r, float a0, float a1, float width) {
    const int steps = std::max(8, static_cast<int>(std::ceil(r * std::fabs(a1 - a0) / 2)));
    float px = cx + r * std::cos(a0), py = cy + r * std::sin(a0);
    for (int i = 1; i <= steps; ++i) {
        const float a = a0 + (a1 - a0) * i / steps;
        const float nx = cx + r * std::cos(a), ny = cy + r * std::sin(a);
        Line(px, py, nx, ny, width);
        px = nx;
        py = ny;
    }
}

void FaceCanvas::FillPolygon(const float* xy, int points) {
    if (points < 3) {
        return;
    }
    float ymin = xy[1], ymax = xy[1];
    for (int i = 1; i < points; ++i) {
        ymin = std::min(ymin, xy[2 * i + 1]);
        ymax = std::max(ymax, xy[2 * i + 1]);
    }
    float xs[64];
    for (int py = Lo(ymin); py <= HiY(ymax); ++py) {
        const float sy = py + 0.5f;
        int n = 0;
        for (int i = 0, j = points - 1; i < points && n < 64; j = i++) {
            const float yi = xy[2 * i + 1], yj = xy[2 * j + 1];
            if ((yi > sy) != (yj > sy)) {
                const float xi = xy[2 * i], xj = xy[2 * j];
                xs[n++] = xi + (sy - yi) * (xj - xi) / (yj - yi);
            }
        }
        std::sort(xs, xs + n);
        for (int k = 0; k + 1 < n; k += 2) {
            for (int px = Lo(xs[k]); px <= HiX(xs[k + 1]); ++px) {
                const float sx = px + 0.5f;
                if (sx >= xs[k] && sx < xs[k + 1]) {
                    Set(px, py, ink_);
                }
            }
        }
    }
}

void FaceCanvas::Glyph(char ch, int x, int y, int scale) {
    const uint8_t* rows = ch == 'z' ? kGlyphZ : kGlyphQ;
    const int count = ch == 'z' ? 5 : 7;
    for (int row = 0; row < count; ++row) {
        for (int col = 0; col < 5; ++col) {
            if (rows[row] & (0x10 >> col)) {
                for (int sy = 0; sy < scale; ++sy) {
                    for (int sx = 0; sx < scale; ++sx) {
                        Set(x + col * scale + sx, y + row * scale + sy, ink_);
                    }
                }
            }
        }
    }
}

void RenderFace(FaceCanvas& canvas, const FaceState& state, uint32_t t_ms) {
    canvas.Clear();
    canvas.SetInk(true);
    const float t = t_ms / 1000.0f;
    const int index = static_cast<int>(state.face);
    const float k = std::fmod(t + index * 0.61f, 3.7f) < 0.13f ? 0.12f : 1.0f;
    Ctx ctx{canvas, t, k, state.talking, state.listening};
    DrawFace(ctx, state.face);
    canvas.SetInk(true);
}

}  // namespace walle
