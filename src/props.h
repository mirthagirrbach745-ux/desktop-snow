// 雨伞、灯笼、风筝和纸船。
#pragma once
#include "snowman.h"

// 一根可以拉伸的细线，用来画风筝线和星座连线
static Sprite *newThread(int layer, Color col, float alpha) {
    int n = 16; scratch.reset(n, 8);
    for (int y = 0; y < 8; y++) for (int x = 0; x < n; x++) scratch.put(x, y, col, alpha * clampf(1.9f - std::fabs(y - 3.5f) * .75f, 0, 1));
    return newSprite(layer, bake(scratch), true);
}
static void stretch(Sprite *s, float x0, float y0, float x1, float y1, float width) {
    float dx = x1 - x0, dy = y1 - y0; placeM(s, about(0, 4, x0, y0, std::atan2(dy, dx), max(len(dx, dy), .1f) / 16, width / 5));
}

// ───────────────────────── 雨伞 ─────────────────────────
struct Umbrella {
    enum State { HELD, DRAG, FALL, REST, FLY, SHUT } st = HELD;
    Sprite *s = nullptr; Body *owner = nullptr;             // owner：撑着它的雪人，或者丢了它的雪人
    float x = 0, y = 0, vx = 0, vy = 0, ang = 0, open = 0, size = 1, t = 0; bool flipped = false;       // (x,y) 是握着的地方
    Mat mat() const { return about(0, 0, x, y, ang, size * S * mixf(.16f, 1, open), size * S * mixf(1.08f, 1, open)); }
    void at(float px, float py, float &ox, float &oy) const { Mat m = mat(); ox = px * m.a + py * m.c + m.e; oy = px * m.b + py * m.d + m.f; }
};
static vector<Umbrella *> umbrellas; static Tex *umbTex[2];
static const float UQ = 1.5f;                               // 贴图画大一些，放大时不糊

static Tex *umbrellaTex(bool flipped) {
    Tex *&t = umbTex[flipped]; if (t) return t;
    float q = UQ * S, ox = 52 * q, oy = 76 * q; Canvas &c = scratch; c.reset(int(104 * q), int(90 * q)); Color wood{158, 134, 112};
    c.line(ox, oy - 66 * q, ox, oy + 5 * q, 1.2f * q, 1.2f * q, wood);
    c.line(ox, oy + 5 * q, ox - 2 * q, oy + 8.6f * q, 1.4f * q, 1.4f * q, SCARF_DARK); c.line(ox - 2 * q, oy + 8.6f * q, ox - 6 * q, oy + 8.6f * q, 1.4f * q, 1.4f * q, SCARF_DARK); c.line(ox - 6 * q, oy + 8.6f * q, ox - 7.6f * q, oy + 5.6f * q, 1.4f * q, 1.4f * q, SCARF_DARK);
    float rx = 46 * q, ry = 24 * q, cy = oy - (flipped ? 62 : 43) * q;
    auto shape = [&](float x, float y) {                     // 伞面：半个椭圆，下沿在伞骨之间往上收
        float u = (x - ox) / rx, v = (y - cy) / ry, d = (std::sqrt(u * u + v * v) - 1) * ry, rib = std::fabs(std::cos(3.1416f * 2.5f * (u + 1)));
        return flipped ? max(d, cy + (3 - 5 * rib) * q - y) : max(d, y - cy + (3 - 5 * rib) * q);
    };
    c.fill(ox - rx, cy - ry - 2 * q, ox + rx, cy + ry + 2 * q, 1, shape, [&](int x, int y) {
        float v = clampf(std::fabs(y + .5f - cy) / ry, 0, .999f), u = clampf((x + .5f - ox) / (rx * std::sqrt(1 - v * v)), -1, 1);
        int k = min(4, int((u + 1) * 2.5f)); Color p = k & 1 ? CREAM : CLAY; if (flipped) p = mix(p, {90, 60, 54}, .28f);
        return mix(p, {96, 58, 48}, clampf(.05f + .22f * smooth(-.2f, 1, u) + .10f * smooth(.6f, 0, v), 0, 1));
    });
    if (!flipped) c.line(ox, oy - 67 * q, ox, oy - 71 * q, 1.5f * q, .8f * q, SCARF_DARK);
    return t = bake(c);
}
static void freeUmbrella(size_t i) {
    Umbrella *u = umbrellas[i]; if (u->owner && u->owner->umb == u) u->owner->umb = nullptr;
    freeSprite(u->s); delete u; umbrellas.erase(umbrellas.begin() + i);
    if (umbrellas.empty()) for (Tex *&t : umbTex) { freeTex(t); t = nullptr; }
}
static bool sheltered(const Body *b) { return b->umb && b->umb->st == Umbrella::HELD && b->umb->open > .5f; }
static bool shut(const Umbrella *u) { return u->st == Umbrella::SHUT || u->st == Umbrella::FLY; }
static void give(Umbrella *u, Body *b) {                    // 雪人接住伞
    if (u->owner && u->owner != b) { u->owner->umb = nullptr; u->owner->umbWait = 6; }
    u->owner = b; b->umb = u; u->st = Umbrella::HELD; b->hopV = 170 * S;
}
static bool tryCatch(Umbrella *u, float reach) {
    if (u->flipped) return false;
    for (Body *b : bodies) if (b->man() && (!b->umb || b->umb == u)) {
        float hx, hy; b->hand(1, hx, hy); if (std::fabs(u->x - hx) < reach && std::fabs(u->y - hy) < reach) { give(u, b); return true; }
    }
    return false;
}
// (x,y) 往下 step 像素这一段有没有打在伞面上
static Umbrella *canopyAt(float x, float y, float step) {
    for (Umbrella *u : umbrellas) if (u->open > .5f && std::fabs(u->ang) < 1) {
        float cx, cy; u->at(0, -44, cx, cy); float half = 44 * u->size * S, d = (x - cx) / half; if (std::fabs(d) > 1) continue;
        float top = cy - 23 * u->size * S * std::sqrt(1 - d * d); if (y >= top && y - step <= top + 4 * S) return u;
    }
    return nullptr;
}
static Umbrella *umbrellaAt(float x, float y) {
    for (Umbrella *u : umbrellas) if (!shut(u) && u->open > .5f) {
        float cx, cy, hx, hy; u->at(0, -52, cx, cy); u->at(0, 0, hx, hy); float k = u->size * S;
        if (len((x - cx) / (44 * k), (y - cy) / (19 * k)) < 1) return u;
        if (u->st != Umbrella::HELD) { float dx = cx - hx, dy = cy - hy, t = clampf(((x - hx) * dx + (y - hy) * dy) / (dx * dx + dy * dy), 0, 1); if (len(x - hx - dx * t, y - hy - dy * t) < 9 * S) return u; }
    }
    return nullptr;
}
static void toss(Umbrella *u, float vx, float vy) { u->flipped = true; u->st = Umbrella::FLY; u->vx = vx; u->vy = vy; if (u->owner) { u->owner->umb = nullptr; u->owner->umbWait = 9; u->owner = nullptr; } }

static bool stepUmbrellas(float dt) {
    bool busy = false;
    for (Body *b : bodies) {
        if (!b->man() || b->umb || b->rained <= 0 || b->age < .9f || env.wind > .6f || umbrellas.size() >= 5) continue;
        if ((b->umbWait -= dt) > 0) continue;
        Umbrella *u = new Umbrella; u->s = newSprite(L_FRONT, umbrellaTex(false)); u->owner = b; b->umb = u; umbrellas.push_back(u);
    }
    for (size_t i = 0; i < umbrellas.size();) {
        Umbrella *u = umbrellas[i]; Body *b = u->owner; u->t += dt;
        bool raining = env.rain > .3f || (b && b->rained > 0), pulled = u->st == Umbrella::DRAG;
        if (env.wind > .6f && !shut(u) && !pulled) toss(u, windNow * 380 * S, -230 * S);                   // 大风把伞吹翻、卷走
        else if (!raining && !shut(u) && !pulled) u->st = Umbrella::SHUT;
        if (u->st == Umbrella::HELD && !(b && b->man())) { u->st = Umbrella::FALL; u->vx = u->vy = 0; }
        if (u->st != Umbrella::SHUT) u->open = toward(u->open, 1, dt * 3.2f);
        if (u->st == Umbrella::HELD || (u->st == Umbrella::SHUT && b && b->man())) {
            float hx, hy; b->hand(1, hx, hy); float need = (hy - b->top() + 32 * S) / (62 * S);
            if (u->open < .1f) u->size = clampf(need, .8f, 2.3f); else u->size = damp(u->size, clampf(need, .8f, 2.3f), 2, dt);
            float lean = -std::atan2((hx - b->x) * .8f, 52 * S * u->size), k = u->t < .3f ? 1 : 1 - std::exp(-14 * dt);
            u->x += (hx - u->x) * k; u->y += (hy + 3 * S - u->y) * k; u->ang += (lean + windNow * .3f + std::sin(now * 1.4f + b->seed[0]) * .035f - u->ang) * k;
        } else if (pulled) {
            float tx = curX, ty = curY + 26 * S * u->size, ox = u->x, k = 1 - std::exp(-18 * dt); u->x += (tx - u->x) * k; u->y += (ty - u->y) * k;
            u->vx = (u->x - ox) / dt; u->ang = damp(u->ang, clampf(-u->vx * .0007f / S, -.8f, .8f), 7, dt); busy = true;
        } else if (u->st == Umbrella::FALL) {               // 像降落伞一样飘下来
            u->vy = damp(u->vy, 78 * S, 2.6f, dt); u->vx = damp(u->vx, (windNow * 260 + std::sin(u->t * 1.9f) * 46) * S, 1.6f, dt);
            u->x = clampf(u->x + u->vx * dt, 20 * S, W - 20 * S); u->y += u->vy * dt; u->ang = damp(u->ang, std::sin(u->t * 1.9f) * .26f, 3, dt); busy = true;
            if (u->y + 9 * S * u->size >= surfaceY(u->x)) { u->st = Umbrella::REST; ripple(u->x, 4 * S, 20 * S); } else if (tryCatch(u, 34 * S)) continue;
        } else if (u->st == Umbrella::REST) {               // 倒在地上；水深就倒扣着漂
            bool floats = liquid() && level > 4 * S; float side = u->ang < 0 ? -1.f : 1.f, k = u->size * S;
            float ta = floats ? side * 3.02f : side * .86f, ty = floats ? waterY(u->x) - 56 * k : groundY(u->x) - 5 * k;
            u->ang = damp(u->ang, ta, 5, dt); u->y = damp(u->y, ty, 8, dt);
            if (floats) u->x = clampf(u->x + (windNow * 90 + std::sin(u->t * .4f) * 6) * S * dt, 40 * S, W - 40 * S);
        } else if (u->st == Umbrella::FLY) { u->vy = damp(u->vy, (std::sin(u->t * 3) * 90 - 120) * S, 1.5f, dt); u->vx = damp(u->vx, (windNow * 620 + (windNow < 0 ? -90 : 90)) * S, 1.2f, dt); u->x += u->vx * dt; u->y += u->vy * dt; u->ang += dt * 3.4f * (u->vx < 0 ? -1 : 1); busy = true; }
        if (u->st == Umbrella::SHUT) u->open = toward(u->open, 0, dt * 2.6f);
        if ((u->st == Umbrella::SHUT && u->open <= 0) || u->y < -120 * S || u->x < -140 * S || u->x > W + 140 * S) { freeUmbrella(i); continue; }
        setTex(u->s, umbrellaTex(u->flipped)); fade(u->s, u->st == Umbrella::SHUT ? u->open * 2 : 1);
        float k = u->size / UQ; placeM(u->s, about(52 * UQ * S, 76 * UQ * S, u->x, u->y, u->ang, k * mixf(.16f, 1, u->open), k * mixf(1.08f, 1, u->open))); i++;
    }
    return busy;
}

// ───────────────────────── 灯笼：雾天提着 ─────────────────────────
static void stepLamp(Body *b) {
    bool on = env.fog > .05f && b->man(); if (!on) { freeSprite(b->lamp); freeSprite(b->lampGlow); return; }
    if (!b->lamp) {
        Canvas &c = scratch; c.reset(int(24 * S), int(36 * S)); float m = 12 * S; Color iron{120, 100, 82};
        c.line(m, 1 * S, m, 9 * S, .8f * S, .8f * S, iron); c.box(m - 6 * S, 8 * S, m + 6 * S, 11 * S, 1.2f * S, iron);
        c.box(m - 7 * S, 11 * S, m + 7 * S, 28 * S, 4 * S, {255, 206, 122}); c.ellipse(m, 20 * S, 3.6f * S, 5.4f * S, {255, 244, 212}); c.line(m, 11 * S, m, 28 * S, .6f * S, .6f * S, {214, 150, 84}, .7f); c.box(m - 6 * S, 27 * S, m + 6 * S, 30 * S, 1.2f * S, iron);
        b->lamp = newSprite(L_FRONT, bake(c), true);
        c.reset(48, 48); c.glow(24, 24, 24, {255, 206, 128}, .62f, .30f, 1.9f); b->lampGlow = newSprite(L_GLOW, bake(c), true);
    }
    float hx, hy, k = clampf(b->R(0) / (20 * S), .72f, 1.15f); b->hand(-1, hx, hy); hy = min(hy, groundY(hx) - 30 * S * k);           // 个子小就提高一点，别拖到地上
    float a = std::sin(now * 1.7f + b->seed[0]) * .10f + windNow * .4f; placeM(b->lamp, about(12 * S, 1 * S, hx, hy, a, k, k)); fade(b->lamp, env.fog); fade(b->lampGlow, env.fog * (.86f + .10f * std::sin(now * 3.1f)));
    placeM(b->lampGlow, about(24, 24, hx, hy + 20 * S * k, 0, 5.4f * S, 5.4f * S));
}
static void dropProps(Body *b, bool dying) {
    freeSprite(b->lamp); freeSprite(b->lampGlow); Umbrella *u = b->umb; if (!u) return;
    if (u->st == Umbrella::HELD) { u->st = Umbrella::FALL; u->vx = u->vy = 0; }
    if (dying) { u->owner = nullptr; b->umb = nullptr; }
}

// ───────────────────────── 风筝 ─────────────────────────
struct Kite { Sprite *s = nullptr, *str[9] = {}; float x = 0, y = 0, vx = 0, vy = 0, ang = 0, t = 0, ax = 0, ay = 0; bool held = false, lost = false; Veil veil{}; };
static Kite kite; static const float KITE_LINE = 330;

static void freeKite() { freeSprite(kite.s); for (Sprite *&t : kite.str) freeSprite(t); kite = Kite(); }
static void kiteAnchor(float &x, float &y) {
    if (Body *b = firstMan()) b->hand(windSide > 0 ? 1 : -1, x, y); else { x = W * .3f; y = groundY(x) - 2 * S; }                    // 没有雪人就拴在地上
}
static bool stepKite(float dt) {
    if (env.wind < .55f && !kite.s) return false;
    if (!kite.s) {
        if (scene != WIND) return false;
        Canvas &c = scratch; float q = 1.15f * S, ox = 24 * q, oy = 32 * q; c.reset(int(50 * q), int(122 * q)); Color p[4] = {CLAY, CREAM, {112, 152, 176}, {238, 196, 112}};
        float px = ox, py = oy + 28 * q; for (int i = 1; i <= 24; i++) { float ny = oy + (28 + i * 2.5f) * q, nx = ox + std::sin(i * .42f) * 5.5f * q; c.line(px, py, nx, ny, .7f * q, .7f * q, {206, 196, 184}); px = nx; py = ny; if (i % 7 == 0) { c.poly({px, py, px - 6 * q, py - 3.4f * q, px - 6 * q, py + 3.4f * q}, p[i / 7 % 4]); c.poly({px, py, px + 6 * q, py + 3.4f * q, px + 6 * q, py - 3.4f * q}, p[i / 7 % 4]); } }
        c.poly({ox, oy - 28 * q, ox + 20 * q, oy - 5 * q, ox, oy - 5 * q}, p[1]); c.poly({ox, oy - 28 * q, ox, oy - 5 * q, ox - 20 * q, oy - 5 * q}, p[0]);
        c.poly({ox, oy - 5 * q, ox + 20 * q, oy - 5 * q, ox, oy + 29 * q}, p[2]); c.poly({ox, oy - 5 * q, ox, oy + 29 * q, ox - 20 * q, oy - 5 * q}, p[3]);
        c.line(ox, oy - 27 * q, ox, oy + 28 * q, .6f * q, .6f * q, {110, 90, 78}, .8f); c.line(ox - 19 * q, oy - 5 * q, ox + 19 * q, oy - 5 * q, .6f * q, .6f * q, {110, 90, 78}, .8f);
        kite.s = newSprite(L_FAR, bake(c), true); for (Sprite *&t : kite.str) t = newThread(L_FAR, {214, 208, 200}, .75f);
        kiteAnchor(kite.x, kite.y); kite.y -= 20 * S;
    }
    Kite &k = kite; k.t += dt; float ax, ay; kiteAnchor(ax, ay); const float L = KITE_LINE * S; bool busy = k.held || k.lost;
    if (k.lost) { k.vx = damp(k.vx, windNow * 700 * S, 1.5f, dt); k.vy = damp(k.vy, (-150 + 60 * std::sin(k.t * 4)) * S, 1.5f, dt); k.ang += dt * 1.6f * windSide; }
    else if (k.held) {
        float ox = k.x, oy = k.y, q = 1 - std::exp(-16 * dt); k.x += (curX - k.x) * q; k.y += (curY - k.y) * q; k.vx = (k.x - ox) / dt; k.vy = (k.y - oy) / dt;
        if (len(k.x - ax, k.y - ay) > L * 1.8f) { k.lost = true; k.held = false; k.t = 0; }                                       // 拉得太远，线断了
    } else {
        float e = .92f + .10f * std::sin(now * .8f) + .06f * std::sin(now * 2.3f), tx = ax + windSide * L * std::cos(e), ty = ay - L * std::sin(e) * smooth(.3f, .9f, env.wind);
        k.vx += ((tx - k.x) * 7 - k.vx * 2.6f) * dt; k.vy += ((ty - k.y) * 7 - k.vy * 2.6f) * dt; k.vx = clampf(k.vx, -900 * S, 900 * S); k.vy = clampf(k.vy, -900 * S, 900 * S);
    }
    if (!k.held) { k.x += k.vx * dt; k.y += k.vy * dt; }
    if (!k.lost) k.ang = damp(k.ang, windSide * .42f + clampf(k.vx * .0011f / S, -.7f, .7f), 6, dt);
    if (k.lost && (k.x < -120 * S || k.x > W + 120 * S || k.y < -160 * S || k.t > 9)) { freeKite(); return false; }                      // 雪人很快会再放一只
    float show = clampf((env.wind - .15f) * 3, 0, 1) * min(1.f, k.lost ? 1.f : k.t * 2), q = 1.15f * S; if (scene != WIND && env.wind < .2f) { freeKite(); return false; }
    placeM(k.s, about(24 * q, 32 * q, k.x, k.y, k.ang)); show *= k.veil.step(k.x, k.y, len(curX - k.x, curY - k.y) < 34 * S, dt, .5f); fade(k.s, show);
    float d = len(k.x - ax, k.y - ay), sag = max(0.f, L * 1.06f - d) * .55f, mx = (ax + k.x) / 2, my = (ay + k.y) / 2 + sag, px = ax, py = ay, cut = k.lost ? max(0.f, 1 - k.t * 1.6f) : 1;
    for (int i = 0; i < 9; i++) { float t = (i + 1) / 9.f, u = 1 - t, x = u * u * ax + 2 * u * t * mx + t * t * k.x, y = u * u * ay + 2 * u * t * my + t * t * k.y; stretch(k.str[i], px, py, x, y, 1.5f * S); fade(k.str[i], show * cut); px = x; py = y; }
    return busy;
}

// ───────────────────────── 纸船 ─────────────────────────
struct Boat { Sprite *s; float x, y, vx, vy, ang, dry; bool held, air; };
static vector<Boat *> boats; static Tex *boatTex[3];

static void freeBoat(size_t i) { freeSprite(boats[i]->s); delete boats[i]; boats.erase(boats.begin() + i); if (boats.empty()) for (Tex *&t : boatTex) { freeTex(t); t = nullptr; } }
static Boat *boatAt(float x, float y) { for (Boat *b : boats) if (std::fabs(x - b->x) < 19 * S && y > b->y - 20 * S && y < b->y + 10 * S) return b; return nullptr; }
static Boat *launch(float x, float y) {
    static int turn = 0; int k = turn++ % 3; Tex *&t = boatTex[k];
    if (!t) {
        Canvas &c = scratch; float q = S, ox = 20 * q, oy = 21 * q; c.reset(int(40 * q), int(32 * q)); Color p = k == 0 ? Color{246, 243, 235} : k == 1 ? Color{236, 150, 120} : Color{150, 190, 214}, d = mix(p, {70, 74, 84}, .22f);
        c.poly({ox, oy - 18 * q, ox + 9 * q, oy - 1 * q, ox, oy - 1 * q}, d); c.poly({ox, oy - 18 * q, ox, oy - 1 * q, ox - 9 * q, oy - 1 * q}, p);
        c.poly({ox - 18 * q, oy - 5 * q, ox, oy - 1 * q, ox + 18 * q, oy - 5 * q, ox + 11 * q, oy + 8 * q, ox - 11 * q, oy + 8 * q}, p);
        c.poly({ox, oy - 1 * q, ox + 18 * q, oy - 5 * q, ox + 11 * q, oy + 8 * q, ox, oy + 8 * q}, d);
        t = bake(c);
    }
    if (boats.size() >= 8) freeBoat(0);
    Boat *b = new Boat{newSprite(L_BACK, t), x, y, 0, 60 * S, rnd(-.2f, .2f), 0, false, true}; boats.push_back(b); return b;
}
static bool stepBoats(float dt) {
    bool busy = false;
    for (size_t i = 0; i < boats.size();) {
        Boat *b = boats[i]; float x = clampf(b->x, 0, W), rest = surfaceY(x) - (liquid() ? 3 : 8) * S;
        if (b->held) { float ox = b->x, oy = b->y, k = 1 - std::exp(-20 * dt); b->x += (curX - b->x) * k; b->y += (min(curY, rest + 8 * S) - b->y) * k; b->vx = (b->x - ox) / dt; b->vy = (b->y - oy) / dt; b->ang = damp(b->ang, clampf(b->vx * .0006f / S, -.5f, .5f), 8, dt); busy = true; }
        else if (b->air) {
            b->vy += 1100 * S * dt; b->x += b->vx * dt; b->y += b->vy * dt; b->ang = damp(b->ang, 0, 2, dt); busy = true;
            if (b->vy > 0 && b->y >= rest) { if (liquid()) { ripple(b->x, clampf(b->vy * .014f, 1.5f * S, 7 * S), 15 * S); burst(b->x, rest, 0, -40 * S, 3, 130, 20 * S, B_WATER); } b->y = rest; b->air = false; b->vx *= .5f; b->vy = 0; }
        } else if (liquid()) {                              // 顺着水面的坡滑，风也推它
            float slope = clampf((waterY(x + 12 * S) - waterY(x - 12 * S)) / (24 * S), -.6f, .6f);
            b->vx += (slope * 1500 + windNow * 260) * S * dt; b->vx *= std::exp(-dt * .9f); b->x += b->vx * dt;
            b->y = damp(b->y, rest, 24, dt); b->ang = damp(b->ang, std::atan(slope) + clampf(b->vx * .0006f / S, -.15f, .15f), 10, dt); b->dry = 0;
        } else { b->vx = 0; b->y = damp(b->y, rest, 10, dt); if (ice < .5f) { b->ang = damp(b->ang, i & 1 ? .22f : -.22f, 3, dt); b->dry += dt; } }      // 冻住了，或者搁浅了
        if (!b->held && b->x < 20 * S) { b->x = 20 * S; b->vx = std::fabs(b->vx) * .5f; } else if (!b->held && b->x > W - 20 * S) { b->x = W - 20 * S; b->vx = -std::fabs(b->vx) * .5f; }
        for (Boat *o : boats) if (o != b && !o->held && !b->held && std::fabs(o->x - b->x) < 30 * S && !o->air && !b->air) { float p = (o->x < b->x ? 1 : -1) * 26 * S * dt; b->x += p; o->x -= p; }
        if (b->dry > 12) { freeBoat(i); continue; }
        fade(b->s, clampf((12 - b->dry) / 2, 0, 1)); placeM(b->s, about(20 * S, 22 * S, b->x, b->y, b->ang)); i++;
    }
    return busy;
}
static bool overWater(float x, float y) { return liquid() && level > 3 * S && x >= 0 && x < W && y >= waterY(x) - 3 * S && y < H; }
