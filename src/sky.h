// 天上的东西：雪花、雨滴、落叶、太阳、月亮、星星、云、闪电、彩虹、雾。
#pragma once
#include "garden.h"

// ───────────────────────── 落下来的东西 ─────────────────────────
enum FallKind { F_OFF, F_FLAKE, F_DROP, F_LEAF, F_SHOWER, F_PUFF, F_KINDS };      // SHOWER、PUFF：从云里挤出来的雨和雪
struct Fall { Sprite *s; float x, y, v, sway, phase, z; FallKind kind; };
static vector<Fall> falls; static int active[F_KINDS]; static Tex *flakeTex[12], *dropTex[3], *leafTex[4]; static float dropLean = 9, strength = 1;

static void initFlakes() {                                  // 雪花：四档大小，每档三种形状
    for (int i = 0; i < 12; i++) {
        int z = i / 3, sz = int(std::ceil(9 * S)); Canvas &c = scratch; c.reset(sz, sz);
        float r = (.75f + z * .42f) * S, a = rnd() * 3.14f, m = sz / 2.f, l = r * (.3f + rnd() * .5f);
        c.line(m - std::cos(a) * l, m - std::sin(a) * l, m + std::cos(a) * l, m + std::sin(a) * l, r, r * .8f, SNOWC, .5f + z * .13f); flakeTex[i] = bake(c);
    }
}
static void drawDrops(float lean) {                         // 雨丝跟着风斜
    dropLean = lean; int sz = int(std::ceil(30 * S));
    for (int i = 0; i < 3; i++) {
        Canvas &c = scratch; c.reset(sz, sz); float m = sz / 2.f, l = (6 + i * 2.6f) * S, dx = std::sin(lean) * l, dy = std::cos(lean) * l;
        c.line(m - dx, m - dy, m + dx, m + dy, .28f * S, (.6f + i * .16f) * S, {166, 194, 218}, .42f + i * .14f);
        if (!dropTex[i]) dropTex[i] = newTex(sz, sz);
        upload(dropTex[i], c);
    }
}
static void drawLeaves() {
    static const Color col[4] = {{208, 124, 62}, {190, 86, 56}, {224, 174, 86}, {156, 146, 76}};
    for (int i = 0; i < 4; i++) {
        Canvas &c = scratch; int sz = int(24 * S); c.reset(sz, sz); float m = 12 * S; Color vein = mix(col[i], {80, 48, 36}, .4f);
        c.fill(2 * S, 5 * S, 22 * S, 19 * S, 1, [&](float x, float y) { float u = (x - m) / (9.5f * S), w = (i & 1 ? 4.6f : 5.6f) * S * (1 - u * u) * (1 + .25f * u); return u * u > 1 ? 9.f : std::fabs(y - m) - w; }, [&](int x, int y) { return mix(col[i], vein, y > m ? .28f : 0); });
        c.line(m - 11 * S, m + .5f * S, m + 7 * S, m, .7f * S, .4f * S, vein); leafTex[i] = bake(c);
    }
}
static void setFall(Fall &f, FallKind k, float x, float y) {
    if (f.kind != k) { active[f.kind]--; active[k]++; f.kind = k; setLayer(f.s, k == F_OFF ? -1 : L_FALL); }
    if (k == F_OFF) return;
    f.x = x; f.y = y; f.phase = rnd() * 6.28f; float z = rnd();
    if (k == F_FLAKE || k == F_PUFF) { z *= z; f.v = k == F_PUFF ? rnd(120, 190) * S : (26 + z * 42 + rnd() * 12) * S; f.sway = rnd(5, 18) * S; if (k == F_PUFF) z = .55f + z * .44f; setTex(f.s, flakeTex[min(3, int(z * 4)) * 3 + int(rnd() * 2.99f)]); }
    else if (k == F_LEAF) { f.sway = rnd(1.4f, 3.6f) * (rnd() < .5f ? -1 : 1); f.v = rnd(.7f, 1.35f); setTex(f.s, leafTex[int(rnd() * 3.99f)]); }
    else { f.v = (800 + z * 380) * S; setTex(f.s, dropTex[min(2, int(z * 3))]); }
    f.z = z;
}
static void addFall(FallKind k, float x, float y) {
    for (Fall &f : falls) if (f.kind == F_OFF) { setFall(f, k, x, y); return; }
    if (falls.size() >= 480) return;
    Fall f{}; f.s = newSprite(-1, nullptr); f.kind = F_OFF; active[F_OFF]++; falls.push_back(f); setFall(falls.back(), k, x, y);
}
static void soak(float x, float reach) { for (int i = max(0, int((x - reach) / STEP)); i <= min(int(wet.size()) - 1, int((x + reach) / STEP)); i++) wet[i] = min(1.f, wet[i] + .12f); }

static void tickFalls(float dt) {
    float area = W / S * H / S, slant = windNow * 430 * S, lean = std::atan2(slant, 980 * S);
    int want[F_KINDS] = {0, int(area / 17000 * density * env.snow), int(area / 11500 * env.rain * strength), int(W / S / 80 * smooth(.35f, .9f, env.wind)), 0, 0};
    if ((want[F_DROP] || active[F_SHOWER] || env.clouds > 0) && std::fabs(lean - dropLean) > .05f) drawDrops(lean);
    if (want[F_LEAF] && !leafTex[0]) drawLeaves();
    static float due[F_KINDS]; const float fill[F_KINDS] = {1, 3, 1.1f, 2.5f, 1, 1};
    for (int k = F_FLAKE; k <= F_LEAF; k++) {
        due[k] = active[k] < want[k] ? due[k] + want[k] / fill[k] * dt : 0;
        for (; due[k] >= 1 && active[k] < want[k]; due[k]--) addFall(FallKind(k), k == F_LEAF ? (windSide > 0 ? -1 : 1) * rnd(20, 300) * S + (windSide > 0 ? 0 : W) : rnd() * W, k == F_DROP ? -rnd() * H * .4f : rnd() * H * .95f);
    }
    for (Fall &f : falls) {
        if (f.kind == F_OFF) continue;
        bool over = active[f.kind] > want[f.kind] && f.kind <= F_LEAF; float half = f.s->tex->w / 2.f;
        if (f.kind == F_FLAKE || f.kind == F_PUFF) {
            if (over && rnd() < dt * 1.1f) { setFall(f, active[F_DROP] < want[F_DROP] ? F_DROP : F_OFF, f.x, f.y); continue; }                  // 天暖了，雪花在半空变成雨滴
            f.y += f.v * dt; f.x += (std::sin(now * .7f + f.phase) * f.sway + windNow * (150 + 190 * f.z) * S) * dt;
            if (f.x < -9 * S) f.x += W + 16 * S; else if (f.x > W + 9 * S) f.x -= W + 16 * S;
            if (f.y > H - PH && f.y > surfaceY(clampf(f.x, 0, W)) - 2 * S) {
                if (f.kind == F_PUFF) { if (liquid()) flow(9 * S * S); else deposit(clampf(f.x, 0, W), 26 * S * S, 8 * S); setFall(f, F_OFF, 0, 0); }
                else if (over) setFall(f, F_OFF, 0, 0); else setFall(f, F_FLAKE, rnd() * W, -8 * S);
                continue;
            }
        } else if (f.kind == F_LEAF) {
            float ground = surfaceY(clampf(f.x, 0, W)) - 5 * S, gust = 1 + .35f * std::sin(now * 1.7f + f.phase);
            f.x += windNow * 370 * S * f.v * gust * dt; f.y += (std::sin(now * 1.9f * f.v + f.phase) * 95 + 26 + (over ? 130 : 0)) * S * dt;
            if (len(curX - f.x, curY - f.y) < 70 * S) { f.x += curVX * .35f * dt; f.y += curVY * .35f * dt; }                            // 鼠标扫过会带起叶子
            if (f.y > ground) { f.y = ground; if (over) { setFall(f, F_OFF, 0, 0); continue; } }
            if (f.x < -40 * S || f.x > W + 40 * S || f.y < -60 * S) { if (over) { setFall(f, F_OFF, 0, 0); continue; } setFall(f, F_LEAF, windNow > 0 ? -30 * S : W + 30 * S, rnd(.05f, .97f) * H); }
            f.phase += 0; float flip = std::cos(now * 2.6f * f.v + f.phase); placeM(f.s, about(12 * S, 12 * S, f.x, f.y, now * f.sway + f.phase, 1, std::fabs(flip) < .15f ? .15f : flip)); continue;
        } else {
            float step = f.v * dt; f.y += step; f.x += slant * dt; bool land = false;
            if (Umbrella *u = canopyAt(f.x, f.y, step)) { land = true; if (u->owner) u->owner->rained = max(u->owner->rained, f.kind == F_SHOWER ? 2.5f : .5f); if (rnd() < .3f) burst(f.x, f.y - 2 * S, 0, 0, 1, 90, 2 * S, B_WATER, true); }
            else for (Body *b : bodies) if (b->slump < 0 && std::fabs(f.x - b->x) < b->R(b->n - 1) && f.y > b->top() && f.y - step < b->y) { b->rained = max(b->rained, f.kind == F_SHOWER ? 2.5f : .5f); land = true; break; }
            if (!land && f.y >= H - PH && f.y >= surfaceY(clampf(f.x, 0, W))) {
                land = true; float x = clampf(f.x, 0, W - 1.f), y = surfaceY(x); soak(x, 8 * S); if (f.kind == F_SHOWER) flow(12 * S * S);
                if (liquid()) ripple(x, -1.5f * S * (.5f + f.z), 9 * S);
                if (rnd() < .42f) burst(x, y, 0, 0, 1, 105, 1, B_WATER, true);
            }
            if (land) {
                if (over || f.kind == F_SHOWER) setFall(f, F_OFF, 0, 0);
                else { float drift = slant / f.v * H; setFall(f, F_DROP, rnd() * (W + std::fabs(drift)) - max(0.f, drift), -rnd(20, 90) * S); }
                continue;
            }
        }
        place(f.s, f.x - half, f.y - half);
    }
    static float idle = 0; idle = active[F_OFF] == int(falls.size()) ? idle + dt : 0;                                                          // 不下东西的天气不占内存
    if (idle > 6 && !falls.empty()) { for (Fall &f : falls) freeSprite(f.s); falls.clear(); active[F_OFF] = 0; }
}

// ───────────────────────── 太阳和月亮 ─────────────────────────
static Sprite *sunS[4], *moonS[3]; static float orbX = -1, orbY = -1; static bool orbHeld = false;
static float moonY = 0; static Veil orbVeil;

static void drawSun() {
    Canvas &c = scratch; c.reset(96, 96); c.glow(48, 48, 48, {255, 206, 128}, .62f, .30f, 2.3f); sunS[0] = newSprite(L_SKY, bake(c), true);
    c.reset(128, 128);                                      // 光芒
    for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) {
        float dx = x - 63.5f, dy = y - 63.5f, r = len(dx, dy) / 64, a = std::atan2(dy, dx), k = .5f + .3f * std::cos(a * 9) + .2f * std::cos(a * 14 + 1.3f);
        if (r < 1) c.add(x, y, {255, 224, 160}, .34f * k * k * smooth(.12f, .3f, r) * std::pow(1 - r, 1.5f), .25f);
    }
    sunS[1] = newSprite(L_SKY, bake(c), true);
    c.reset(220, 220);                                      // 日晕：里红外蓝的一圈
    for (int y = 0; y < 220; y++) for (int x = 0; x < 220; x++) {
        float r = len(x - 109.5f, y - 109.5f), t = (r - 96) / 7; if (t < -.6f || t > 1.8f) continue;
        Color k = t < .5f ? mix({255, 150, 110}, {255, 236, 204}, clampf(t * 2, 0, 1)) : mix({255, 236, 204}, {130, 190, 255}, clampf(t - .5f, 0, 1));
        c.add(x, y, k, .17f * smooth(-.6f, .2f, t) * smooth(1.8f, .3f, t), .30f);
    }
    sunS[2] = newSprite(L_SKY, bake(c), true);
    int sz = int(84 * S); c.reset(sz, sz); float m = sz / 2.f, R = 31 * S; c.glow(m, m, 41 * S, {255, 214, 130}, .9f, .8f, 1.2f);
    c.fill(m - R, m - R, m + R, m + R, 1, [&](float x, float y) { return len(x - m, y - m) - R; }, [&](int x, int y) { return mix({255, 249, 226}, {255, 200, 98}, smooth(.1f, 1.25f, len(x - m + 6 * S, y - m + 7 * S) / R)); });
    sunS[3] = newSprite(L_SKY, bake(c), true);
}
static void drawMoon() {
    Canvas &c = scratch; c.reset(96, 96); c.glow(48, 48, 48, {178, 196, 240}, .42f, .32f, 2.2f); moonS[0] = newSprite(L_SKY, bake(c), true);
    c.reset(200, 200);                                      // 月晕
    for (int y = 0; y < 200; y++) for (int x = 0; x < 200; x++) { float t = (len(x - 99.5f, y - 99.5f) - 84) / 9; if (t > -1 && t < 1) c.add(x, y, mix({232, 216, 196}, {170, 198, 246}, t * .5f + .5f), .12f * (1 - t * t) * (1 - t * t), .3f); }
    moonS[1] = newSprite(L_SKY, bake(c), true);
    int sz = int(74 * S); c.reset(sz, sz); float m = sz / 2.f, R = 29 * S; c.glow(m, m, 37 * S, {214, 224, 250}, .5f, .6f, 1.2f);
    static const float crater[5][3] = {{-9, -8, 7}, {8, 5, 8.5f}, {-5, 13, 4.5f}, {13, -12, 4}, {-17, 5, 3.6f}};
    c.fill(m - R, m - R, m + R, m + R, 1, [&](float x, float y) { return len(x - m, y - m) - R; }, [&](int x, int y) {
        float dx = (x + .5f - m) / S, dy = (y + .5f - m) / S, t = .55f * smooth(.5f, 1.1f, (dx * .7f + dy * .6f) / 29); for (auto &k : crater) t = max(t, .5f * (1 - smooth(k[2] - 1.5f, k[2] + .8f, len(dx - k[0], dy - k[1]))));
        return mix({246, 243, 232}, {188, 192, 206}, t);
    });
    moonS[2] = newSprite(L_SKY, bake(c), true);
}
static bool orbAt(float x, float y) { return (env.sun > .5f && len(x - sunX, y - sunY) < 34 * S) || (env.night > .5f && len(x - sunX, y - moonY) < 32 * S); }

static void tickOrbs(float dt) {
    static int beat = 0; static float steam = 0; beat++;
    if (orbX < 0) { orbX = W * .80f; orbY = H * .19f; }
    if (orbHeld) {
        float ox = orbX, k = 1 - std::exp(-11 * dt); orbX = clampf(orbX + (curX - orbX) * k, 34 * S, W - 34 * S); orbY = clampf(orbY + (curY - orbY) * k, 36 * S, H - 62 * S);
        if (env.night > .5f) ripple(orbX, clampf((orbX - ox) * .05f, -1.5f * S, 1.5f * S) + .25f * S, 90 * S);                                  // 月亮会牵着积水走
    }
    sunX = orbX; float up = smooth(0, 1, env.sun), down = smooth(0, 1, env.night); sunY = orbY + (1 - up) * 190 * S; moonY = orbY - (1 - down) * 150 * S;
    float veil = env.sun > .01f || env.night > .01f ? orbVeil.step(sunX, env.night > env.sun ? moonY : sunY, orbAt(curX, curY), dt) : 1;
    if (env.sun > .01f) {
        if (!sunS[0]) drawSun();
        float close = clampf(1 - (H - sunY) / (H * .95f), 0, 1);
        placeM(sunS[0], about(48, 48, sunX, sunY, 0, (5.2f + 1.5f * close) * S, (5.2f + 1.5f * close) * S)); if (beat % 3 == 0 || orbHeld || up < 1 || !sunS[1]->matrix) placeM(sunS[1], about(64, 64, sunX, sunY, now * .05f, 2.5f * S, 2.5f * S));
        placeM(sunS[2], about(110, 110, sunX, sunY, 0, 1.95f * S, 1.95f * S)); place(sunS[3], sunX - sunS[3]->tex->w / 2.f, sunY - sunS[3]->tex->h / 2.f); for (Sprite *s : sunS) fade(s, up * veil);
        steam -= dt; if (steam <= 0) {                      // 晒到的水和雪冒热气
            steam = .22f; float x = clampf(sunX + rnd(-1, 1) * 260 * S, 0, W - 1.f), h = sunAt(x);
            if (rnd() < h && ((liquid() && level > 1.5f * S) || depth(x) > 2 * S)) emit(B_STEAM, int(rnd() * 3.9f), x, surfaceY(x) - 4 * S, rnd(-10, 10) * S, rnd(-34, -16) * S, rnd(1.8f, 3));
        }
    } else for (Sprite *&s : sunS) freeSprite(s);
    if (env.night > .01f) {
        if (!moonS[0]) drawMoon();
        placeM(moonS[0], about(48, 48, sunX, moonY, 0, 4.2f * S, 4.2f * S)); placeM(moonS[1], about(100, 100, sunX, moonY, 0, 1.75f * S, 1.75f * S)); place(moonS[2], sunX - moonS[2]->tex->w / 2.f, moonY - moonS[2]->tex->h / 2.f); for (Sprite *s : moonS) fade(s, down * veil);
    } else for (Sprite *&s : moonS) freeSprite(s);
}

// ───────────────────────── 星星：划过连成星座，连成一圈下流星雨 ─────────────────────────
struct Star { Sprite *s; float x, y, phase, speed, lit; int z; }; struct Link { Sprite *s; int a, b; float age, life; bool gold; Veil veil{}; }; struct Meteor { Sprite *s; float x, y, vx, vy, age, life; };
static vector<Star> stars; static vector<Link> links; static vector<Meteor> meteors; static vector<int> path; static Tex *starTex[4], *meteorTex; static float pathAge = 0, meteorWait = 20; static int shower = 0, loops = 0;

static void touchStar(int i) {
    int last = path.empty() ? -1 : path.back(); if (i == last) { pathAge = 0; return; }
    stars[i].lit = 1;
    if (last < 0 || pathAge > 5 || len(stars[i].x - stars[last].x, stars[i].y - stars[last].y) > 520 * S) { path.assign(1, i); pathAge = 0; return; }
    pathAge = 0; auto same = [](const Link &l, int a, int b) { return (l.a == a && l.b == b) || (l.a == b && l.b == a); };
    bool dup = false; for (Link &l : links) if (same(l, last, i)) { l.age = min(l.age, .3f); dup = true; }
    if (!dup && links.size() < 60) links.push_back({newThread(L_SKY, {186, 202, 246}, .8f), last, i, 0, 14, false});
    auto it = std::find(path.begin(), path.end(), i);
    if (it != path.end() && path.end() - it >= 3) {         // 连成一圈了
        size_t from = it - path.begin(); path.push_back(i); loops++; shower = 14; meteorWait = .5f;
        for (size_t k = from; k + 1 < path.size(); k++) { stars[path[k]].lit = 1.6f; for (Link &l : links) if (same(l, path[k], path[k + 1])) { Sprite *g = newThread(L_SKY, {255, 222, 150}, .95f); freeSprite(l.s); l.s = g; l.gold = true; l.age = .2f; l.life = 22; } }
        path.assign(1, i);
    } else { path.push_back(i); if (path.size() > 40) path.erase(path.begin()); }
}
static bool tickStars(float dt) {
    static int beat = 0; beat++; wonder = max(0.f, wonder - dt);
    if (env.night < .02f) {
        if (stars.empty()) return false;
        for (Star &s : stars) freeSprite(s.s); for (Link &l : links) freeSprite(l.s); for (Meteor &m : meteors) freeSprite(m.s); stars.clear(); links.clear(); meteors.clear(); path.clear(); shower = 0;
        for (Tex *&t : starTex) { freeTex(t); t = nullptr; } freeTex(meteorTex); meteorTex = nullptr; return false;
    }
    if (stars.empty()) {
        for (int i = 0; i < 4; i++) { int sz = int((i == 3 ? 30 : 13) * S); Canvas &c = scratch; c.reset(sz, sz); float m = sz / 2.f; if (i == 3) { c.glow(m, m, m, {255, 228, 168}, .7f, .3f, 2.2f); c.dot(m, m, 2 * S, {255, 250, 232}); } else { c.glow(m, m, m, {200, 212, 250}, .45f, .3f, 2); c.dot(m, m, (.7f + i * .4f) * S, {232, 238, 255}); } starTex[i] = bake(c); }
        int cols = max(3, int(W / (190 * S))), rows = max(2, int(H * .52f / (170 * S)));
        for (int r = 0; r < rows; r++) for (int k = 0; k < cols; k++) {
            Star s{}; s.x = (k + rnd(.18f, .82f)) * W / cols; s.y = H * .05f + (r + rnd(.15f, .85f)) * H * .52f / rows; if (len(s.x - orbX, s.y - orbY) < 95 * S) continue;
            s.phase = rnd() * 6.28f; s.speed = rnd(.7f, 2.2f); s.z = min(2, int(rnd() * rnd() * 3.6f)); s.s = newSprite(L_SKY, starTex[s.z]); fade(s.s, 0); place(s.s, s.x - 6.5f * S, s.y - 6.5f * S); stars.push_back(s);
        }
    }
    // 鼠标这一帧经过了哪些星星，按先后顺序
    float dx = curX - prevX, dy = curY - prevY, l2 = dx * dx + dy * dy; pathAge += dt;
    if (env.night > .6f && l2 > S * S && l2 < W * W * .25f) {
        vector<std::pair<float, int>> hits;
        for (size_t i = 0; i < stars.size(); i++) { float t = clampf(((stars[i].x - prevX) * dx + (stars[i].y - prevY) * dy) / l2, 0, 1); if (len(stars[i].x - prevX - dx * t, stars[i].y - prevY - dy * t) < 20 * S) hits.push_back({t, int(i)}); }
        std::sort(hits.begin(), hits.end()); for (auto &h : hits) touchStar(h.second);
    }
    for (size_t i = beat % 3; i < stars.size(); i += 3) {
        Star &s = stars[i]; bool was = s.s->tex == starTex[3]; s.lit = max(0.f, s.lit - dt * 3 / 14);
        if ((s.lit > 0) != was) { setTex(s.s, starTex[s.lit > 0 ? 3 : s.z]); float h = (s.lit > 0 ? 15 : 6.5f) * S; place(s.s, s.x - h, s.y - h); }
        fade(s.s, env.night * (s.lit > 0 ? min(1.f, .35f + s.lit) : .52f + .16f * s.z + .24f * std::sin(now * s.speed + s.phase)));
    }
    for (size_t i = 0; i < links.size();) {
        Link &l = links[i]; l.age += dt; if (l.age > l.life) { freeSprite(l.s); links.erase(links.begin() + i); continue; }
        Star &a = stars[l.a], &b = stars[l.b]; float g = min(1.f, l.age * 5); stretch(l.s, a.x, a.y, mixf(a.x, b.x, g), mixf(a.y, b.y, g), (l.gold ? 2.1f : 1.4f) * S); fade(l.s, env.night * clampf((l.life - l.age) / 3, 0, 1) * (l.gold ? .95f : .7f) * l.veil.step((a.x + b.x) / 2, (a.y + b.y) / 2, false, dt)); i++;
    }
    meteorWait -= dt;
    if (meteorWait <= 0 && env.night > .9f) {
        meteorWait = shower > 0 ? rnd(.12f, .42f) : rnd(30, 60); if (shower > 0) shower--;
        if (!meteorTex) { Canvas &c = scratch; int w = int(170 * S), h = int(10 * S); c.reset(w, h); for (int x = 0; x < w; x++) for (int y = 0; y < h; y++) { float u = (x + .5f) / w, v = std::fabs(y + .5f - h / 2.f) / (h / 2.f); c.add(x, y, mix({150, 180, 255}, {255, 252, 240}, u), std::pow(u, 2.2f) * clampf(1.15f - v / (.25f + .55f * u), 0, 1) * smooth(1, .97f, u), .45f); } meteorTex = bake(c); }
        float v = rnd(820, 1250) * S, a = rnd(.40f, .56f), x = rnd(.25f, 1.12f) * W, y = rnd(-.04f, .24f) * H; meteors.push_back({newSprite(L_SKY, meteorTex), x, y, -v * std::cos(a), v * std::sin(a), 0, rnd(.7f, 1.2f)}); wonder = 1.6f; wonderX = x - 300 * S; wonderY = y;
    }
    for (size_t i = 0; i < meteors.size();) {
        Meteor &m = meteors[i]; m.age += dt; m.x += m.vx * dt; m.y += m.vy * dt; if (m.age > m.life) { freeSprite(m.s); meteors.erase(meteors.begin() + i); continue; }
        placeM(m.s, about(168 * S, 5 * S, m.x, m.y, std::atan2(m.vy, m.vx))); fade(m.s, min(1.f, m.age * 6) * min(1.f, (m.life - m.age) * 3)); i++;
    }
    return !meteors.empty();
}

// ───────────────────────── 云和闪电 ─────────────────────────
struct Cloud { Sprite *s; float x, y, home, mass, size, dark, flash, squeeze, charge, drawn, phase, drip; bool held; Veil veil; };
struct Bolt { Sprite *s; float age; };
static vector<Cloud *> clouds; static vector<Bolt> bolts; static float cloudWait = 0;

static void drawCloud(Cloud *c) {                           // 半分辨率画，再放大一倍：云本来就软
    static const float blob[8][3] = {{-72, 15, 30}, {-42, -8, 39}, {0, -24, 47}, {42, -9, 40}, {76, 15, 29}, {-20, 16, 40}, {28, 18, 38}, {-4, 2, 44}};
    Canvas &v = scratch; v.reset(124, 72); c->drawn = c->dark + c->flash * 3; float lift = std::sin(c->phase) * 6;
    for (int y = 0; y < 72; y++) for (int x = 0; x < 124; x++) {
        float px = (x + .5f - 62) * 2, py = (y + .5f - 40) * 2, sum = 0;
        for (int i = 0; i < 8; i++) { float dx = px - blob[i][0], dy = py - blob[i][1] - (i & 1 ? lift : -lift) * .6f, r = blob[i][2], k = 1 - (dx * dx + dy * dy) / (r * r); if (k > 0) sum += k * k; }
        float a = smooth(.03f, .36f, sum); if (a <= 0) continue;
        float t = clampf((py + 58) / 104 - sum * .06f, 0, 1); Color w = mix({250, 251, 253}, {182, 192, 206}, t), d = mix({128, 134, 148}, {56, 61, 76}, t);
        Color k = mix(w, d, c->dark); if (c->flash > 0) k = mix(k, {240, 236, 255}, c->flash * clampf(1.15f - len(px, py * 1.4f) / 95, 0, 1)); v.put(x, y, k, a * mixf(.80f, .90f, c->dark));
    }
    if (!c->s) { c->s = newSprite(L_FAR, newTex(124, 72), true); fade(c->s, 0); }
    upload(c->s->tex, v);
}
static void newCloud(float x, float y, float mass, float dark) { Cloud *c = new Cloud{}; c->x = x; c->y = c->home = y; c->mass = mass; c->size = std::sqrt(mass); c->dark = dark; c->charge = 1; c->phase = rnd() * 6; c->drawn = -9; clouds.push_back(c); drawCloud(c); }
static Cloud *cloudAt(float x, float y) { if (env.clouds > .5f) for (int i = int(clouds.size()) - 1; i >= 0; i--) { Cloud *c = clouds[i]; if (len((x - c->x) / (88 * S * c->size), (y - c->y) / (42 * S * c->size)) < 1) return c; } return nullptr; }

static void drawBolt(float x0, float y0, float x1, float y1) {      // 折线加两根分叉，同样半分辨率
    float l = min(x0, x1) - 90 * S, r = max(x0, x1) + 90 * S; int w = int((r - l) / 2) + 1, h = int((y1 - y0) / 2) + 8; if (h < 16) h = 16;
    Canvas &c = scratch; c.reset(w, h);
    auto run = [&](float ax, float ay, float bx, float by, int n, float thick, float bend) {
        float px = ax, py = ay, mx = 0, my = 0;
        for (int i = 1; i <= n; i++) { float t = i / float(n), nx = mixf(ax, bx, t) + (i < n ? rnd(-bend, bend) : 0), ny = mixf(ay, by, t); c.line(px, py, nx, ny, thick * 3.6f, thick * 3.6f, {150, 170, 255}, .20f); c.line(px, py, nx, ny, thick, thick, {250, 250, 255}, .98f); px = nx; py = ny; if (i == n / 2) { mx = nx; my = ny; } }
        return std::make_pair(mx, my);
    };
    float ax = (x0 - l) / 2, bx = (x1 - l) / 2, by = h - 5.f; auto mid = run(ax, 2, bx, by, 12, 1.15f * S * .8f, 13 * S);
    for (int k = -1; k <= 1; k += 2) run(mid.first, mid.second, clampf(mid.first + k * rnd(18, 38) * S, 4, w - 4.f), min(by, mid.second + rnd(.16f, .3f) * h), 5, .55f * S, 6 * S);
    Sprite *s = newSprite(L_GLOW, bake(c), true); placeM(s, about(0, 0, l, y0, 0, 2, 2)); bolts.push_back({s, 0});
}
static void strike(Cloud *c) {                              // 劈向云底下最高的东西
    if (c->charge < 1) return;
    c->charge = 0; c->flash = 1; const float reach = 190 * S; float tx = clampf(c->x + rnd(-50, 50) * S, 10 * S, W - 10 * S), ty = surfaceY(tx); Body *body = nullptr; Umbrella *umb = nullptr; Boat *boat = nullptr; Plant *plant = nullptr; bool onKite = false;
    auto best = [&](float x, float y) { if (std::fabs(x - c->x) > reach || y >= ty) return false; tx = x; ty = y; body = nullptr; umb = nullptr; boat = nullptr; plant = nullptr; onKite = false; return true; };
    for (Plant &p : plants) if (p.s && p.grow > .35f && best(p.x, floorY() - 44 * S * p.grow * p.size)) plant = &p;
    for (Boat *b : boats) if (best(b->x, b->y - 18 * S)) boat = b;
    for (Body *b : bodies) if (b->slump < 0 && !b->gone() && best(b->x, b->top())) body = b;
    for (Umbrella *u : umbrellas) if (!shut(u)) { float x, y; u->at(0, -70, x, y); if (best(x, y)) umb = u; }
    if (kite.s && !kite.lost && kite.y > c->y && best(kite.x, kite.y)) onKite = true;
    drawBolt(c->x, c->y + 30 * S * c->size, tx, max(ty, c->y + 60 * S)); puff(B_SMOKE, tx, ty, 8 * S, 3, 1.4f);
    auto shock = [&](Body *b) { b->singe = 1; b->hopV = 330 * S; b->m = max(GONE + .05f, b->m - .05f); b->redraw = true; b->clock = 0; puff(B_SMOKE, b->x, b->top(), 12 * S, 5, 1.8f); };
    if (umb) { Body *o = umb->st == Umbrella::HELD ? umb->owner : nullptr; toss(umb, rnd(-160, 160) * S, -420 * S); if (o) shock(o); }           // 伞被劈翻飞走，雪人也被电黑
    else if (body) { if (body->n >= 2) shock(body); else collapse(body); }
    else if (boat) { boat->air = true; boat->vy = -430 * S; boat->vx += rnd(-160, 160) * S; }
    else if (plant) { plant->grow = .12f; plant->bare = false; burst(tx, ty + 10 * S, 0, 0, 4, 120, 10 * S, B_PETAL); }
    else if (onKite) { kite.lost = true; kite.held = false; kite.t = 0; }
    else if (!liquid()) { burst(tx, ty, 0, 0, 12, 260, 14 * S); for (int i = max(0, int((tx - 16 * S) / STEP)); i <= min(int(snow.size()) - 1, int((tx + 16 * S) / STEP)); i++) { flow(snow[i] * .8f * STEP); snow[i] *= .2f; } }
    if (liquid()) {                                         // 劈在水边：掀起大浪，船都跳起来
        ripple(tx, 10 * S, 26 * S); burst(tx, waterY(tx), 0, -90 * S, 12, 330, 30 * S, B_WATER);
        for (Boat *b : boats) { float d = std::fabs(b->x - tx); if (b != boat && !b->held && d < 330 * S) { b->air = true; b->vy = -(330 - d / S) * .95f * S; b->vx += (b->x < tx ? -1 : 1) * 120 * S; } }
    }
    if (scene == CLOUD) c->mass = max(.9f, c->mass - .25f);
}
static bool tickClouds(float dt) {
    bool here = PRESET[scene].clouds > 0, busy = false; float blow = env.wind > .5f ? windNow * 420 * S : 0;
    if (here) {
        size_t want = scene == STORM ? 3 : 4; cloudWait -= dt;
        if (clouds.empty()) { for (size_t i = 0; i < want; i++) newCloud((i + rnd(.3f, .7f)) * W / want, rnd(.10f, .19f) * H, scene == STORM ? (i == 1 ? 2.3f : 1.5f) : rnd(.8f, 1.3f), scene == STORM); cloudWait = 14; }
        else if (clouds.size() < want && cloudWait <= 0 && scene == CLOUD) { newCloud(windNow > 0 ? -150 * S : W + 150 * S, rnd(.10f, .19f) * H, .8f, 0); cloudWait = 14; }
        if (clouds.size() >= want) cloudWait = 14;
    } else if (env.clouds < .02f) { while (!clouds.empty()) { freeSprite(clouds.back()->s); delete clouds.back(); clouds.pop_back(); } }
    for (size_t i = 0; i < clouds.size(); i++) {
        Cloud *c = clouds[i]; float heavy = scene == STORM ? 1 : clampf((c->mass - 1.5f) / .5f, 0, 1);
        c->dark = toward(c->dark, here ? heavy : c->dark, dt * .7f); c->charge = min(1.f, c->charge + dt * 1.1f); c->flash = max(0.f, c->flash - dt * 2.6f); c->size = damp(c->size, std::sqrt(c->mass), 4, dt);
        if (c->held) { float k = 1 - std::exp(-9 * dt); c->x += (curX - c->x) * k; c->y = c->home = clampf(c->y + (curY - c->y) * k, 60 * S, H - 170 * S); busy = true; }
        else { c->x += ((scene == STORM ? 5 : 11 + 4 * std::sin(c->phase)) * (windSide < 0 ? -1 : 1) * S + blow) * dt; c->y = c->home + std::sin(now * .35f + c->phase) * 5 * S; if (here) { if (c->x > W + 170 * S) c->x = -160 * S; else if (c->x < -170 * S) c->x = W + 160 * S; } }
        bool wring = c->held && c->mass > .45f; c->squeeze = damp(c->squeeze, c->held ? 1.f : 0.f, 9, dt);
        float rate = wring ? 75 * min(1.6f, c->mass) : c->dark > .8f && scene == CLOUD ? 16 : 0;                                              // 按住就挤出雨来，合成的雷云自己也会下
        for (c->drip += rate * dt; c->drip >= 1; c->drip--) addFall(snowMean > 2.5f * S || env.snow > .3f ? F_PUFF : F_SHOWER, c->x + rnd(-68, 68) * S * c->size, c->y + rnd(18, 40) * S * c->size);
        if (wring && scene == CLOUD) c->mass -= dt * .10f; else if (scene == CLOUD && c->mass < .9f) c->mass += dt * .03f; else if (scene == CLOUD && c->dark > .8f) c->mass -= dt * .012f;
        if (scene == STORM && c->flash <= 0 && rnd() < dt * .05f) c->flash = .45f;                                                            // 云里闷闷地亮一下
        if (std::fabs(c->dark + c->flash * 3 - c->drawn) > .09f || (c->flash == 0 && c->drawn > c->dark + .02f)) drawCloud(c);
        float q = 2 * S * c->size; placeM(c->s, about(62, 40, c->x, c->y, 0, q * (1 + .10f * c->squeeze), q * (1 - .17f * c->squeeze))); fade(c->s, env.clouds * c->veil.step(c->x, c->y, cloudAt(curX, curY) == c, dt));
    }
    for (size_t i = 0; i < bolts.size();) { Bolt &b = bolts[i]; b.age += dt; if (b.age > .42f) { freeSprite(b.s); bolts.erase(bolts.begin() + i); continue; } fade(b.s, b.age < .09f ? 1 : b.age < .15f ? .35f : b.age < .22f ? .9f : (.42f - b.age) / .2f * .8f); i++; }
    return busy || !bolts.empty();
}
static void mergeCloud(Cloud *c) {                          // 两朵云碰到一起就合成一朵
    for (size_t i = 0; i < clouds.size(); i++) {
        Cloud *o = clouds[i]; if (o == c || len(o->x - c->x, (o->y - c->y) * 1.6f) > 105 * S * (o->size + c->size) / 2) continue;
        c->x = (c->x * c->mass + o->x * o->mass) / (c->mass + o->mass); c->mass = min(3.2f, c->mass + o->mass); freeSprite(o->s); delete o; clouds.erase(clouds.begin() + i); return;
    }
}

// ───────────────────────── 彩虹：雨后出太阳 ─────────────────────────
static Sprite *bow; static float humid = 0;
static void tickRainbow(float dt) {
    humid = env.rain > .4f ? min(1.f, humid + dt / 3) : max(0.f, humid - dt / (env.sun > .5f ? 42 : 150)); float show = env.sun * smooth(.02f, .4f, humid);
    if (show <= 0) { freeSprite(bow); return; }
    if (!bow) {
        static const Color col[7] = {{236, 92, 84}, {244, 150, 80}, {250, 216, 110}, {130, 200, 120}, {96, 170, 226}, {104, 120, 214}, {160, 110, 200}};
        Canvas &c = scratch; c.reset(156, 80);
        for (int y = 0; y < 80; y++) for (int x = 0; x < 156; x++) { float r = len(x - 77.5f, y - 79.f), t = (76 - r) / 13; if (t <= 0 || t >= 1) continue; float u = t * 6; int k = min(5, int(u)); c.put(x, y, mix(col[k], col[k + 1], u - k), .34f * smooth(0, .18f, t) * smooth(1, .8f, t) * smooth(79, 58, float(y))); }
        bow = newSprite(L_SKY, bake(c), true); fade(bow, 0);
    }
    float k = min(7.4f * S, H * .72f / 80), cx = clampf(W - sunX, W * .28f, W * .72f); placeM(bow, about(78, 80, cx, H, 0, k, k)); fade(bow, show);
}

// ───────────────────────── 雾 ─────────────────────────
static Sprite *fogS; static Veil fogVeil; static int FW = 0; static const int FH = 16; static const float FCELL = 18; static vector<float> hole;
static float fogClear(float x) { if (hole.empty() || env.fog < .02f) return 1; float u = clampf(x / (FCELL * S), 0, FW - 1.f); return hole[(FH - 3) * FW + int(u)]; }
static void wipeFog(float x, float y, float r, float k) {
    float s = FCELL * S, top = H - FH * s; int a = max(0, int((x - r) / s)), b = min(FW - 1, int((x + r) / s) + 1), c = max(0, int((y - r - top) / s)), d = min(FH - 1, int((y + r - top) / s) + 1);
    for (int j = c; j <= d; j++) for (int i = a; i <= b; i++) { float q = len((i + .5f) * s - x, top + (j + .5f) * s - y) / r; if (q < 1) hole[j * FW + i] = max(hole[j * FW + i], k * smooth(1, .3f, q)); }
}
static float haze(float x, float y) {                       // 平滑的随机起伏
    float i = std::floor(x), j = std::floor(y), u = smooth(0, 1, x - i), v = smooth(0, 1, y - j);
    auto h = [](float a, float b) { uint32_t k = uint32_t(int(a)) * 374761393u + uint32_t(int(b)) * 668265263u; k = (k ^ k >> 13) * 1274126177u; return float((k ^ k >> 16) & 1023) / 1023; };
    return mixf(mixf(h(i, j), h(i + 1, j), u), mixf(h(i, j + 1), h(i + 1, j + 1), u), v);
}
static void tickFog(float dt) {
    static float clock = 0;
    if (env.fog < .01f) { if (fogS) { freeSprite(fogS); hole.clear(); } return; }
    if (!fogS) { FW = int(W / (FCELL * S)) + 2; hole.assign(size_t(FW) * FH, 0); fogS = newSprite(L_FOG, newTex(FW, FH), true); clock = 1; }
    for (float &h : hole) h = max(0.f, h - dt / 13);
    float dist = len(curX - prevX, curY - prevY); if (dist > 1.5f * S && dist < W * .5f) for (int i = 0, n = int(dist / (24 * S)) + 1; i < n; i++) { float t = (i + 1.f) / n; wipeFog(mixf(prevX, curX, t), mixf(prevY, curY, t), 96 * S, 1); }
    for (Body *b : bodies) if (b->lamp) wipeFog(b->x - 10 * S, b->cy(0) - 10 * S, 120 * S, .72f);
    fade(fogS, fogVeil.step(W * .5f, H - 150 * S, false, dt, .5f));
    clock += dt; if (clock < .075f) return;
    clock = 0; Canvas &c = scratch; c.reset(FW, FH);
    for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) {
        float v = (y + .5f) / FH, n = .62f * haze(x * .085f + now * .10f, y * .17f + now * .02f) + .38f * haze(x * .19f - now * .07f + 50, y * .33f - now * .03f + 9);      // 横着拉长，两层朝相反方向慢慢流
        c.put(x, y, mix({196, 205, 214}, {226, 231, 236}, n), env.fog * smooth(0, .3f, v) * smooth(0, .8f, v + (n - .5f) * .55f) * (.27f + .30f * n) * (1 - .97f * hole[y * FW + x]));
    }
    upload(fogS->tex, c); placeM(fogS, about(0, FH, 0, H, 0, FCELL * S, FCELL * S));
}
