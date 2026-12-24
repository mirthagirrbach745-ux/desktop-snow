// 花草、蝴蝶、萤火虫和雾里的兔子。
#pragma once
#include "props.h"

static float fogClear(float x);                             // 地面 x 处的雾被擦开了多少

// ───────────────────────── 花草：湿的土照到太阳才长 ─────────────────────────
struct Plant { Sprite *s = nullptr; float x = 0, grow = 0, size = 1, speed = 1, lean = 0, leanV = 0, put = 9; int kind = 0; bool bare = false; };
static vector<Plant> plants; static int blooming = 0, grown = 0;
static const Color PETAL_OF[6] = {{}, {}, {248, 243, 232}, {224, 118, 92}, {240, 164, 188}, {244, 200, 104}};

static Tex *plantTex(int kind, int state) {                 // state：0 开着 1 合拢 2 花瓣被吹掉了
    static Tex *made[6][3]; if (kind < 2) state = 0;
    Tex *&t = made[kind][state]; if (t) return t;
    Canvas &c = scratch; float q = S, ox = 18 * q, oy = 51 * q; c.reset(int(36 * q), int(52 * q));
    auto blade = [&](float x0, float x1, float h, float w, Color k) {
        float px = ox + x0 * q, py = oy;
        for (int i = 1; i <= 6; i++) { float u = i / 6.f, nx = ox + mixf(x0, x1, u * u) * q, ny = oy - h * u * q; c.line(px, py, nx, ny, w * (1.2f - u) * q, w * (1.05f - u) * q + .25f * q, k); px = nx; py = ny; }
    };
    Color g1{84, 136, 82}, g2{112, 166, 100}, g3{140, 188, 116};
    if (kind == 0) { blade(-3, -11, 15, 1.5f, g1); blade(3, 11, 17, 1.5f, g1); blade(-1, -5, 23, 1.6f, g2); blade(1, 5, 20, 1.6f, g3); blade(0, 1, 26, 1.5f, g2); }
    else if (kind == 1) { blade(-2, -13, 11, 1.4f, g2); blade(2, 9, 13, 1.4f, g3); blade(0, -3, 17, 1.5f, g1); blade(1, 13, 9, 1.4f, g1); }
    else {
        float hx = ox + (kind == 3 ? 0 : 1.5f) * q, hy = oy - (kind == 3 ? 34 : 38) * q; Color p = PETAL_OF[kind], core{238, 184, 78};
        blade(0, -8, 16, 1.9f, g2); blade(0, 8, 20, 1.9f, g1); c.line(ox, oy, hx, hy, 1.2f * q, .9f * q, g1);
        if (state == 2) { c.dot(hx, hy, 2.4f * q, mix(core, {120, 100, 70}, .5f)); c.line(hx, hy, hx - 3 * q, hy + 2 * q, .8f * q, .5f * q, g1); c.line(hx, hy, hx + 3 * q, hy + 2 * q, .8f * q, .5f * q, g1); }
        else if (state == 1) { c.ellipse(hx, hy - 3 * q, 3.1f * q, 6 * q, mix(p, {90, 90, 100}, .18f)); c.ellipse(hx, hy + 1 * q, 3.3f * q, 2.8f * q, g1); }
        else if (kind == 3) { Color dk = mix(p, {120, 40, 40}, .22f); c.ellipse(hx, hy - 3 * q, 4 * q, 7.6f * q, dk); c.ellipse(hx - 3.1f * q, hy - 2.4f * q, 3.2f * q, 7.2f * q, p, 1, -.16f); c.ellipse(hx + 3.1f * q, hy - 2.4f * q, 3.2f * q, 7.2f * q, mix(p, {255, 190, 160}, .25f), 1, .16f); }
        else {
            int n = kind == 2 ? 10 : kind == 4 ? 7 : 8; float rp = kind == 2 ? 5.4f : 5.0f, rl = kind == 2 ? 3.7f : 4.2f, rw = kind == 2 ? 1.75f : 2.7f;
            for (int i = 0; i < n; i++) { float a = i * 6.2832f / n + .2f; c.ellipse(hx + std::cos(a) * rp * q, hy + std::sin(a) * rp * .92f * q, rl * q, rw * q, i & 1 ? p : mix(p, {150, 110, 120}, .14f), 1, a); }
            c.dot(hx, hy, 2.8f * q, kind == 5 ? Color{150, 96, 56} : core);
        }
    }
    return t = bake(c);
}
static void makeGarden() {
    for (Plant &p : plants) freeSprite(p.s);
    plants.assign(size_t(max(1.f, W / (25 * S))), Plant());
    for (size_t i = 0; i < plants.size(); i++) { Plant &p = plants[i]; p.x = (i + .5f + rnd(-.36f, .36f)) * 25 * S; p.size = rnd(.72f, 1.08f); p.speed = rnd(.6f, 1.3f); p.kind = rnd() < .52f ? int(rnd() * 1.99f) : 2 + int(rnd() * 3.99f); }
}
static bool open(const Plant &p) { return p.kind >= 2 && p.grow > .62f && !p.bare && env.night < .5f && env.snow < .4f && env.rain < .6f; }
static void flowerHead(const Plant &p, float &x, float &y) { float k = mixf(.12f, 1, p.grow) * p.size; x = p.x + p.lean * 40 * S * k; y = floorY() - 40 * S * k; }

static void stepPlants(float dt) {
    static float clock = 0; clock += dt; bool grow = clock > .1f; float step = clock; if (grow) { clock = 0; blooming = grown = 0; }
    for (Plant &p : plants) {
        if (grow) {
            float light = sunAt(p.x) + env.clouds * .08f + env.rain * .15f, d = depth(p.x), cap = env.sun > .3f ? 1 : .42f;      // 没有太阳只长草，不开花
            if (env.snow > .4f || d > 7 * S) p.grow = p.grow > .2f ? max(.2f, p.grow - step * .06f) : p.grow;                    // 被雪盖住，等雪化了再长
            else if (wet[min(int(wet.size()) - 1, int(p.x / STEP))] > .2f && light > .04f && p.grow < cap) p.grow = min(cap, p.grow + light * .115f * p.speed * step);
            if (env.wind > .7f && open(p) && rnd() < step * .16f) { p.bare = true; float x, y; flowerHead(p, x, y); for (int i = 0; i < 4; i++) emit(B_PETAL, p.kind == 3 ? 0 : p.kind == 4 ? 1 : p.kind == 2 ? 2 : 3, x + rnd(-5, 5) * S, y + rnd(-5, 5) * S, windNow * 200 * S, rnd(-90, -10) * S, 7); }
            else if (p.bare && env.sun > .5f && rnd() < step * .05f) p.bare = false;
            grown += p.kind >= 2 && p.grow > .6f; blooming += open(p);
        }
        if (p.grow < .03f) { if (p.s) freeSprite(p.s); continue; }
        // 风吹、鼠标拨都会让它弯腰
        float calm = windNow * (.55f + .16f * std::sin(now * 3.1f + p.x * .013f)); if (env.wind < .12f) calm = 0;
        if (std::fabs(curX - p.x) < 24 * S && curY > H - 60 * S && std::fabs(curVX) > 120 * S) p.leanV += clampf(curVX * .006f / S, -7, 7) * dt * 10;
        if (std::fabs(p.lean - calm) > .012f || std::fabs(p.leanV) > .03f) { p.leanV += ((calm - p.lean) * 90 - p.leanV * 5) * dt; p.lean = clampf(p.lean + p.leanV * dt, -1.1f, 1.1f); }
        Tex *t = plantTex(p.kind, open(p) ? 0 : p.bare ? 2 : 1); if (!p.s) { p.s = newSprite(L_PLANT, t); p.put = 9; } else setTex(p.s, t);
        float k = mixf(.12f, 1, p.grow) * p.size, mark = p.lean + k * 4 + floorY() * .1f / S;
        if (std::fabs(mark - p.put) > .008f) { p.put = mark; placeM(p.s, about(18 * S, 51 * S, p.x, floorY() + 1, 0, k, k, p.lean)); }
    }
}

// ───────────────────────── 蝴蝶：花多了才来 ─────────────────────────
struct Moth { Sprite *s; float x, y, tx, ty, t, phase; bool rest; };
static vector<Moth> moths; static Tex *mothTex;
static void stepMoths(float dt) {
    size_t want = env.sun > .6f ? min(3, blooming / 4) : 0;
    if (!mothTex && want) {
        Canvas &c = scratch; c.reset(int(28 * S), int(22 * S)); float m = 14 * S, y = 10 * S;
        for (int side = -1; side <= 1; side += 2) { c.ellipse(m + side * 6 * S, y - 2.5f * S, 6 * S, 4.6f * S, {238, 150, 106}, 1, side * -.5f); c.ellipse(m + side * 4.6f * S, y + 4.4f * S, 4 * S, 3.4f * S, {246, 196, 128}, 1, side * .5f); c.dot(m + side * 8.4f * S, y - 4 * S, 1.3f * S, {250, 240, 224}); }
        c.line(m, y - 4 * S, m, y + 6 * S, 1.1f * S, .8f * S, {84, 62, 54}); mothTex = bake(c);
    }
    if (moths.size() < want && rnd() < dt * .7f) { float side = rnd() < .5f ? -20 * S : W + 20 * S; moths.push_back({newSprite(L_FRONT, mothTex), side, H - rnd(120, 260) * S, W * .5f, H - 80 * S, 0, rnd() * 6, false}); }
    for (size_t i = 0; i < moths.size();) {
        Moth &m = moths[i]; m.t -= dt; bool leave = i >= want; float sp = len(curVX, curVY);
        if (m.rest && len(curX - m.x, curY - m.y) < 60 * S && sp > 150 * S) m.t = 0;        // 一靠近就飞走
        if (leave) { m.rest = false; m.tx = m.x < W / 2 ? -60 * S : W + 60 * S; m.ty = m.y - 40 * S; }
        else if (m.t <= 0) { m.rest = false; const Plant &p = plants[size_t(rnd() * plants.size() * .999f)]; if (open(p)) { flowerHead(p, m.tx, m.ty); m.ty -= 5 * S; m.t = rnd(5, 9); } }
        float dx = m.tx - m.x, dy = m.ty - m.y, d = len(dx, dy);
        if (!leave && d < 3 * S) m.rest = true;
        if (!m.rest) { float v = min(d * 2.2f, 85 * S) / max(d, 1.f); m.x += (dx * v + std::sin(now * 5 + m.phase) * 26 * S * min(1.f, d / (40 * S))) * dt; m.y += (dy * v + std::cos(now * 6.3f + m.phase) * 44 * S * min(1.f, d / (40 * S))) * dt; }
        if (leave && (m.x < -40 * S || m.x > W + 40 * S)) { freeSprite(m.s); moths.erase(moths.begin() + i); continue; }
        float flap = m.rest ? .55f + .45f * std::cos(now * 2.4f + m.phase) : std::fabs(std::cos(now * 13 + m.phase)); placeM(m.s, about(14 * S, 11 * S, m.x, m.y, clampf(dx * .004f / S, -.5f, .5f), .18f + .82f * flap, 1)); i++;
    }
}

// ───────────────────────── 萤火虫：从花里飞出来，跟着鼠标 ─────────────────────────
struct Fly { Sprite *s; float x, y, vx, vy, phase; };
static vector<Fly> flies; static Tex *flyTex;
static void stepFlies(float dt) {
    size_t want = env.night > .5f ? size_t(min(11, 4 + grown / 3)) : 0;
    if (!flyTex && want) { scratch.reset(int(26 * S), int(26 * S)); scratch.glow(13 * S, 13 * S, 13 * S, {255, 226, 120}, .75f, .3f, 2.2f); scratch.dot(13 * S, 13 * S, 1.5f * S, {255, 250, 214}); flyTex = bake(scratch); }
    if (flies.size() < want && rnd() < dt * 2.5f) {
        float x = rnd() * W, y = H - 12 * S; for (int k = 0; k < 12; k++) { const Plant &p = plants[size_t(rnd() * plants.size() * .999f)]; if (p.kind >= 2 && p.grow > .5f) { flowerHead(p, x, y); break; } }
        flies.push_back({newSprite(L_GLOW, flyTex), x, y, 0, -20 * S, rnd() * 6.28f}); fade(flies.back().s, 0);
    }
    for (size_t i = 0; i < flies.size();) {
        Fly &f = flies[i]; float dx = curX - f.x, dy = curY - f.y, d = len(dx, dy) + 1, near = d < 520 * S && curY > H * .3f ? 1.f : 0.f, ring = (46 + 9 * (i % 5)) * S, pull = near * clampf((d - ring) / (90 * S), -1, 1) * 170 * S;
        f.vx += (dx / d * pull + (-dy / d * near * 60 + std::sin(now * .9f + f.phase * 3) * 34) * S) * dt; f.vy += (dy / d * pull + (dx / d * near * 60 + std::cos(now * 1.1f + f.phase * 5) * 26) * S) * dt;
        if (!near) f.vy += clampf((H - 70 * S - f.y) * .5f, -40 * S, 40 * S) * dt;
        float keep = std::exp(-1.1f * dt); f.vx *= keep; f.vy *= keep; f.x += f.vx * dt; f.y = min(f.y + f.vy * dt, H - 6 * S);
        if (f.x < 0 || f.x > W) f.vx = (f.x < 0 ? 40 : -40) * S;
        float glow = (i < want ? 1.f : 0.f) * (.55f + .45f * std::sin(now * 2.1f + f.phase * 7)); f.phase += 0; float o = damp(f.s->o, glow, 3, dt); fade(f.s, o); place(f.s, f.x - 13 * S, f.y - 13 * S);
        if (i >= want && o < .05f) { freeSprite(f.s); flies.erase(flies.begin() + i); } else i++;
    }
}

// ───────────────────────── 兔子：躲在雾里，擦到它就跑；找到三次就留下来陪雪人 ─────────────────────────
struct Rabbit { enum State { NONE, HIDE, SHOW, HOP, FRIEND, LEAVE } st = NONE; Sprite *s = nullptr; float x = 0, from = 0, to = 0, hopTo = 0, t = 0, seen = 0, lift = 0, dir = 1, wait = 0; int found = 0, hops = 0; };
static Rabbit bun; static Tex *bunTex[2];

static Tex *rabbitTex(int leap) {
    Tex *&t = bunTex[leap]; if (t) return t;
    Canvas &c = scratch; float q = S; c.reset(int(48 * q), int(46 * q)); Color fur{222, 211, 198}, dark{196, 183, 168}, pink{232, 164, 160}, eye{52, 44, 42};
    if (!leap) {
        c.dot(9 * q, 36 * q, 4 * q, CREAM); c.ellipse(20 * q, 34 * q, 11.5f * q, 10 * q, fur); c.ellipse(17 * q, 37 * q, 7.5f * q, 6.5f * q, dark, .45f);
        c.ellipse(18 * q, 43 * q, 8 * q, 2.4f * q, fur); c.ellipse(29 * q, 41.5f * q, 3 * q, 3.6f * q, fur);
        c.line(27 * q, 18 * q, 22 * q, 5 * q, 2.7f * q, 2.1f * q, dark); c.line(31 * q, 17 * q, 30.5f * q, 3.5f * q, 2.8f * q, 2.1f * q, fur); c.line(31 * q, 16 * q, 30.6f * q, 6 * q, 1.2f * q, .9f * q, pink);
        c.ellipse(31 * q, 23 * q, 8 * q, 7 * q, fur); c.dot(33.6f * q, 21.4f * q, 1.35f * q, eye); c.dot(38.2f * q, 24.2f * q, 1.2f * q, pink); c.ellipse(34 * q, 26.4f * q, 2.2f * q, 1.3f * q, pink, .45f);
    } else {
        c.line(14 * q, 31 * q, 4 * q, 37 * q, 3.4f * q, 2.2f * q, dark); c.line(31 * q, 31 * q, 41 * q, 36 * q, 2.8f * q, 1.9f * q, fur); c.dot(7 * q, 25 * q, 3.8f * q, CREAM);
        c.ellipse(21 * q, 27 * q, 14 * q, 8.4f * q, fur, 1, -.16f); c.line(33 * q, 14 * q, 21 * q, 9 * q, 2.6f * q, 2 * q, dark); c.line(34 * q, 13 * q, 23 * q, 5.5f * q, 2.7f * q, 2 * q, fur);
        c.ellipse(36.5f * q, 18.5f * q, 7.6f * q, 6.6f * q, fur); c.dot(39 * q, 17 * q, 1.35f * q, eye); c.dot(43.6f * q, 19.6f * q, 1.2f * q, pink);
    }
    return t = bake(c);
}
static void freeRabbit() { freeSprite(bun.s); for (Tex *&t : bunTex) { freeTex(t); t = nullptr; } bun = Rabbit(); }
static void sendRabbit(float to) { bun.st = Rabbit::HOP; bun.from = bun.x; bun.to = to; bun.t = 1; bun.hops = 0; }
static float hideout(float from) {                          // 换个地方躲：首先别躲进雪人的灯光里，其次离得远一点
    float best = -1, spot = 0;
    for (int i = 0; i < 40 && best < 3; i++) {
        float x = rnd(.06f, .94f) * W; bool dark = true; for (Body *b : bodies) if (b->man() && std::fabs(b->x - x) < 200 * S) dark = false;
        float score = (dark ? 2 : 0) + min(1.f, std::fabs(x - from) / min(420 * S, W * .3f)); if (score > best) { best = score; spot = x; }
    }
    return spot;
}
static bool stepRabbit(float dt) {
    Rabbit &b = bun; Body *man = firstMan(); bool foggy = env.fog > .6f;
    if (b.st == Rabbit::NONE) { if (!foggy) return false; b.s = newSprite(L_FRONT, rabbitTex(0)); fade(b.s, 0); b.st = Rabbit::HIDE; b.x = hideout(-1e6f); }
    float show = 1, clear = fogClear(b.x); b.wait = max(0.f, b.wait - dt); bool leap = false;
    if (b.st == Rabbit::HIDE) {
        show = smooth(.2f, .75f, clear) * smooth(.3f, .7f, env.fog); b.seen = clear > .55f ? b.seen + dt : 0;
        if (!foggy && env.fog < .1f) { freeRabbit(); return false; }
        if (b.seen > .3f) { b.st = Rabbit::SHOW; b.t = 0; b.found++; for (int i = 0; i < 5; i++) emit(B_SPARK, i & 3, b.x + rnd(-14, 14) * S, groundY(b.x) - 40 * S, rnd(-90, 90) * S, rnd(-130, -40) * S, 1.1f, false); }
    } else if (b.st == Rabbit::SHOW) {
        b.t += dt; b.lift = max(0.f, std::sin(b.t * 9)) * 9 * S * (b.t < .7f);
        if (b.t > .95f) sendRabbit(b.found >= 3 && man ? man->x + (man->x > W / 2 ? -1 : 1) * (man->R(0) + 34 * S) : hideout(b.x));
    } else if (b.st == Rabbit::HOP || b.st == Rabbit::LEAVE) {
        if (b.t >= 1) {                                     // 每一跳
            if (std::fabs(b.to - b.x) < 4 * S) { if (b.st == Rabbit::LEAVE) { freeRabbit(); return false; } b.st = b.found >= 3 && man ? Rabbit::FRIEND : Rabbit::HIDE; b.seen = 0; b.t = 0; }
            else { b.from = b.x; b.hopTo = b.x + clampf(b.to - b.x, -92 * S, 92 * S); b.dir = b.to > b.x ? 1 : -1; b.t = 0; b.hops++; }
        } else { b.t = min(1.f, b.t + dt / .34f); b.x = mixf(b.from, b.hopTo, b.t); b.lift = 4 * b.t * (1 - b.t) * 27 * S; leap = b.t < .82f; if (b.t >= 1) { b.lift = 0; ripple(b.x, 2 * S, 10 * S); } }
        show = b.found >= 3 || b.st == Rabbit::LEAVE ? 1 : max(clear, 1.2f - b.hops * .3f);
    } else {                                                // 朋友：坐在雪人旁边，鼠标靠近会蹦一下
        float spot = man ? man->x + (man->x > W / 2 ? -1 : 1) * (man->R(0) + 34 * S) : 0; if (man) b.dir = man->x > b.x ? 1 : -1;
        if (!man) { b.st = Rabbit::LEAVE; b.to = b.x < W / 2 ? -60 * S : W + 60 * S; b.t = 1; } else if (std::fabs(spot - b.x) > 26 * S) sendRabbit(spot);
        if (b.lift <= 0 && b.wait <= 0 && len(curX - b.x, curY - H) < 70 * S) { b.t = 0; b.wait = 2.4f; }
        if (b.wait > 1.9f) { b.t += dt; b.lift = max(0.f, std::sin(min(b.t / .4f, 1.f) * 3.1416f)) * 20 * S; } else b.lift = 0;
        leap = false;
    }
    setTex(b.s, rabbitTex(leap)); fade(b.s, damp(b.s->o, show, 8, dt)); placeM(b.s, about(22 * S, 44 * S, b.x, surfaceY(clampf(b.x, 0, W)) + 3 * S - b.lift, leap ? b.dir * (b.t - .45f) * .7f : 0, b.dir, 1));
    return b.st == Rabbit::SHOW || b.st == Rabbit::HOP || b.st == Rabbit::LEAVE || b.lift > 0;
}
