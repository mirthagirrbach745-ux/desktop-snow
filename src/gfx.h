// 画布、贴图、合成器。
// 省资源的做法：图形由 CPU 画成小贴图，只在内容变化时重画；移动、旋转、透明度交给系统合成器。
// 不做整屏重绘，也不加载显卡驱动。
#pragma once
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <d3d11.h>
#include <dxgi1_2.h>
struct IDCompositionVisual;
#include <dcomp.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#undef near
#undef far
using std::max; using std::min; using std::vector;

static float S = 1;          // DPI 缩放
static int W = 0, H = 0;     // 画面大小；H 就是任务栏上沿

static uint32_t rngState = 2463534242u;
static float rnd() { rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5; return (rngState >> 8) / 16777216.f; }
static float rnd(float a, float b) { return a + (b - a) * rnd(); }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float len(float x, float y) { return std::sqrt(x * x + y * y); }
static float mixf(float a, float b, float t) { return a + (b - a) * t; }
static float smooth(float a, float b, float v) { v = clampf((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }
static float toward(float v, float t, float step) { return v < t ? min(t, v + step) : max(t, v - step); }
static float damp(float v, float t, float rate, float dt) { return v + (t - v) * (1 - std::exp(-rate * dt)); }

// ───────────────────────── 画布（预乘 alpha） ─────────────────────────
struct Color { float r, g, b; };
static const Color SNOWC{233, 233, 232}, SHADE{211, 211, 210}, COAL{66, 68, 64}, TWIG{61, 61, 56}, CLAY{217, 119, 87}, CLAY_LIGHT{233, 152, 120},
    SCARF{207, 108, 84}, SCARF_DARK{187, 84, 69}, CREAM{243, 238, 226}, WATERC{196, 214, 228};
static Color mix(Color a, Color b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
static float grain(int x, int y) { uint32_t h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f; }

struct Canvas {
    int w = 0, h = 0; vector<uint32_t> px;
    void reset(int w_, int h_) { w = w_; h = h_; px.assign(size_t(w) * h, 0); }
    void put(int x, int y, Color c, float a) {
        if (a <= 0) return;
        uint32_t &d = px[y * w + x]; float k = 1 - a;
        if (a >= 1) { d = 0xFF000000 | uint32_t(c.r + .5f) << 16 | uint32_t(c.g + .5f) << 8 | uint32_t(c.b + .5f); return; }
        uint32_t A = uint32_t(a * 255 + (d >> 24) * k + .5f), R = uint32_t(c.r * a + ((d >> 16) & 255) * k + .5f);
        uint32_t G = uint32_t(c.g * a + ((d >> 8) & 255) * k + .5f), B = uint32_t(c.b * a + (d & 255) * k + .5f);
        d = A << 24 | R << 16 | G << 8 | B;
    }
    // 发光：颜色强度 k 大于不透明度 k*solid，叠在深色上会变亮
    void add(int x, int y, Color c, float k, float solid) {
        if (k <= 0) return;
        uint32_t &d = px[y * w + x]; float q = 1 - min(1.f, k * solid);
        auto ch = [&](int s, float v) { return uint32_t(min(255.f, v * k + ((d >> s) & 255) * q + .5f)) << s; };
        d = uint32_t(min(255.f, k * solid * 255 + (d >> 24) * q + .5f)) << 24 | ch(16, c.r) | ch(8, c.g) | ch(0, c.b);
    }
    void glow(float cx, float cy, float r, Color c, float k, float solid, float power) {
        for (int y = max(0, int(cy - r)); y < min(h, int(cy + r) + 1); y++) for (int x = max(0, int(cx - r)); x < min(w, int(cx + r) + 1); x++) {
            float d = len(x + .5f - cx, y + .5f - cy) / r; if (d < 1) add(x, y, c, k * std::pow(1 - d, power), solid);
        }
    }
    // dist：到边缘的有符号距离（内部为负）；color：该像素的颜色
    template <class D, class C> void fill(float x0, float y0, float x1, float y1, float alpha, D dist, C color) {
        int ax = max(0, int(x0) - 1), ay = max(0, int(y0) - 1), bx = min(w, int(x1) + 2), by = min(h, int(y1) + 2);
        for (int y = ay; y < by; y++) for (int x = ax; x < bx; x++) {
            float c = .5f - dist(x + .5f, y + .5f);
            if (c > 0) put(x, y, color(x, y), min(c, 1.f) * alpha);
        }
    }
    // 两端粗细可以不同的圆头线段
    void line(float ax, float ay, float bx, float by, float ra, float rb, Color c, float alpha = 1) {
        float dx = bx - ax, dy = by - ay, l2 = max(dx * dx + dy * dy, 1e-4f), m = max(ra, rb);
        fill(min(ax, bx) - m, min(ay, by) - m, max(ax, bx) + m, max(ay, by) + m, alpha, [&](float x, float y) {
            float t = clampf(((x - ax) * dx + (y - ay) * dy) / l2, 0, 1);
            return len(x - ax - dx * t, y - ay - dy * t) - (ra + (rb - ra) * t);
        }, [&](int, int) { return c; });
    }
    void dot(float x, float y, float r, Color c, float alpha = 1) { line(x, y, x + .01f, y, r, r, c, alpha); }
    void ellipse(float cx, float cy, float rx, float ry, Color c, float alpha = 1, float ang = 0) {
        float m = max(rx, ry), cs = std::cos(ang), sn = std::sin(ang);
        fill(cx - m, cy - m, cx + m, cy + m, alpha, [&](float x, float y) {
            float u = ((x - cx) * cs + (y - cy) * sn) / rx, v = (-(x - cx) * sn + (y - cy) * cs) / ry; return (std::sqrt(u * u + v * v) - 1) * min(rx, ry);
        }, [&](int, int) { return c; });
    }
    // 凸多边形
    void poly(std::initializer_list<float> pts, Color c, float alpha = 1) {
        const float *p = pts.begin(); int n = int(pts.size()); float x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9, turn = 0;
        for (int i = 0; i < n; i += 2) { x0 = min(x0, p[i]); x1 = max(x1, p[i]); y0 = min(y0, p[i + 1]); y1 = max(y1, p[i + 1]); turn += p[i] * p[(i + 3) % n] - p[(i + 2) % n] * p[i + 1]; }
        fill(x0, y0, x1, y1, alpha, [&](float x, float y) {
            float d = -1e9, sg = turn > 0 ? 1.f : -1.f;
            for (int i = 0; i < n; i += 2) {
                float ax = p[i], ay = p[i + 1], ex = p[(i + 2) % n] - ax, ey = p[(i + 3) % n] - ay;
                d = max(d, sg * ((x - ax) * ey - (y - ay) * ex) / max(len(ex, ey), 1e-3f));
            }
            return d;
        }, [&](int, int) { return c; });
    }
    void box(float x0, float y0, float x1, float y1, float r, Color c, float alpha = 1) {
        fill(x0, y0, x1, y1, alpha, [&](float x, float y) {
            float dx = std::fabs(x - (x0 + x1) / 2) - (x1 - x0) / 2 + r, dy = std::fabs(y - (y0 + y1) / 2) - (y1 - y0) / 2 + r;
            return len(max(dx, 0.f), max(dy, 0.f)) + min(max(dx, dy), 0.f) - r;
        }, [&](int, int) { return c; });
    }
};
static Canvas scratch;

// ───────────────────────── 合成器 ─────────────────────────
// MinGW 头文件里重载函数的虚表顺序和系统实际的相反，所以按正确顺序自己声明。
struct Visual : IUnknown {
    virtual HRESULT WINAPI SetOffsetXAnim(void *) = 0;  virtual HRESULT WINAPI SetOffsetX(float) = 0;
    virtual HRESULT WINAPI SetOffsetYAnim(void *) = 0;  virtual HRESULT WINAPI SetOffsetY(float) = 0;
    virtual HRESULT WINAPI SetTransformObj(void *) = 0; virtual HRESULT WINAPI SetTransform(const void *) = 0;
    virtual HRESULT WINAPI SetTransformParent(void *) = 0; virtual HRESULT WINAPI SetEffect(void *) = 0;
    virtual HRESULT WINAPI SetBitmapInterpolationMode(int) = 0; virtual HRESULT WINAPI SetBorderMode(int) = 0;
    virtual HRESULT WINAPI SetClipObj(void *) = 0; virtual HRESULT WINAPI SetClip(const void *) = 0;
    virtual HRESULT WINAPI SetContent(IUnknown *) = 0;
    virtual HRESULT WINAPI AddVisual(Visual *, BOOL, Visual *) = 0;
    virtual HRESULT WINAPI RemoveVisual(Visual *) = 0;
};
struct FadeGroup : IUnknown {
    virtual HRESULT WINAPI SetOpacityAnim(void *) = 0; virtual HRESULT WINAPI SetOpacity(float) = 0; virtual HRESULT WINAPI SetTransform3D(void *) = 0;
};

// 从后到前
enum Layer { L_SKY, L_FAR, L_PLANT, L_BACK, L_PILE, L_WATER, L_FRONT, L_FALL, L_FOG, L_GLOW, L_COUNT };

struct Mat { float a = 1, b = 0, c = 0, d = 1, e = 0, f = 0; };
// 贴图里的 (px,py) 对准屏幕上的 (x,y)，绕它缩放、倾斜、旋转；shear>0 时上半部分往右倒
static Mat about(float px, float py, float x, float y, float ang, float sx = 1, float sy = 1, float shear = 0) {
    float c = std::cos(ang), s = std::sin(ang); Mat m;
    m.a = c * sx; m.b = s * sx; m.c = (-c * shear - s) * sy; m.d = (-s * shear + c) * sy;
    m.e = x - px * m.a - py * m.c; m.f = y - px * m.b - py * m.d; return m;
}

struct Tex { IDCompositionSurface *s = nullptr; int w = 0, h = 0; bool fresh = true;
#ifdef TOOLS
    vector<uint32_t> px;
#endif
};
struct Sprite { Visual *v = nullptr; FadeGroup *fg = nullptr; Tex *tex = nullptr; bool own = false, matrix = false; Mat m; float x = 0, y = 0, o = 1; int layer = -1; };

#ifndef TOOLS
static ID3D11Device *d3d; static ID3D11DeviceContext *ctx; static IDCompositionDevice *dc; static IDCompositionTarget *target;
static Visual *root, *layers[L_COUNT];
#else
static vector<Sprite *> allSprites; static int liveTex = 0;
#endif
static bool dirtyScene = true;

static Tex *newTex(int w, int h) {
    Tex *t = new Tex; t->w = w; t->h = h;
#ifndef TOOLS
    dc->CreateSurface(w, h, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_PREMULTIPLIED, &t->s);
#else
    t->px.assign(size_t(w) * h, 0); liveTex++;
#endif
    return t;
}
static void freeTex(Tex *t) {
    if (!t) return;
#ifdef TOOLS
    liveTex--;
#endif
    if (t->s) t->s->Release();
    delete t;
}
// 把画布 c 的 (x0,y0,x1,y1) 区域写进贴图同一位置；第一次必须写整张
static void upload(Tex *t, const Canvas &c, int x0 = 0, int y0 = 0, int x1 = 0, int y1 = 0) {
    if (!x1 || t->fresh) { x0 = y0 = 0; x1 = t->w; y1 = t->h; }
#ifndef TOOLS
    RECT r{x0, y0, x1, y1}; POINT o{}; ID3D11Texture2D *tex = nullptr;
    if (!t->s || FAILED(t->s->BeginDraw(&r, __uuidof(ID3D11Texture2D), (void **)&tex, &o))) return;
    D3D11_BOX b{(UINT)o.x, (UINT)o.y, 0, UINT(o.x + x1 - x0), UINT(o.y + y1 - y0), 1};
    ctx->UpdateSubresource(tex, 0, &b, &c.px[y0 * c.w + x0], c.w * 4, 0);
    tex->Release(); t->s->EndDraw();
#else
    for (int y = y0; y < y1; y++) std::copy(&c.px[y * c.w + x0], &c.px[y * c.w + x0] + (x1 - x0), &t->px[y * t->w + x0]);
#endif
    t->fresh = false; dirtyScene = true;
}
static Tex *bake(const Canvas &c) { Tex *t = newTex(c.w, c.h); upload(t, c); return t; }

static void setTex(Sprite *s, Tex *t) {
    if (s->tex == t) return;
    s->tex = t; dirtyScene = true;
#ifndef TOOLS
    s->v->SetContent(t ? t->s : nullptr);
#endif
}
static void setLayer(Sprite *s, int l) {
    if (s->layer == l) return;
#ifndef TOOLS
    if (s->layer >= 0) layers[s->layer]->RemoveVisual(s->v);
    if (l >= 0) layers[l]->AddVisual(s->v, FALSE, nullptr);       // FALSE + 空参照 = 放到同层最前面
#else
    auto it = std::find(allSprites.begin(), allSprites.end(), s); if (it != allSprites.end()) { allSprites.erase(it); allSprites.push_back(s); }
#endif
    s->layer = l; dirtyScene = true;
}
static Sprite *newSprite(int layer, Tex *t, bool own = false) {
    Sprite *s = new Sprite; s->own = own;
#ifndef TOOLS
    dc->CreateVisual((IDCompositionVisual **)&s->v); s->v->SetBitmapInterpolationMode(1);
#else
    allSprites.push_back(s);
#endif
    setTex(s, t); setLayer(s, layer); return s;
}
static void freeSprite(Sprite *&s) {
    if (!s) return;
    setLayer(s, -1); Tex *t = s->own ? s->tex : nullptr;
#ifndef TOOLS
    if (s->fg) s->fg->Release();
    s->v->Release();
#else
    allSprites.erase(std::find(allSprites.begin(), allSprites.end(), s));
#endif
    freeTex(t); delete s; s = nullptr;
}
static void place(Sprite *s, float x, float y) {
    if (s->matrix) {
#ifndef TOOLS
        s->v->SetTransformObj(nullptr);
#endif
        s->matrix = false; dirtyScene = true;
    }
    if (x == s->x && y == s->y) return;
#ifndef TOOLS
    if (x != s->x) s->v->SetOffsetX(x);
    if (y != s->y) s->v->SetOffsetY(y);
#endif
    s->x = x; s->y = y; dirtyScene = true;
}
static void placeM(Sprite *s, const Mat &m) {
    if (s->x != 0 || s->y != 0) place(s, 0, 0);
    if (s->matrix && !memcmp(&m, &s->m, sizeof m)) return;
#ifndef TOOLS
    s->v->SetTransform(&m);
#endif
    s->m = m; s->matrix = true; dirtyScene = true;
}
static void fade(Sprite *s, float o) {
    o = clampf(o, 0, 1); if (std::fabs(o - s->o) < .012f && !(o == 0 || o == 1)) return;
    if (o == s->o) return;
#ifndef TOOLS
    if (!s->fg) { dc->CreateEffectGroup((IDCompositionEffectGroup **)&s->fg); s->v->SetEffect(s->fg); }
    s->fg->SetOpacity(o);
#endif
    s->o = o; dirtyScene = true;
}
#ifndef TOOLS
static bool initComposition(HWND wnd) {
    // 软件设备：只用来搬运小贴图，不加载显卡驱动，省几十 MB 内存
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, &ctx))) return false;
    IDXGIDevice *gi = nullptr; d3d->QueryInterface(__uuidof(IDXGIDevice), (void **)&gi);
    typedef HRESULT(WINAPI * Create)(IDXGIDevice *, REFIID, void **);
    Create create = (Create)(void *)GetProcAddress(LoadLibraryW(L"dcomp.dll"), "DCompositionCreateDevice");
    if (!create || FAILED(create(gi, __uuidof(IDCompositionDevice), (void **)&dc))) return false;
    gi->Release();
    if (FAILED(dc->CreateTargetForHwnd(wnd, TRUE, &target))) return false;
    dc->CreateVisual((IDCompositionVisual **)&root);
    for (int i = 0; i < L_COUNT; i++) { dc->CreateVisual((IDCompositionVisual **)&layers[i]); root->AddVisual(layers[i], TRUE, i ? layers[i - 1] : nullptr); }
    return SUCCEEDED(target->SetRoot((IDCompositionVisual *)root));
}
#endif
