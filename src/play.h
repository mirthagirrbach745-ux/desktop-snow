// 鼠标操作和每一帧的推进。
#pragma once
#include "sky.h"

enum Grab { G_NONE, G_UMBRELLA, G_KITE, G_BOAT, G_CLOUD, G_ORB };
static Grab grab = G_NONE; static void *grabbed; static float grabTime = 0, grabMove = 0;

static bool kiteAt(float x, float y) { return kite.s && !kite.lost && env.wind > .5f && len(x - kite.x, y - kite.y) < 30 * S; }
static bool holding() { return held || grab != G_NONE; }
// 0：点击穿透；1：地上的东西，马上能点；2：雨伞，鼠标停一下才能点；3：天上的东西，还要看底下是不是桌面
static int touch(float x, float y) {
    if (bodyAt(x, y) || boatAt(x, y) || overSnow(x, y) || overWater(x, y)) return 1;
    return umbrellaAt(x, y) ? 2 : kiteAt(x, y) || cloudAt(x, y) || orbAt(x, y) ? 3 : 0;
}

static void press(float x, float y) {
    curX = prevX = x; curY = prevY = y; grabTime = grabMove = 0; if (holding()) return;
    if (Umbrella *u = umbrellaAt(x, y)) {                   // 把伞拿走
        if (u->owner && u->st == Umbrella::HELD) u->t = 0;
        u->st = Umbrella::DRAG; grab = G_UMBRELLA; grabbed = u; return;
    }
    if (Boat *b = boatAt(x, y)) { b->held = true; b->air = false; grab = G_BOAT; grabbed = b; return; }
    if (Body *b = bodyAt(x, y)) { if (b->n >= 2) collapse(b); else pickUp(b); return; }                    // 点一下雪人就散了
    if (overSnow(x, y)) { if (bodies.size() < 24) { Body *b = newBody(x, min(y + 7 * S, floorY()), 7 * S); pickUp(b); roll(b, x, true); } return; }
    if (overWater(x, y)) { launch(x, waterY(x) - 22 * S); return; }
    if (kiteAt(x, y)) { kite.held = true; grab = G_KITE; return; }
    if (Cloud *c = cloudAt(x, y)) { c->held = true; grab = G_CLOUD; grabbed = c; return; }
    if (orbAt(x, y)) { orbHeld = true; grab = G_ORB; }
}
static void release() {
    letGo(); Grab g = grab; grab = G_NONE;
    if (g == G_UMBRELLA) for (Umbrella *u : umbrellas) if (u == grabbed && u->st == Umbrella::DRAG) { u->st = Umbrella::FALL; u->vx = clampf(u->vx, -500 * S, 500 * S); u->vy = 0; tryCatch(u, 46 * S); break; }
    if (g == G_BOAT) for (Boat *b : boats) if (b == grabbed) { b->held = false; b->air = true; b->vx = clampf(b->vx, -900 * S, 900 * S); b->vy = clampf(b->vy, -900 * S, 900 * S); }
    if (g == G_KITE) kite.held = false;
    if (g == G_CLOUD) for (Cloud *c : clouds) if (c == grabbed) { c->held = false; if (grabTime < .3f && grabMove < 14 * S && c->dark > .6f) strike(c); else mergeCloud(c); break; }
    orbHeld = false;
}

// 不按键，鼠标划过也会把雪扫开、在水上推出波浪
static void sweep(float dt) {
    float dx = curX - prevX, dist = len(dx, curY - prevY); if (held || dist < 2 * S || dist > 900 * S) return;
    int n = max(1, int(dist / (4 * S))); float got = 0; bool wetHand = false;
    for (int k = 1; k <= n; k++) {
        float x = prevX + dx * k / n, y = prevY + (curY - prevY) * k / n; if (x < 0 || x >= W || y >= H) continue;
        if (liquid() && y > waterY(x) - 16 * S) wetHand = true;
        if (dist < 3 * S || y < groundY(x) - 3 * S || y > floorY() + 2) continue;
        for (int i = max(0, int((x - 9 * S) / STEP)); i <= min(int(snow.size()) - 1, int((x + 9 * S) / STEP)); i++) {
            float d = (i * STEP - x) / (9 * S), t = max(0.f, snow[i] - 1 * S) * .35f * max(0.f, 1 - d * d); snow[i] -= t; got += t * STEP;
        }
    }
    if (wetHand && std::fabs(dx) > 1.5f * S) {
        float side = dx < 0 ? -1.f : 1.f, amp = clampf(std::fabs(dx) * .14f, 0, 3.4f * S); ripple(curX + side * 12 * S, amp, 15 * S); ripple(curX - side * 14 * S, -amp * .8f, 15 * S);
        for (Boat *b : boats) if (!b->held && std::fabs(b->x - curX) < 80 * S) b->vx = clampf(b->vx + curVX * dt * 1.7f, -620 * S, 620 * S);
        if (std::fabs(curVX) > 900 * S && rnd() < .3f) burst(curX, waterY(curX), curVX * .12f, 0, 1, 150, 8 * S, B_WATER);
    }
    if (got > 0 && rnd() < got / (60 * S * S)) burst(curX, groundY(curX) - 2 * S, clampf(dx / dt * .3f, -260 * S, 260 * S), -70 * S, 1 + int(got / (150 * S * S)), 60, 10 * S);
}

static void setScene(Scene s) { if (s != scene && s == WIND) windDir = rnd() < .5f ? -1.f : 1.f; scene = s; }
static void addSnowman(float x) { Body *b = newBody(x, H, 17 * S); b->r[1] = 12.5f * S; b->seed[1] = rnd() * 6.28f; b->n = 2; b->age = 1; }
static void company() {                                     // 场上没有雪人，也没有等着长回来的，就来一个
    for (Body *b : bodies) if (b->n >= 2) return;
    float x = W * .17f; for (size_t i = 0; i < bodies.size() && x < W * .85f; i++) if (std::fabs(bodies[i]->x - x) < 60 * S) { x += 70 * S; i = size_t(-1); }
    addSnowman(x); bodies.back()->hopV = 230 * S; burst(x, floorY(), 0, -40 * S, 8, 170, 30 * S);
}
static void restart() {                                     // 清空，重新来一个雪人
    release(); while (!bodies.empty()) freeBody(bodies.back());
    while (!boats.empty()) freeBoat(0);
    while (!umbrellas.empty()) freeUmbrella(0);
    freeKite(); freeRabbit(); makeGarden(); level = ice = humid = 0; std::fill(wet.begin(), wet.end(), 0.f); addSnowman(W * .17f);
}

static void resizeScene(int w, int h) {
    bool wide = w != W || !pile; float kx = W ? float(w) / W : 1, dy = float(h - H); W = w; H = h;
    if (wide) {
        size_t n = W / STEP + 2, m = W / CELL + 3; makeGoal(); snow.assign(n, 0); drawn.assign(n, -1); wet.assign(n, 0); wave.assign(m, 0); waveV.assign(m, 0); waterDrawn.assign(m, -1);
        if (env.snow > .5f) for (size_t i = 0; i < n; i++) snow[i] = goal[i] * .4f;
        pileCv.reset(W, PH); waterCv.reset(W, WH); freeSprite(pile); freeSprite(waterS); pile = newSprite(L_PILE, newTex(W, PH), true); waterS = newSprite(-1, newTex(W, WH), true); iceDrawn = -1;
        for (Body *b : bodies) b->x = clampf(b->x * kx, b->R(0), W - b->R(0));
        for (Boat *b : boats) b->x *= kx;
        for (Cloud *c : clouds) c->x *= kx;
        for (Umbrella *u : umbrellas) u->x *= kx;
        if (orbX > 0) orbX *= kx;
        freeRabbit(); freeKite(); if (fogS) { freeSprite(fogS); hole.clear(); } makeGarden();
    }
    for (Body *b : bodies) b->y += dy;
    for (Umbrella *u : umbrellas) u->y += dy;
    place(waterS, 0, float(H - WH));
}
static void initArt() { BW = int(150 * S); BH = int(240 * S); PH = int(118 * S); WH = int(27 * S); initFlakes(); }

static int fastest = 8;                                     // 玩的时候每帧多少毫秒，按显示器刷新率定
// 推进一帧，返回下一帧该隔多少毫秒
static int tick(float dt, float time) {
    static float settleClock = 0, swipe = 0, waterClock = 0, pileClock = 0, fallClock = 0;
    now = time; float q = min(1.f, dt * 25); curVX += ((curX - prevX) / dt - curVX) * q; curVY += ((curY - prevY) / dt - curVY) * q; grabTime += dt; grabMove += len(curX - prevX, curY - prevY);
    stepEnv(dt); sweep(dt);
    if (scene == WIND && !holding() && std::fabs(curVX) > 3400 * S) { swipe += dt; if (swipe > .05f) windDir = curVX < 0 ? -1.f : 1.f; } else swipe = 0;       // 猛甩鼠标，风向就变
    fallClock += dt; if (fallClock > .025f) { tickFalls(fallClock); fallClock = 0; }                  // 雪花雨滴始终 30 帧左右，玩的时候也不多算
    bool busy = stepChunks(dt) | holding() | orbHeld;
    for (size_t i = 0; i < bodies.size();) { Body *b = bodies[i]; if (stepBody(b, dt)) i++; }
    for (size_t i = 0; i < bodies.size(); i++) {
        Body *b = bodies[i]; size_t n = bodies.size();
        if (b->slump < 0 && b->n == 1 && (b->held || b->air || b->vx != 0)) collide(b);
        if (bodies.size() != n) i = size_t(-1);             // 有物体合并了，重新查一遍
    }
    for (Body *b : bodies) {
        if (b->man()) {                                     // 脸朝着鼠标；伞丢了就看伞，有流星就看天
            float gx = curX, gy = curY; if (wonder > 0) { gx = wonderX; gy = wonderY; } else if (b->umb && b->umb->st != Umbrella::HELD && !shut(b->umb)) { gx = b->umb->x; gy = b->umb->y - 40 * S; }
            float dx = gx - b->x, dy = gy - b->cy(b->n - 1), l = std::sqrt(dx * dx + dy * dy + 3600 * S * S), k = min(1.f, dt * 7); if (b->eyes < .5f) { dx = 0; dy = l * .35f; }
            float nx = b->lookX + (dx / l - b->lookX) * k, ny = b->lookY + (dy / l - b->lookY) * k;
            if (std::fabs(dx / l - b->lookX) + std::fabs(dy / l - b->lookY) > .03f) { b->lookX = nx; b->lookY = ny; b->redraw = true; }
        }
        stepLamp(b); busy |= moving(b);
        b->drawWait -= dt; if (b->redraw && b->drawWait <= 0) { drawBody(b); b->drawWait = b->held || b->air || b->slump >= 0 || b->age < 1 ? .014f : .03f; }      // 位置每帧更新，样子不用
        place(b->s, b->x - BW / 2.f, b->y - b->hop - (BH - 3.f));
    }
    busy |= stepUmbrellas(dt); busy |= stepKite(dt); busy |= stepBoats(dt); busy |= stepRabbit(dt); stepPlants(dt); stepMoths(dt); stepFlies(dt);
    tickOrbs(dt); busy |= tickStars(dt); busy |= tickClouds(dt); tickRainbow(dt); tickFog(dt);
    settleClock += dt; if (settleClock >= (busy ? .016f : .25f)) { settle(min(settleClock, .3f)); settleClock = 0; }
    bool rough = stepWaves(dt); pileClock += dt; if (!busy || pileClock > .014f) { pileClock = 0; drawPile(busy); } waterClock += dt; if (waterClock > (busy ? .015f : .06f)) { waterClock = 0; drawWater(); }
    prevX = curX; prevY = curY;
    return busy ? fastest : active[F_FLAKE] || active[F_DROP] || active[F_LEAF] || rough || !chunks.empty() ? 33 : 45;
}

static void parseBodies(const std::string &s) {             // "x:r,r,r;x:r;"，尺寸按 100% 缩放存
    const char *p = s.c_str(); float x, r; int k;
    while (sscanf(p, "%f:%n", &x, &k) == 1) {
        p += k; Body *b = nullptr;
        while (sscanf(p, "%f%n", &r, &k) == 1) {
            p += k; r = clampf(r, 5, MAXR) * S;
            if (!b) b = newBody(clampf(x * S, r, W - r), float(H), r); else if (b->n < 3) { b->r[b->n] = r; b->seed[b->n] = rnd() * 6.28f; b->n++; }
            if (*p == ',') p++; else break;
        }
        if (b) b->age = 1;
        if (b && *p == '*' && sscanf(p, "*%f%n", &r, &k) == 1) { p += k; b->m = clampf(r, .1f, 1); }         // 还剩多少没化
        if (*p++ != ';' || bodies.size() >= 24) break;
    }
}
static std::string saveBodies() {
    std::string o; char t[48];
    for (Body *b : bodies) if (b->slump < 0) {
        snprintf(t, sizeof t, "%.0f:", b->x / S); o += t;
        for (int i = 0; i < b->n; i++) { snprintf(t, sizeof t, i ? ",%.1f" : "%.1f", (b->n > 1 ? b->r[i] : b->R(i)) / S); o += t; }
        if (b->n > 1 && b->m < 1) { snprintf(t, sizeof t, "*%.2f", b->m); o += t; }
        o += ';';
    }
    return o;
}

// 任务栏上的天气文字 → 场景；认不出来返回 -1
static int parseWeather(std::wstring t, bool night) {
    for (wchar_t &c : t) if (c >= 'A' && c <= 'Z') c += 32;
    auto has = [&](std::initializer_list<const wchar_t *> k) { for (auto s : k) if (t.find(s) != std::wstring::npos) return true; return false; };
    if (has({L"雷", L"thunder", L"storm"})) return STORM;
    if (has({L"雪", L"snow", L"sleet", L"flurr"})) return SNOW;
    if (has({L"雨", L"rain", L"shower", L"drizzle"})) return RAIN;
    if (has({L"雾", L"霾", L"沙", L"尘", L"烟", L"fog", L"haz", L"mist", L"smoke", L"dust"})) return FOG;
    if (has({L"风", L"wind", L"breez"})) return WIND;
    if (has({L"晴", L"sun", L"clear", L"fair"})) return night ? NIGHT : SUN;
    if (has({L"云", L"阴", L"cloud", L"overcast"})) return CLOUD;
    return -1;
}
static float rainPower(const std::wstring &t) { return t.find(L"暴雨") != std::wstring::npos ? 1.6f : t.find(L"大雨") != std::wstring::npos ? 1.35f : t.find(L"小雨") != std::wstring::npos || t.find(L"毛毛雨") != std::wstring::npos ? .6f : 1; }
