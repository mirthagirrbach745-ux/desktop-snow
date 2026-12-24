// 天气参数和地面：积雪、积水、结冰、土壤湿度。所有天气共用这一份状态，切换时的联动就来自这里。
#pragma once
#include "gfx.h"

enum Scene { SNOW, RAIN, STORM, WIND, SUN, NIGHT, CLOUD, FOG, SCENES };
static const wchar_t *SCENE_NAME[SCENES] = {L"雪天", L"雨天", L"雷雨", L"大风", L"晴天", L"晴夜", L"多云", L"雾天"};
static const wchar_t *SCENE_HINT[SCENES] = {
    L"按住积雪滚成雪球。叠两个是雪人，第三个戴围巾，第四个就塌了。",
    L"点一下积水放纸船，在水上划鼠标推它走。雪人的伞可以拿走。",
    L"拖动雷云，点一下劈闪电，专打底下最高的东西。",
    L"抓住风筝拉一拉，拉太远会断线。猛甩鼠标可以改变风向。",
    L"拖动太阳，照到哪里，哪里就化雪、开花。",
    L"鼠标划过星星会连成星座，连成一圈就下流星雨。",
    L"按住云朵挤出雨。把云并到一起，会变成雷云。",
    L"用鼠标擦开雾，找出藏在里面的兔子。",
};

struct Env { float snow, rain, clouds, fog, sun, night, wind; };
static const Env PRESET[SCENES] = {
    //           雪   雨      云  雾  日  夜  风
    /* 雪天 */ {1,   0,      0,  0,  0,  0,  .06f},
    /* 雨天 */ {0,   .7f,    0,  0,  0,  0,  .10f},
    /* 雷雨 */ {0,   1.15f,  1,  0,  0,  0,  .35f},
    /* 大风 */ {0,   0,      0,  0,  0,  0,  1},
    /* 晴天 */ {0,   0,      0,  0,  1,  0,  .08f},
    /* 晴夜 */ {0,   0,      0,  0,  0,  1,  .05f},
    /* 多云 */ {0,   0,      1,  0,  0,  0,  .12f},
    /* 雾天 */ {0,   0,      0,  1,  0,  0,  .03f},
};
static Scene scene = SNOW; static Env env = PRESET[SNOW];
static float density = 1, now = 0, windDir = 1, windSide = 1, windNow = 0;
static float curX, curY, prevX, prevY, curVX, curVY;      // 鼠标
static float sunX, sunY;                                  // 太阳（晚上是月亮）的位置

static void stepEnv(float dt) {
    float *a = &env.snow; const float *b = &PRESET[scene].snow;
    for (int i = 0; i < 7; i++) a[i] = toward(a[i], b[i], dt / (i == 3 && scene == WIND ? .9f : 2.2f));      // 风一来雾就散
    windSide = damp(windSide, windDir, 1.6f, dt);
    windNow = env.wind * windSide * (.80f + .26f * std::sin(now * .83f) + .16f * std::sin(now * 2.1f + 1));
}
// 太阳照在地面 x 处的强度：离地越近越强、越集中
static float pace = 1;                                      // 化得多快。跟着真实天气时放慢 60 倍：一分钟的变化要一小时

// 天上的东西压在别的窗口上时自动变淡，免得挡住正在看的内容；露出桌面或正在玩的时候恢复
static int (*skyOpen)(float x, float y);                    // 由窗口那一层判断：1 没有挡着谁，0 下面有窗口，-1 看不出来
struct Veil {
    float a, wait; bool dim;
    float step(float x, float y, bool pointed, float dt, float low = .38f) {
        if ((wait -= dt) <= 0) { wait = .4f; int o = skyOpen ? skyOpen(x, y) : 1; if (o >= 0) { if (a == 0) a = o ? 1 : low; dim = !o; } }
        if (a == 0) a = 1;
        return a = toward(a, !dim ? 1 : pointed ? .12f : low, dt * 2.2f);
    }
};
static float sunAt(float x) {
    if (env.sun < .02f) return 0;
    float close = clampf(1 - (H - sunY) / (H * .95f), .1f, 1), d = (x - sunX) / (mixf(430, 180, close) * S);
    return env.sun * (.14f + (.42f + .9f * close) * std::exp(-d * d));
}

// ───────────────────────── 地面 ─────────────────────────
static const int STEP = 2, CELL = 8;                       // 雪每 2 像素一列，水波每 8 像素一格
static vector<float> snow, goal, drawn, wet, wave, waveV, waterDrawn;
static Sprite *pile, *waterS; static Canvas pileCv, waterCv; static int PH, WH;
static float level = 0, ice = 0, iceDrawn = -1, snowMean = 0; static bool waveOn = false;

static float floorY() { return H - level * ice; }          // 结冰后，雪和雪人站在冰面上
static float depth(float x) {
    float t = clampf(x / STEP, 0, snow.size() - 1.001f); int i = int(t); return snow[i] + (snow[i + 1] - snow[i]) * (t - i);
}
static float groundY(float x) { return floorY() - depth(x); }
static bool liquid() { return ice < .5f && level > 2 * S; }
static float waveAt(float x) {                             // 二次 B 样条，让水面平滑
    float u = x / CELL; int n = int(wave.size()), i = int(clampf(u + .5f, 1, n - 2)); float f = clampf(u - i, -.5f, .5f);
    return .5f * (.5f - f) * (.5f - f) * wave[i - 1] + (.75f - f * f) * wave[i] + .5f * (.5f + f) * (.5f + f) * wave[i + 1];
}
static float waterY(float x) { return H - level - waveAt(x); }
static float surfaceY(float x) { return liquid() ? min(groundY(x), waterY(x)) : groundY(x); }

static void deposit(float x, float area, float spread) {
    float k = area / (spread * 1.7725f); int c = int(x / STEP), r = int(spread * 3 / STEP) + 1;
    for (int i = max(0, c - r); i <= min(int(snow.size()) - 1, c + r); i++) {
        float d = (i * STEP - x) / spread; snow[i] = min(snow[i] + k * std::exp(-d * d), PH - 4.f);
    }
}
static void ripple(float x, float amp, float spread) {
    if (!liquid()) return;
    int c = int(x / CELL), r = int(spread * 3 / CELL) + 1;
    for (int i = max(1, c - r); i <= min(int(wave.size()) - 2, c + r); i++) { float d = (i * CELL - x) / spread; wave[i] += amp * std::exp(-d * d); }
    waveOn = true;
}
static bool stepWaves(float dt) {
    if (!waveOn) return false;
    int n = int(wave.size()); float k = 150 * S / CELL; k *= k; float lim = min(level * .85f, 11 * S), top = 0, keep = std::exp(-1.0f * dt);
    dt = min(dt, .04f);
    for (int i = 1; i + 1 < n; i++) waveV[i] = (waveV[i] + (k * (wave[i - 1] + wave[i + 1] - 2 * wave[i]) - 1.2f * wave[i]) * dt) * keep;
    for (int i = 1; i + 1 < n; i++) { wave[i] = clampf(wave[i] + waveV[i] * dt, -lim, 11 * S); top = max(top, std::fabs(wave[i])); }
    wave[0] = wave[1]; wave[n - 1] = wave[n - 2];
    if (top < .1f * S || !liquid()) { waveOn = false; std::fill(wave.begin(), wave.end(), 0.f); std::fill(waveV.begin(), waveV.end(), 0.f); }
    return true;
}

static void makeGoal() {
    int n = W / STEP + 2; goal.resize(n);
    float a = rnd() * 6, b = rnd() * 6, c = rnd() * 6, base = density < .8f ? 7 : density > 1.5f ? 25 : 14;
    for (int i = 0; i < n; i++) {
        float x = i * STEP / S;
        goal[i] = S * base * (1 + .14f * std::sin(x / 210 + a) + .09f * std::sin(x / 83 + b) + .04f * std::sin(x / 31 + c));
    }
}

// 下雪时慢慢积起来，别的天气按各自的速度融化；化掉的雪变成水，水冷了结冰、晒了蒸发
static void settle(float dt) {
    int n = int(snow.size()); bool grow = env.snow > .5f; float melted = 0, sum = 0, light = 0;
    float thaw = env.rain * 1.7f + env.fog * .12f + env.clouds * .03f + env.wind * .05f;
    for (int i = 0; i < n; i++) {
        float gap = goal[i] - snow[i], sunny = env.sun > .02f ? sunAt(i * STEP) : 0; light += sunny;
        if (grow) snow[i] += gap > 0 ? min(gap, dt * S * (.12f + .12f * density)) : gap * dt / 90;
        else {
            float d = min(snow[i], (thaw + (sunny > 0 ? env.sun * .3f + 3.2f * sunny : 0)) * S * dt); snow[i] -= d; melted += d;
            if (gap < 0) snow[i] += max(gap * dt / 90, -snow[i]);
            if (d > 0) wet[i] = min(1.f, wet[i] + d * .4f / S);
        }
        if (level > .8f * S && ice < .5f) wet[i] = toward(wet[i], 1, dt * .4f); else if (sunny > 0) wet[i] = max(0.f, wet[i] - dt * .008f * sunny);
        sum += snow[i];
    }
    if (env.wind > .4f && sum > 0) {                       // 风把雪往下风口吹
        float k = min(.5f, 5 * S * env.wind * dt / STEP);
        if (windSide > 0) for (int i = n - 1; i > 0; i--) { float t = snow[i - 1] * k; snow[i] = min(snow[i] + t, 40 * S); snow[i - 1] -= t; }
        else for (int i = 0; i + 1 < n; i++) { float t = snow[i + 1] * k; snow[i] = min(snow[i] + t, 40 * S); snow[i + 1] -= t; }
    }
    const float steep = 1.5f * STEP;                       // 太陡的坡会塌下去
    for (int pass = 0; pass < 4; pass++) for (int i = 0; i + 1 < n; i++) {
        float d = snow[i] - snow[i + 1], e = std::fabs(d) - steep;
        if (e > 0) { e = (d > 0 ? e : -e) * .4f; snow[i] -= e; snow[i + 1] += e; }
        else if (std::fabs(d) > .02f) { snow[i] -= d * .012f; snow[i + 1] += d * .012f; }
    }
    snowMean = sum / n;
    bool freezing = env.snow > .5f; float cap = 9 * S;
    if (env.rain > .1f && level < cap) level = min(cap, level + env.rain * .5f * S * dt);
    if (!freezing) level -= (.012f + env.sun * (.05f + .45f * light / n) + env.wind * .04f) * S * dt;
    level = clampf(level + melted * STEP * .45f / W, 0, 12 * S);
    ice = freezing && level > .3f * S ? toward(ice, 1, dt / 7) : toward(ice, 0, dt / 5);
}

// 重画第 a..b 列。按行扫，比按列扫快得多
static void paintPile(int a, int b) {
    int n = int(snow.size()), reach = int(.6f * PH / STEP); static vector<float> tilt, edge; tilt.resize(n); edge.resize(W); float top = 0;
    a = max(0, a - reach - 6); b = min(n - 1, b + 6);      // 明暗要看右侧的坡，所以左边多画一些
    for (int i = a; i <= b; i++) { top = max(top, max(snow[i], drawn[i])); drawn[i] = snow[i]; }
    for (int i = a; i < n && i <= b + reach + 2; i++) tilt[i] = clampf((snow[max(0, i - 4)] - snow[min(n - 1, i + 4)]) / (8 * STEP) * .9f, 0, .85f);
    int x0 = a * STEP, x1 = min(W, b * STEP + STEP), y0 = max(0, int(PH - top) - 2);
    for (int x = x0; x < x1; x++) { float h = depth(x + .5f); edge[x] = h < .15f ? 1e6f : PH - h; }
    const float d0 = 2 * S, d1 = 9 * S, d2 = 20 * S; const uint32_t plain = 0xFFE9E9E8;
    for (int y = y0; y < PH; y++) {
        uint32_t *row = &pileCv.px[size_t(y) * W];
        for (int x = x0; x < x1; x++) {
            float under = y - edge[x]; if (under <= -1) { row[x] = 0; continue; }
            float side = under > d0 ? tilt[min(n - 1, int(x + .6f * under) / STEP)] : 0, t = (side > 0 ? side * smooth(d0, d1, under) : 0) + (under > d1 ? .22f * smooth(d1, d2, under) : 0);
            if (y == PH - 1) t = 9; else if (t <= 0 && under >= 0) { row[x] = plain; continue; }
            row[x] = 0; pileCv.put(x, y, t > 0 ? mix(SNOWC, SHADE, clampf(t * (.4f + 1.2f * grain(x, y)), 0, 1)) : SNOWC, min(1.f, under + 1));
        }
    }
    upload(pile->tex, pileCv, x0, y0, x1, PH);
}
static void drawPile(bool fine) {                          // 只重画变了的那几段；玩家正在动雪时，鼠标附近画得更细
    int n = int(snow.size()), a = -1, last = 0; place(pile, 0, std::floor(floorY() - PH + .5f));
    for (int i = 0; i <= n; i++) {
        float d = i < n ? std::fabs(snow[i] - drawn[i]) : 0;
        if (d > .3f || (d > .05f && fine && std::fabs(i * STEP - curX) < 280 * S) || (i < n && snow[i] == 0 && drawn[i] != 0)) { if (a < 0) a = i; last = i; }
        else if (a >= 0 && (i == n || i - last > 60)) { paintPile(a, last); a = -1; }
    }
}

static void drawWater() {
    bool show = level > .35f * S; setLayer(waterS, show ? L_WATER : -1); if (!show) return;
    int n = int(wave.size()), a = -1, last = 0; bool all = std::fabs(ice - iceDrawn) > .06f || (ice != iceDrawn && (ice == 0 || ice == 1)); if (all) iceDrawn = ice;
    const Color body = mix({116, 158, 192}, {204, 223, 234}, ice), line = mix({216, 232, 242}, {250, 252, 253}, ice); const float al = mixf(.40f, .80f, ice); static vector<float> edge; edge.resize(W);
    auto paint = [&](int a, int b) {
        a = max(0, a - 2); b = min(n - 1, b + 2); int x0 = a * CELL, x1 = min(W, (b + 1) * CELL); float lo = 1e9, hi = 0; if (x0 >= x1) return;
        for (int i = a; i <= b; i++) { float h = level + wave[i]; lo = min(lo, min(h, max(0.f, waterDrawn[i]))); hi = max(hi, max(h, waterDrawn[i])); waterDrawn[i] = h; }
        int y0 = all ? 0 : max(0, int(WH - hi) - 2), y1 = all ? WH : min(WH, int(WH - lo + 3.5f * S) + 1);              // 只重画水面附近那几行
        for (int x = x0; x < x1; x++) edge[x] = WH - level - waveAt(x + .5f);
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
            uint32_t &p = waterCv.px[size_t(y) * W + x]; p = 0; float cov = clampf(y + 1 - edge[x], 0, 1); if (cov <= 0) continue;
            float under = y + .5f - edge[x], rim = 1 - smooth(.6f * S, 2.2f * S, under); Color c = rim > 0 ? mix(body, line, rim) : body;
            if (ice > .3f && (x * 2 + y * 7) % int(170 * S) < int(9 * S)) c = mix(c, {250, 253, 255}, .6f * ice);       // 冰面的反光
            waterCv.put(x, y, c, cov * mixf(al, .85f, rim));
        }
        upload(waterS->tex, waterCv, x0, y0, x1, y1);
    };
    for (int i = 0; i <= n; i++) {
        if (i < n && (all || std::fabs(level + wave[i] - waterDrawn[i]) > .3f)) { if (a < 0) a = i; last = i; }
        else if (a >= 0 && (i == n || i - last > 6)) { paint(a, last); a = -1; }
    }
}
