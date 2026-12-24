// 小颗粒、雪球和雪人。
#pragma once
#include "world.h"

// ───────────────────────── 小颗粒：雪块、水珠、烟、蒸汽、花瓣…… ─────────────────────────
enum Bit { B_SNOW, B_WATER, B_SMOKE, B_STEAM, B_PETAL, B_ZZZ, B_SPARK, B_KINDS };
struct Chunk { Sprite *s; float x, y, vx, vy, r, age, life; Bit kind; bool quiet; };
static vector<Chunk> chunks; static vector<Sprite *> spare;

static Tex *bitTex(Bit kind, int k) {
    static Tex *made[B_KINDS][4]; Tex *&t = made[kind][k]; if (t) return t;
    static const float size[B_KINDS] = {13, 9, 32, 46, 11, 17, 19};
    int sz = int(std::ceil(size[kind] * S)); Canvas &c = scratch; c.reset(sz, sz); float m = sz / 2.f;
    if (kind == B_SNOW) { float r = (1.2f + k * .7f) * S; c.line(m - r * .4f, m - r * .2f, m + r * .4f, m + r * .3f, r, r * .85f, SNOWC); }
    else if (kind == B_WATER) c.dot(m, m, (.9f + k * .4f) * S, WATERC, .85f);
    else if (kind == B_SMOKE) c.glow(m, m, (10 + k * 1.7f) * S, {104, 101, 99}, .75f, 1, 1.1f);
    else if (kind == B_STEAM) c.glow(m, m, (15 + k * 2.2f) * S, {238, 243, 246}, .34f, 1, 1.2f);
    else if (kind == B_PETAL) { static const Color p[4] = {{236, 142, 122}, {242, 180, 194}, {247, 240, 226}, {240, 200, 104}}; c.ellipse(m, m, 3.7f * S, 2.2f * S, p[k], 1, .5f); }
    else if (kind == B_ZZZ) {
        float q = (2.7f + k * .8f) * S, w = .85f * S; Color z{190, 202, 234};
        c.line(m - q, m - q, m + q, m - q, w, w, z); c.line(m + q, m - q, m - q, m + q, w, w, z); c.line(m - q, m + q, m + q, m + q, w, w, z);
    } else {
        c.glow(m, m, 8 * S, {255, 224, 150}, .5f, .3f, 2);
        float q = (4 + k * .8f) * S; Color g{255, 238, 196}; for (int i = 0; i < 4; i++) c.line(m, m, m + (i == 0 ? q : i == 1 ? -q : 0), m + (i == 2 ? q : i == 3 ? -q : 0), 1.1f * S, .3f * S, g);
    }
    return t = bake(c);
}
static void emit(Bit kind, int k, float x, float y, float vx, float vy, float life = 0, bool quiet = true) {
    if (chunks.size() >= 96) return;
    Tex *t = bitTex(kind, k); Sprite *s;
    if (spare.empty()) s = newSprite(L_FALL, t); else { s = spare.back(); spare.pop_back(); setTex(s, t); setLayer(s, L_FALL); }
    fade(s, life > 0 ? 0.f : 1.f); chunks.push_back({s, x, y, vx, vy, (1.2f + k * .7f) * S, 0, life, kind, quiet});
}
static void burst(float x, float y, float vx, float vy, int n, float power, float spreadX, Bit kind = B_SNOW, bool quiet = false) {
    while (n-- > 0) {
        float a = -3.1416f * (.1f + .8f * rnd()), p = power * (.35f + rnd() * .9f) * S;
        emit(kind, int(rnd() * 3.99f), x + (rnd() - .5f) * spreadX, y, vx + std::cos(a) * p, vy + std::sin(a) * p, 0, quiet);
    }
}
static void puff(Bit kind, float x, float y, float spread, int n, float life) {
    while (n-- > 0) emit(kind, int(rnd() * 3.99f), x + rnd(-spread, spread), y + rnd(-spread, spread) * .5f, rnd(-14, 14) * S, rnd(-46, -18) * S, life * rnd(.8f, 1.25f));
}
static void flow(float area) { level = min(level + area * .45f / W, 12 * S); }      // 化掉的雪变成水

static bool stepChunks(float dt) {                          // 返回 true：有玩家弄出来的碎屑，要高帧率
    bool loud = false;
    for (size_t i = 0; i < chunks.size();) {
        Chunk &c = chunks[i]; c.age += dt; bool falls = c.kind == B_SNOW || c.kind == B_WATER || c.kind == B_PETAL, done = false;
        if (c.kind == B_SNOW || c.kind == B_WATER) c.vy += 1000 * S * dt;
        else if (c.kind == B_PETAL) { c.vy = damp(c.vy, (40 + 26 * std::sin(c.age * 3 + c.r)) * S, 3, dt); c.vx = damp(c.vx, (windNow * 330 + std::cos(c.age * 3 + c.r) * 34) * S, 2, dt); }
        else if (c.kind == B_ZZZ) c.vx = (9 + 9 * std::sin(c.age * 2.2f) + windNow * 40) * S;
        else if (c.kind == B_SPARK) { c.vx *= std::exp(-2.5f * dt); c.vy = c.vy * std::exp(-2.5f * dt) + 60 * S * dt; }
        else { c.vy = damp(c.vy, -30 * S, 2, dt); c.vx = damp(c.vx, windNow * 170 * S, 1.2f, dt); }
        c.x += c.vx * dt; c.y += c.vy * dt;
        if (c.x < -25 * S || c.x > W + 25 * S || (c.life > 0 && c.age >= c.life)) done = true;
        else if (falls && c.vy > 0 && c.y >= surfaceY(c.x)) {
            done = true;
            if (liquid()) { ripple(c.x, -.45f * c.r, 7 * S); if (c.kind == B_SNOW) flow(c.r * c.r * 2); }
            else if (c.kind == B_SNOW && c.x >= 0 && c.x <= W) deposit(c.x, c.r * c.r * 2, 5 * S);
        }
        if (done) { setLayer(c.s, -1); spare.push_back(c.s); chunks[i] = chunks.back(); chunks.pop_back(); continue; }
        if (c.life > 0) fade(c.s, min(1.f, c.age / .2f) * min(1.f, (c.life - c.age) / (c.life * .5f)));
        loud |= !c.quiet; place(c.s, c.x - c.s->tex->w / 2.f, c.y - c.s->tex->h / 2.f); i++;
    }
    return loud;
}

// ───────────────────────── 雪球与雪人 ─────────────────────────
static const float MAXR = 36, GONE = .16f; static int BW, BH;
struct Umbrella;
struct Body {
    Sprite *s = nullptr; int n = 1; float r[4] = {}, seed[4] = {};
    float x = 0, y = 0, vx = 0, vy = 0, angle = 0;          // y 是最底下的位置
    bool held = false, air = false; float slump = -1, area = 0;
    float age = 0, lookX = 0, lookY = 0; bool redraw = true;
    float offX = 0, offY = 0;                               // 刚放上去的球离落定的位置还差多少
    float m = 1, drawnM = 1;                                // 还剩多少没化；低于 GONE 就只剩树枝、胡萝卜和围巾
    float glasses = 0, cap = 0, eyes = 1, singe = 0, tail = 0, hop = 0, hopV = 0, rained = 0, clock = 0, umbWait = 0, drawWait = 0;
    Umbrella *umb = nullptr; Sprite *lamp = nullptr, *lampGlow = nullptr; int boxX = 0, boxY = 0;       // box：上次画到的范围
    bool gone() const { return n >= 2 && m < GONE; }
    bool man() const { return n >= 2 && slump < 0 && m >= GONE; }
    float R(int i) const { return r[i] * m; }
    float cx(int i) const { return x + (n > 1 && i == n - 1 ? offX : 0); }
    float cy(int i) const { float c = y - hop - R(0); for (int k = 1; k <= i; k++) c -= .8f * (R(k - 1) + R(k)); return c + (n > 1 && i == n - 1 ? offY : 0); }
    float top() const { return cy(n - 1) - R(n - 1); }
    void hand(int side, float &hx, float &hy) const { float cr = R(n - 2), k = clampf(cr / (20 * S), .7f, 1.3f) * S; hx = x + side * (cr * .84f + 9 * k); hy = cy(n - 2) + S - 6 * k; }
};
static vector<Body *> bodies; static Body *held, *snapTo;
static float wonder = 0, wonderX = 0, wonderY = 0;          // 天上有好看的：雪人醒过来抬头看
static void dropProps(Body *b, bool dying);                 // 放开手里的伞和灯笼
static bool sheltered(const Body *b);                       // 有伞遮着
static Body *firstMan() { for (Body *b : bodies) if (b->man()) return b; return nullptr; }

static Body *newBody(float x, float y, float r) {
    Body *b = new Body; b->x = x; b->y = y; b->r[0] = r; b->seed[0] = rnd() * 6.28f; b->clock = rnd() * 2;
    b->s = newSprite(L_BACK, newTex(BW, BH), true); bodies.push_back(b); return b;
}
static void freeBody(Body *b) {
    if (held == b) held = nullptr;
    if (snapTo == b) snapTo = nullptr;
    dropProps(b, true); freeSprite(b->s); bodies.erase(std::find(bodies.begin(), bodies.end(), b)); delete b;
}

static void show(Body *b, const Canvas &c) {                // 只上传有内容的那块（和上次的范围取并集）
    float half = 34 * S, tall = 26 * S; for (int i = 0; i < b->n; i++) { half = max(half, b->r[i] * 1.8f + 24 * S); tall += b->r[i] * 2.1f; }
    int x = max(0, int(BW / 2 - half - std::fabs(b->offX))), y = max(0, int(BH - tall - std::fabs(b->offY))), ux = min(x, b->boxX), uy = min(y, b->boxY); b->boxX = x; b->boxY = y;
    upload(b->s->tex, c, ux, uy, BW - ux, BH);
}
static void drawBody(Body *b) {
    Canvas &c = scratch; c.reset(BW, BH); b->redraw = false; b->drawnM = b->m;
    const float ox = BW / 2.f, oy = BH - 3.f; int n = b->n; float sl = max(0.f, b->slump), lose = 1 - b->m;
    if (b->gone()) {                                        // 化完以后剩下的东西
        float q = clampf(b->r[0] / (20 * S), .75f, 1.5f) * S; Color stick{128, 110, 94};
        if (n == 3) { c.line(ox - 15 * q, oy - 3 * q, ox + 8 * q, oy - 3.4f * q, 3.6f * q, 3.4f * q, SCARF); c.line(ox + 6 * q, oy - 5 * q, ox + 18 * q, oy - 2.6f * q, 2.8f * q, 2.6f * q, SCARF_DARK); }
        c.line(ox - 26 * q, oy - 1.5f * q, ox - 9 * q, oy - 6 * q, 1.1f * q, .9f * q, stick); c.line(ox - 16 * q, oy - 4 * q, ox - 14 * q, oy - 11 * q, 1 * q, .7f * q, stick);
        c.line(ox + 10 * q, oy - 2 * q, ox + 27 * q, oy - 4 * q, .9f * q, 1.1f * q, stick); c.line(ox + 18 * q, oy - 3 * q, ox + 22 * q, oy - 9 * q, 1 * q, .7f * q, stick);
        c.line(ox - 3 * q, oy - 7.5f * q, ox + 9 * q, oy - 5 * q, 2.7f * q, 1 * q, CLAY); c.dot(ox - 8 * q, oy - 1.8f * q, 1.7f * q, COAL); c.dot(ox + 13 * q, oy - 1.8f * q, 1.7f * q, COAL);
        show(b, c); return;
    }
    float py[4]; for (int i = 0; i < n; i++) py[i] = oy + (b->cy(i) + b->hop - b->y) * (1 - .85f * sl);
    const Color base = mix(SNOWC, {212, 225, 235}, min(.55f, lose * .9f));
    for (int i = 0; i < n; i++) {
        float r = b->R(i), cy = py[i], sd = b->seed[i], rot = i ? 0 : b->angle, wide = 1 + .55f * sl + (i ? .2f : .5f) * lose;
        float bx = ox + b->cx(i) - b->x, ux = i + 1 < n ? ox + b->cx(i + 1) - b->x : 0, up = i + 1 < n ? py[i + 1] : -1e6f, ur = i + 1 < n ? b->R(i + 1) : 0;
        // 不完全圆：几个低频起伏。用倍角公式，每个像素都不用算三角函数
        const float kx = .8f / (r * wide), ky = .52f / r, p2 = sd - 2 * rot, p3 = sd * 2.3f - 3 * rot, p5 = sd * 4 - 5 * rot, s2 = std::sin(p2), c2 = std::cos(p2), s3 = std::sin(p3), c3 = std::cos(p3), s5 = std::sin(p5), c5 = std::cos(p5);
        auto edge = [&](float c, float s) {
            float C2 = c * c - s * s, S2 = 2 * s * c, C3 = C2 * c - S2 * s, S3 = S2 * c + C2 * s, C5 = C3 * C2 - S3 * S2, S5 = S3 * C2 + C3 * S2;
            return r * (1 + .030f * (S2 * c2 + C2 * s2) + .022f * (S3 * c3 + C3 * s3) + .010f * (S5 * c5 + C5 * s5));
        };
        c.fill(bx - r * 1.1f * wide, cy - r * 1.1f, bx + r * 1.1f * wide, cy + r * 1.1f, 1, [&](float x, float y) {
            float dx = (x - bx) / wide, dy = y - cy, d = std::sqrt(dx * dx + dy * dy);
            return d < r * .92f ? -2.f : d > r * 1.08f + 1 ? 9.f : d - edge(dx / d, dy / d);
        }, [&](int x, int y) {
            float side = (x + .5f - bx) * kx + (y + .5f - cy) * ky, t = side > .62f ? smooth(.62f, 1.05f, side) * (.45f + 1.0f * grain(x, y)) : 0;      // 右下方的颗粒暗部
            if (t <= 0 && (ur <= 0 || y > up + ur + 4 * S) && b->singe <= 0) return base;
            if (ur > 0) t = max(t, .75f * (1 - smooth(0, 3.5f * S, len(x + .5f - ux, y + .5f - up) - ur))); // 上面那个球的影子
            Color k = mix(base, SHADE, clampf(t, 0, 1));
            return b->singe > 0 ? mix(k, {62, 58, 57}, b->singe * (.66f + .22f * grain(x + 7, y))) : k;
        });
    }
    if (n >= 2) {
        int head = n - 1, chest = n - 2; float hr = b->R(head), hy = py[head], cr = b->R(chest), cy = py[chest], fs = mixf(hr, b->r[head], .5f);
        float face = sl > 0 ? 0 : smooth(.55f, .75f, b->age), wool = smooth(.65f, .9f, b->age);
        float k = clampf(cr / (20 * S), .7f, 1.3f) * S;
        float arm = sl > 0 ? 1 - smooth(0, .5f, sl) : face;
        if (arm > 0) for (int side = -1; side <= 1; side += 2) {
            float ax = ox + side * cr * .84f, ay = cy + 1 * S, ex = ax + side * 7.5f * k, ey = ay - 4.5f * k;
            c.line(ax, ay, ex, ey, 1.2f * k, 1.2f * k, TWIG, arm);
            c.line(ex, ey, ax + side * 12 * k, ay - 7 * k, 1.2f * k, .9f * k, TWIG, arm);
            c.line(ex, ey, ax + side * 8.3f * k, ay - 9.5f * k, 1.2f * k, .9f * k, TWIG, arm);
        }
        if (n == 3) {
            float a = sl > 0 ? 1 - smooth(.5f, 1, sl) : wool, w = min(cr, hr) * .92f + 1.5f * S, q = min(cr, hr) / 20;
            float ny = (hy + hr * .82f + cy - cr * .82f) / 2 + 1 * S;
            if (a > 0 && sl <= 0) {                         // 围巾尾巴会被风吹起来
                float t = .16f + b->tail * 1.25f, dx = std::sin(t), dy = std::cos(t), bx = ox + 9.8f * q, by = ny + 2 * q, l = 24 * q, h = 5.8f * q;
                c.poly({bx - dy * h, by + dx * h, bx + dy * h, by - dx * h, bx + dy * h + dx * l, by - dx * h + dy * l, bx - dy * h + dx * l, by + dx * h + dy * l}, SCARF_DARK, a);
                c.fill(ox - w, ny - 8 * q, ox + w, ny + 10 * q, a, [&](float x, float y) {
                    float u = (x - ox) / w, m = ny + 2.4f * q * (1 - u * u);
                    return max(std::fabs(x - ox) - w, std::fabs(y - m) - 5.6f * q);
                }, [&](int, int) { return SCARF; });
            } else if (a > 0) {                             // 塌下来时围巾跟着翻落
                float t = sl * 1.6f, cs = std::cos(t) * 15 * q, sn = std::sin(t) * 15 * q, sy = ny + 14 * S * sl;
                c.line(ox - cs, sy - sn, ox + cs, sy + sn, 5 * q, 5 * q, SCARF, a); c.line(ox, sy, ox + sn, sy + cs, 5 * q, 5 * q, SCARF_DARK, a);
            }
        }
        if (face > 0) {
            float fx = ox + b->lookX * hr * .2f, fy = hy + b->lookY * hr * .16f, e = max(1.1f * S, fs * .112f), g = b->glasses;
            for (int side = -1; side <= 1; side += 2) {
                float ex = fx + side * hr * .325f, ey = fy - hr * .22f, w = fs * .19f;
                if (b->eyes < .5f) { c.line(ex - w, ey, ex, ey + w * .6f, e * .6f, e * .6f, COAL, face); c.line(ex, ey + w * .6f, ex + w, ey, e * .6f, e * .6f, COAL, face); }      // 睡着了
                else if (b->singe > .3f) { c.dot(ex, ey, fs * .23f, {250, 250, 248}, face); c.dot(ex, ey, e * .8f, COAL, face); }                                                // 被雷劈得瞪大眼
                else c.dot(ex, ey, e, COAL, face);
            }
            if (g > 0) {                                    // 墨镜从上面滑下来
                float gy = fy - hr * .2f - (1 - g) * 14 * S, gw = fs * .31f, gh = fs * .23f; Color ink{36, 38, 43};
                c.line(fx - hr * .12f, gy - gh * .35f, fx + hr * .12f, gy - gh * .35f, fs * .06f, fs * .06f, ink, g);
                for (int side = -1; side <= 1; side += 2) {
                    float ex = fx + side * hr * .39f; c.box(ex - gw, gy - gh, ex + gw, gy + gh, fs * .15f, ink, g);
                    c.line(ex - gw * .5f, gy - gh * .1f, ex - gw * .05f, gy - gh * .5f, fs * .04f, fs * .04f, {168, 178, 190}, g * .9f);
                }
            }
            float nx = fx - b->lookX * hr * .08f, ny = fy + hr * (.1f + .06f * g), tx = b->lookX * hr * .8f, ty = b->lookY * hr * .34f + hr * .03f;
            float l = len(tx, ty), least = hr * .24f; if (l < least) { ty = (ty < 0 ? -1 : 1) * std::sqrt(max(0.f, least * least - tx * tx)); }
            c.line(nx, ny, nx + tx, ny + ty, fs * .13f, fs * .06f, CLAY, face);
            if (b->cap > 0) {                               // 睡帽
                float a = b->cap, by = hy - hr * .60f - (1 - a) * 12 * S; Color wool2{116, 126, 184};
                auto tube = [&](float x, float y, float ax, float ay, float bx, float by2, float ra, float rb) {
                    float dx = bx - ax, dy = by2 - ay, t = clampf(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0, 1); return len(x - ax - dx * t, y - ay - dy * t) - mixf(ra, rb, t);
                };
                c.fill(ox - hr, by - hr * 1.3f, ox + hr * 1.6f, by + hr * .1f, a, [&](float x, float y) {
                    float body = max(tube(x, y, ox - hr * .06f, by - hr * .22f, ox + hr * .70f, by - hr * .78f, hr * .72f, hr * .30f), y - by), tip = tube(x, y, ox + hr * .70f, by - hr * .78f, ox + hr * 1.36f, by - hr * .08f, hr * .29f, hr * .12f);
                    return min(body, tip);
                }, [&](int, int) { return wool2; });
                c.box(ox - hr * .88f, by - hr * .2f, ox + hr * .88f, by + hr * .17f, hr * .18f, CREAM, a); c.dot(ox + hr * 1.39f, by + hr * .08f, hr * .21f, CREAM, a);
            }
        }
    }
    show(b, c);
}

static void collapse(Body *b, float extra = 0) {
    if (b->slump >= 0) return;
    dropProps(b, false); b->slump = 0; b->area = extra; b->held = b->air = false; b->vx = b->hop = b->hopV = 0;
    for (int i = 0; i < b->n; i++) b->area += 3.1416f * b->R(i) * b->R(i);
    if (held == b) held = nullptr;
    if (snapTo == b) snapTo = nullptr;
    setLayer(b->s, L_BACK);
    burst(b->x, (b->cy(b->n - 1) + b->y) / 2, 0, -40 * S, 5 + int(b->R(0) / S * .25f) + b->n * 2, 190, b->R(0) * 2.2f);
}
static void harden(Body *b) { for (int i = 0; i < b->n; i++) b->r[i] *= b->m; b->m = 1; }      // 化小了的球就按现在的大小算
static void stack(Body *base, Body *top) {
    harden(base); harden(top); float r = top->r[0];
    if (base->n >= 3) { freeBody(top); collapse(base, 3.1416f * r * r); return; }               // 第四个压上去就塌了
    float tx = top->x, ty = top->y - r;
    base->r[base->n] = r; base->seed[base->n] = top->seed[0] + top->angle; base->n++; base->age = 0; base->redraw = true; base->vx = 0;
    base->offX = base->offY = 0; ty -= base->cy(base->n - 1); base->offX = tx - base->x; base->offY = ty;
    freeBody(top);
}

// 球在雪上滚过：下面的雪粘到球上。gather=false 只压平
static void roll(Body *b, float x, bool gather) {
    float r = b->R(0), cy = b->y - r, got = 0, floor = floorY(); int a = max(0, int((x - r) / STEP)), e = min(int(snow.size()) - 1, int((x + r) / STEP) + 1);
    for (int i = a; i <= e; i++) {
        float d = i * STEP - x; if (std::fabs(d) >= r) continue;
        float keep = max(floor - (cy + std::sqrt(r * r - d * d)), .9f * S), cut = snow[i] - keep;
        if (cut > 0) { snow[i] = keep; got += cut * STEP; }
    }
    if (got <= 0 || !gather) return;
    harden(b); b->r[0] = min(MAXR * S, std::cbrt(r * r * r + got * 1.6f * S)); b->redraw = true;
    if (rnd() < got / (420 * S * S)) burst(x, groundY(x) - 3 * S, b->vx * .25f, -60 * S, 1, 90, r);
}

static bool hit(const Body *b, float x, float y) {
    if (b->slump >= 0 || b->gone()) return false;
    for (int i = 0; i < b->n; i++) if (len(x - b->cx(i), y - b->cy(i)) < max(b->R(i), 7 * S) + 1) return true;
    return false;
}
static Body *bodyAt(float x, float y) { for (int i = int(bodies.size()) - 1; i >= 0; i--) if (hit(bodies[i], x, y)) return bodies[i]; return nullptr; }
static bool overSnow(float x, float y) { if (x < 0 || x >= W || y >= H) return false; float d = depth(x), f = floorY(); return d > 1.5f * S && y >= f - d - 1 && y <= f + 2; }

static void pickUp(Body *b) { harden(b); held = b; b->held = true; b->air = false; b->vx = b->vy = 0; setLayer(b->s, L_FRONT); }
static void letGo() {
    if (!held) return;
    Body *b = held; held = nullptr; b->held = false; setLayer(b->s, L_BACK);
    if (snapTo) { Body *o = snapTo; snapTo = nullptr; if (std::fabs(b->x - o->x) < o->R(o->n - 1) * 1.2f && std::fabs(b->y - b->R(0) - o->cy(o->n - 1)) < 2.2f * (b->R(0) + o->R(o->n - 1))) { stack(o, b); return; } }
    b->air = true; b->vx = clampf(b->vx, -2200 * S, 2200 * S); b->vy = clampf(b->vy, -2200 * S, 2200 * S);
}

// 拿着的球跟着手走，越大越沉
static void carry(Body *b, float dt) {
    float r = b->R(0), tx = curX, ty = curY, floor = floorY(); snapTo = nullptr;
    for (Body *o : bodies) {
        if (o == b || o->slump >= 0 || o->air || o->gone()) continue;
        float ot = o->R(o->n - 1), sit = o->cy(o->n - 1) - .8f * (r + ot);
        if (std::fabs(curX - o->x) < ot * .8f + 6 * S && curY > sit - 1.1f * r && curY < sit + .9f * r + .3f * ot) {
            snapTo = o; tx = o->x + (curX - o->x) * .15f; ty = sit; break;       // 靠近顶上时自动对正
        }
    }
    ty = min(ty, floor - r);
    float k = 1 - std::exp(-dt * 13 / (1 + r / (45 * S))), ox = b->x, oy = b->y;
    float nx = ox + (tx - ox) * k, ny = oy + (ty + r - oy) * k; ny = min(ny, floor);
    int steps = max(1, int(std::fabs(nx - ox) / (r * .4f)));
    for (int i = 1; i <= steps; i++) {
        b->x = ox + (nx - ox) * i / steps; b->y = oy + (ny - oy) * i / steps;
        if (b->y > groundY(b->x)) roll(b, b->x, true);
    }
    float q = min(1.f, dt * 20); b->vx += ((nx - ox) / dt - b->vx) * q; b->vy += ((ny - oy) / dt - b->vy) * q;
    float turn = (nx - ox) / b->R(0) * (b->y > groundY(b->x) - 2 * S ? 1 : .15f);
    if (std::fabs(turn) > .002f) { b->angle += turn; b->redraw = true; }
}

static void collide(Body *b) {
    for (size_t j = 0; j < bodies.size(); j++) {
        Body *o = bodies[j]; if (o == b || o->slump >= 0 || o == snapTo || o->gone()) continue;
        float cy = b->y - b->R(0), speed = len(b->vx - o->vx, b->vy);
        for (int i = o->n - 1; i >= 0; i--) {
            float dx = b->x - o->x, dy = cy - o->cy(i), rr = (b->R(0) + o->R(i)) * .94f, d = len(dx, dy);
            if (d >= rr) continue;
            if (o->n >= 2 && speed > 650 * S) { collapse(o); if (!b->held) collapse(b); return; }
            if (b->air && b->vy > 0 && i == o->n - 1 && dy < 0 && std::fabs(dx) < o->R(i) * .85f) { stack(o, b); return; }
            float push = std::sqrt(max(0.f, rr * rr - dy * dy)) - std::fabs(dx), sg = dx < 0 ? -1.f : 1.f;
            if (o->n == 1 && !o->air && !o->held) { o->x -= sg * push; if (b->vx * sg < 0) o->vx = b->vx * .85f; if (!b->held) b->vx *= .4f; }
            else { b->x += sg * push; b->vx *= -.2f; }
            break;
        }
    }
}

// 淋雨、日晒会化；下雪会长回来，晴夜降温也会慢慢长回来
static void melt(Body *b, float dt) {
    float rate = (b->rained > 0 ? (sheltered(b) ? .006f : .03f) * clampf(env.rain, .6f, 1.2f) : 0) + sunAt(b->x) * .02f + (b->n == 1 && liquid() ? .012f : 0), was = b->m, grow = env.snow > .5f ? .022f : env.night > .5f ? .004f * pace : 0;
    if (rate > 0) b->m = max(.1f, b->m - rate * pace * dt);
    else if (b->n >= 2 && b->m < 1) b->m = min(1.f, b->m + grow * dt);
    if (b->m < was) { float a = 0; for (int i = 0; i < b->n; i++) a += b->r[i] * b->r[i]; flow(3.14f * a * (was * was - b->m * b->m)); }
    if ((was >= GONE) != (b->m >= GONE) && b->n >= 2) { b->age = 0; b->redraw = true; if (b->gone()) dropProps(b, false); }
    if (std::fabs(b->m - b->drawnM) * b->r[0] > .3f * S) b->redraw = true;
}
// 雪人对天气的反应
static void feel(Body *b, float dt) {
    auto ease = [&](float &v, float t, float speed) { if (v != t) { v = toward(v, t, dt * speed); b->redraw = true; } };
    float hx = b->cx(b->n - 1), hy = b->cy(b->n - 1), hr = b->R(b->n - 1); bool sleepy = env.night > .6f && len(curX - hx, curY - hy) > 150 * S && wonder <= 0;
    ease(b->glasses, env.sun > .5f ? 1 : 0, 2.4f); ease(b->cap, env.night > .5f ? 1 : 0, 2.4f); ease(b->eyes, sleepy ? 0 : 1, 5);
    float s = floorf(b->singe * 25); b->singe = max(0.f, b->singe - dt * .11f); if (floorf(b->singe * 25) != s) b->redraw = true;
    float t = clampf(windNow, -1.1f, 1.1f); if (b->n == 3 && std::fabs(t - b->tail) > .1f) { b->tail = t; b->redraw = true; }
    b->clock -= dt; if (b->clock > 0 || b->age < 1) return;
    b->clock = .4f;
    if (b->singe > .25f) emit(B_SMOKE, int(rnd() * 3.9f), hx + rnd(-6, 6) * S, hy - hr, rnd(-8, 8) * S, -40 * S, 1.6f);
    else if (b->eyes < .5f) { b->clock = 1.5f; emit(B_ZZZ, int(rnd() * 3.9f), hx + hr * .9f, hy - hr * .9f, 0, -17 * S, 3.2f); }
    else if (env.sun > .5f) { b->clock = clampf(1.3f / (.3f + sunAt(b->x)), .5f, 3.5f); float side = rnd() < .5f ? -1.f : 1.f; emit(B_WATER, 2, hx + side * hr * .9f, hy - hr * .2f, side * 26 * S, -50 * S); }
}

// 返回 false 表示这个物体已经没了
static bool stepBody(Body *b, float dt) {
    const float floor = floorY();
    if (b->slump >= 0) {
        float add = min(dt / .32f, 1 - b->slump); b->slump += add; b->redraw = true;
        deposit(clampf(b->x, 0, W), b->area * add * .95f, max(12 * S, .58f * std::sqrt(b->area)));
        if (b->slump >= .999f) { freeBody(b); return false; }
        return true;
    }
    b->rained = max(env.rain > .3f ? .5f : 0.f, b->rained - dt); melt(b, dt);
    if (b->n == 1 && b->m < .3f) { ripple(b->x, 2 * S, 14 * S); freeBody(b); return false; }
    if (b->man()) feel(b, dt);
    if (b->n >= 2 && b->age < 1) { float k = std::exp(-dt * 18); b->offX *= k; b->offY *= k; b->age += dt; if (b->age >= 1) b->offX = b->offY = 0; b->redraw = true; }
    if (b->hop > 0 || b->hopV > 0) { b->hopV -= 1000 * S * dt; b->hop += b->hopV * dt; if (b->hop <= 0) { b->hop = b->hopV = 0; ripple(b->x, 5 * S, 16 * S); } }
    if (b->held) carry(b, dt);
    else if (b->air) {
        b->vy += 1700 * S * dt; b->x += b->vx * dt; b->y += b->vy * dt; b->angle += b->vx * dt / b->R(0) * .3f; b->redraw = true;
        if (b->y >= floor) {
            b->y = floor;
            if (liquid() && b->vy > 200 * S) { ripple(b->x, clampf(b->vy * .012f, 3 * S, 10 * S), b->R(0)); burst(b->x, waterY(b->x), 0, -60 * S, 8, 230, b->R(0) * 2, B_WATER); }
            if (b->vy > 1150 * S) { collapse(b); return true; }          // 摔得太重就碎了
            roll(b, b->x, false);
            if (b->vy > 260 * S) { if (!liquid()) burst(b->x, floor - 4 * S, 0, 0, 3, 110, b->R(0) * 2); b->vy *= -.18f; } else { b->air = false; b->vy = 0; }
        }
    } else {
        b->y = floor;
        if (b->n == 1 && std::fabs(b->vx) > 3 * S) {        // 冰面上滑得很远
            b->x += b->vx * dt; b->angle += b->vx * dt / b->R(0); b->vx *= std::exp(-dt * (depth(b->x) < 3 * S ? mixf(2.6f, .4f, ice) : 2.6f)); roll(b, b->x, true); b->redraw = true;
        } else b->vx = 0;
    }
    if (!b->held && (b->x < -b->R(0) * 1.5f || b->x > W + b->R(0) * 1.5f)) { freeBody(b); return false; }
    return true;
}
static bool moving(const Body *b) { return b->held || b->air || b->slump >= 0 || b->vx != 0 || b->hop > 0 || (b->n >= 2 && b->age < 1); }
