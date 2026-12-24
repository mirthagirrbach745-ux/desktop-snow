// 离屏检查：不开窗口，按剧本把每种天气玩一遍，逐幕截图。用法：test <输出目录> [缩放] [只跑哪一组]
#pragma once
#include "play.h"

static float T = 0; static std::string dir, only; static int shotNo = 0, fails = 0, passes = 0;
static void shot(const char *name, int bg = 0x191919) {
    vector<uint32_t> o(size_t(W) * (H + 24), 0xFF000000 | bg); for (int y = H; y < H + 24; y++) std::fill(&o[y * W], &o[y * W] + W, 0xFF2F2F2F);
    for (int l = 0; l < L_COUNT; l++) for (Sprite *s : allSprites) if (s->layer == l && s->tex && s->o > 0) {
        const Tex &t = *s->tex; Mat m = s->m; if (!s->matrix) { m = Mat(); m.e = std::floor(s->x + .5f); m.f = std::floor(s->y + .5f); }
        float x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9, det = m.a * m.d - m.b * m.c; if (std::fabs(det) < 1e-6f) continue;
        for (int k = 0; k < 4; k++) { float u = k & 1 ? t.w : 0, v = k & 2 ? t.h : 0, x = u * m.a + v * m.c + m.e, y = u * m.b + v * m.d + m.f; x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y); }
        for (int y = max(0, int(y0)); y < min(float(H), y1); y++) for (int x = max(0, int(x0)); x < min(float(W), x1); x++) {
            float dx = x + .5f - m.e, dy = y + .5f - m.f, u = (dx * m.d - dy * m.c) / det, v = (dy * m.a - dx * m.b) / det; if (u < 0 || v < 0 || u >= t.w || v >= t.h) continue;
            u -= .5f; v -= .5f; int iu = int(std::floor(u)), iv = int(std::floor(v)); float fu = u - iu, fv = v - iv, ch[4] = {};
            for (int k = 0; k < 4; k++) { uint32_t p = t.px[min(t.h - 1, max(0, iv + (k >> 1))) * t.w + min(t.w - 1, max(0, iu + (k & 1)))]; float w = (k & 1 ? fu : 1 - fu) * (k >> 1 ? fv : 1 - fv) * s->o; for (int c = 0; c < 4; c++) ch[c] += w * ((p >> (c * 8)) & 255); }
            uint32_t &d = o[y * W + x], q = 0xFF000000; for (int c = 0; c < 3; c++) q |= uint32_t(min(255.f, ch[c] + ((d >> (c * 8)) & 255) * (1 - ch[3] / 255) + .5f)) << (c * 8); d = q;
        }
    }
    char f[300]; snprintf(f, sizeof f, "%s/%02d_%s.bmp", dir.c_str(), ++shotNo, name); FILE *fp = fopen(f, "wb"); if (!fp) return; int hh = H + 24;
    BITMAPFILEHEADER fh{0x4D42, DWORD(54 + W * hh * 4), 0, 0, 54}; BITMAPINFOHEADER ih{40, W, -hh, 1, 32}; fwrite(&fh, 14, 1, fp); fwrite(&ih, 40, 1, fp); fwrite(o.data(), 4, size_t(W) * hh, fp); fclose(fp);
}
static void step(float dt) { T += dt; tick(dt, T); }
static void run(float sec, float x, float y) { float x0 = curX, y0 = curY; int n = max(1, int(sec * 90)); for (int i = 1; i <= n; i++) { curX = x0 + (x - x0) * i / n; curY = y0 + (y - y0) * i / n; step(1 / 90.f); } }
static void rest(float sec) { for (int i = 0, n = int(sec * 30); i < n; i++) step(1 / 30.f); }
static void to(float x, float y) { curX = prevX = x; curY = prevY = y; curVX = curVY = 0; }
static void check(bool ok, const char *what) { printf("%s  %s\n", ok ? "PASS" : "FAIL", what); (ok ? passes : fails)++; }
static Body *at(float x) { for (Body *b : bodies) if (std::fabs(b->x - x) < 40 * S) return b; return nullptr; }
static bool sane() {
    for (float d : snow) if (!(d >= 0 && d < PH)) return false;
    for (float w : wave) if (!(std::fabs(w) < 40 * S)) return false;
    for (Body *b : bodies) if (!(std::fabs(b->x) < 1e5f && std::fabs(b->y) < 1e5f && b->R(0) <= MAXR * S + 1 && b->m > 0 && b->m <= 1)) return false;
    for (Boat *b : boats) if (!(b->x > -W && b->x < 2 * W && std::fabs(b->y) < 4 * H)) return false;
    for (Umbrella *u : umbrellas) if (!(std::fabs(u->x) < 1e5f && std::fabs(u->y) < 1e5f && std::fabs(u->ang) < 1e3f)) return false;
    return level >= 0 && level <= 12.01f * S && ice >= 0 && ice <= 1 && (!kite.s || std::fabs(kite.x) < 1e5f);
}
static bool group(const char *n) { if (!only.empty() && only != n) return false; printf("-- %s\n", n); return true; }
static void fresh(Scene s, int w, int h, const char *who) {     // 每一组从干净的画面开始
    while (!bodies.empty()) freeBody(bodies.back());
    while (!boats.empty()) freeBoat(0);
    while (!umbrellas.empty()) freeUmbrella(0);
    freeKite(); freeRabbit(); scene = s; env = PRESET[s]; to(5, 5); resizeScene(int(w * S), int(h * S)); level = ice = humid = 0; orbX = W * .8f; orbY = H * .19f; std::fill(wet.begin(), wet.end(), 0.f); for (size_t i = 0; i < snow.size(); i++) snow[i] = s == SNOW ? goal[i] : 0; windDir = windSide = 1; parseBodies(who); rest(.5f);
}

int main(int c, char **v) {
    dir = v[1]; if (c > 2) S = float(atof(v[2])); if (c > 3) only = v[3];
    initArt(); auto X = [&](float a) { return a * S; };
    if (group("snow")) {
        fresh(SNOW, 1000, 300, "60:17,12.5;"); float g = H - 2; for (float &d : snow) d *= .4f; to(X(500), X(60)); rest(60); shot("idle"); check(bodies.size() == 1 && bodies[0]->n == 2, "saved snowman restored");
        check(touch(X(300), g) == 1 && !touch(X(300), X(100)), "snow grabbable, air click-through");
        float before = depth(X(200)); to(X(150), g); run(.25f, X(260), g); check(depth(X(200)) < before * .8f, "fast hover sweeps snow");
        to(X(300), g); press(X(300), g); check(held, "press on snow makes a ball"); run(.9f, X(620), g); run(.4f, X(620), g); float r1 = held ? held->r[0] : 0; check(r1 > 14 * S, "ball grows while rolling");
        release(); run(.6f, X(620), g); check(bodies.size() == 2 && !bodies.back()->air, "released ball rests");
        auto addBall = [&](float from, float to_) { to(X(from), g); press(X(from), g); run(.6f, X(to_), g); run(.5f, X(620), X(40)); Body *o = at(X(620)); if (!o) return; run(.8f, X(620), o->cy(o->n - 1) - o->r[o->n - 1] - 8 * S); release(); };
        addBall(950, 760); check(at(X(620)) && at(X(620))->n == 2, "second ball stacks"); run(1.2f, X(900), X(120)); shot("snowman2"); rest(40);
        addBall(960, 800); check(at(X(620)) && at(X(620))->n == 3, "third ball stacks"); run(1.5f, X(300), X(150)); shot("snowman3"); rest(40);
        addBall(960, 820); check(at(X(620)) && at(X(620))->slump >= 0, "fourth ball collapses it"); run(1.9f, X(500), X(60)); check(!at(X(620)) && depth(X(620)) > 30 * S, "leaves a mound"); shot("mound");
        to(X(640), H - 20 * S); press(X(640), H - 20 * S); check(held, "mound can be scooped"); run(.8f, X(330), g); run(.12f, X(90), g); release(); run(.6f, X(300), X(80)); check(!at(X(60)) || at(X(60))->n < 2 || at(X(60))->slump >= 0, "ramming breaks snowman");
        while (!bodies.empty()) freeBody(bodies.back());
        parseBodies("700:17,12.5;850:24;"); press(X(700), H - 15 * S); check(bodies[0]->slump >= 0 && !held, "clicking a snowman breaks it"); run(1, X(500), X(60)); check(saveBodies() == "850:24.0;", "scene saved"); rest(90); check(depth(X(300)) > 9 * S, "snow regrows");
    }
    if (group("rain")) {
        fresh(SNOW, 1100, 330, "250:20,16,12;620:17,12.5;900:22;"); float snowWas = snowMean; to(X(700), X(60)); setScene(RAIN); rest(1.2f); shot("snow_to_rain"); rest(3); check(umbrellas.size() == 2 && umbrellas[0]->open > .9f, "snowmen open umbrellas"); check(active[F_FLAKE] == 0 || active[F_FLAKE] < 4, "flakes turned into rain");
        shot("rain_umbrella"); rest(22); check(snowMean < snowWas * .1f, "rain melts the snow"); check(liquid() && level > 5 * S, "melted snow becomes water"); check(at(X(250))->m > .85f, "snowman under umbrella melts slowly"); check(!at(X(900)) || at(X(900))->m < .75f, "bare ball melts faster"); shot("rain_water");
        check(touch(X(450), H - 3) == 1, "water is clickable"); to(X(450), H - 4); press(X(450), H - 4); release(); to(X(520), H - 4); press(X(520), H - 4); release(); rest(1.5f); check(boats.size() == 2 && !boats[0]->air, "click water launches paper boats");
        float bx = boats[0]->x; for (int i = 0; i < 4; i++) { to(boats[0]->x - X(50), H - 8 * S); run(.18f, boats[0]->x + X(40), H - 8 * S); } shot("rain_waves"); rest(1); check(boats[0]->x > bx + 25 * S, "mouse waves push boats");
        Umbrella *u = at(X(250))->umb; float cx, cy; u->at(0, -52, cx, cy); check(touch(cx, cy) == 2, "umbrella can be grabbed"); to(cx, cy); press(cx, cy); check(grab == G_UMBRELLA, "umbrella taken"); run(1, X(420), X(120)); shot("umbrella_taken"); float m0 = at(X(250))->m; rest(8); check(at(X(250))->m < m0 - .1f, "without umbrella he melts fast");
        release(); rest(1); shot("umbrella_parachute"); rest(4); check(u->st == Umbrella::REST, "dropped umbrella lands"); shot("umbrella_floats");
        u->at(0, -30, cx, cy); to(cx, cy); press(cx, cy); check(grab == G_UMBRELLA, "umbrella picked up again"); float hx, hy; at(X(250))->hand(1, hx, hy); run(1, hx, hy - 70 * S); release(); rest(3); check(at(X(250))->umb && at(X(250))->umb->st == Umbrella::HELD, "he catches it back"); shot("umbrella_back");
        for (Body *b : bodies) if (b->n >= 2) b->m = .5f; rest(1); shot("half_melted"); rest(1); for (Body *b : bodies) if (b->n >= 2) b->m = GONE + .01f; rest(9); check(at(X(250))->gone(), "melts down to leftovers"); shot("leftovers"); check(!touch(X(250), at(X(250))->y - 8 * S - level) || overWater(X(250), at(X(250))->y - 8 * S), "leftovers do not catch clicks");
        setScene(SNOW); rest(12); check(ice > .95f, "water freezes when it snows"); shot("frozen"); float frozenX = boats[0]->x; to(boats[0]->x - X(40), H - 5 * S); run(.2f, boats[0]->x + X(40), H - 5 * S); check(std::fabs(boats[0]->x - frozenX) < 1, "boats are stuck in the ice"); rest(45); check(at(X(250))->m > .9f, "snowman grows back"); shot("regrown");
    }
    if (group("storm")) {
        fresh(STORM, 1100, 420, "250:20,16,12;620:17,12.5;900:22;"); rest(8); level = 8 * S; launch(X(560), H - 20 * S); rest(2); shot("storm"); check(clouds.size() == 3 && clouds[0]->dark > .9f, "storm clouds"); Cloud *k = clouds[1]; Body *b = at(X(620)); clouds[0]->y = clouds[0]->home = clouds[2]->y = clouds[2]->home = H - 180 * S; clouds[0]->x = clouds[2]->x = X(40);
        k->x = b->x; to(k->x, k->y); check(touch(k->x, k->y) == 3, "cloud can be grabbed"); press(k->x, k->y); rest(.07f); release(); rest(.05f); shot("lightning"); check(b->singe > .9f, "lightning hits the snowman"); check(umbrellas.empty() || !b->umb, "umbrella is blown away"); int bolt = int(bolts.size()); press(k->x, k->y); rest(.04f); release(); check(int(bolts.size()) <= bolt, "cloud must recharge before next strike"); rest(.6f); shot("singed");
        boats[0]->x = X(200); boats[0]->vx = 0; if (at(X(900))) at(X(900))->m = .9f; k->x = X(900); rest(2); to(k->x, k->y); press(k->x, k->y); rest(.07f); release(); rest(.6f); check(!at(X(900)) || at(X(900))->slump >= 0, "lightning bursts a snowball"); k->x = X(450); rest(2); boats[0]->x = X(470); to(k->x, k->y); press(k->x, k->y); rest(.07f); release(); rest(.12f); shot("boat_jumps"); check(boats[0]->air, "boats jump"); rest(2);
        to(k->x, k->y); press(k->x, k->y); run(.8f, X(800), X(110)); release(); check(std::fabs(k->x - X(800)) < 60 * S, "cloud can be dragged"); check(k->flash < .5f, "dragging does not fire"); rest(9); check(b->singe < .3f, "soot fades");
    }
    if (group("sun")) {
        fresh(SNOW, 1100, 420, "250:20,16,12;620:17,12.5;"); setScene(RAIN); rest(22); setScene(SUN); rest(3); shot("rain_to_sun"); check(bow && bow->o > .3f, "rainbow after rain"); check(at(X(250))->glasses > .9f, "sunglasses on"); check(umbrellas.empty(), "umbrellas closed"); float far0 = at(X(250))->m, near0 = at(X(620))->m;
        to(sunX, sunY); check(touch(sunX, sunY) == 3, "sun can be grabbed"); press(sunX, sunY); run(1.5f, X(660), X(230)); shot("sun_low"); rest(10); release(); check(near0 - at(X(620))->m > (far0 - at(X(250))->m) * 1.5f, "close sun melts faster"); to(X(20), X(20)); at(X(620))->m = 1; rest(24); shot("garden"); int nearG = 0, farG = 0; for (Plant &p : plants) (std::fabs(p.x - sunX) < 160 * S ? nearG : farG) += p.grow > .6f; check(nearG >= 5 && blooming >= 2, "flowers grow under the sun"); printf("      grown near %d, elsewhere %d, blooming %d, moths %d, level %.1f\n", nearG, farG, blooming, (int)moths.size(), level / S);
        rest(60); shot("garden_full"); check(moths.size() >= 1, "butterflies come"); setScene(NIGHT); rest(14); shot("sun_to_night"); check(blooming == 0 && flies.size() >= 5, "flowers close, fireflies come out");
        setScene(WIND); rest(9); shot("petals"); int bare = 0; for (Plant &p : plants) bare += p.bare; setScene(SUN); rest(4); setScene(WIND); rest(8); for (Plant &p : plants) bare += p.bare; check(bare > 0, "wind strips petals"); setScene(SNOW); rest(40); shot("garden_snowed"); float tall = 0; for (Plant &p : plants) tall = max(tall, p.grow); check(tall < .5f, "snow covers the garden");
    }
    if (group("night")) {
        fresh(NIGHT, 1300, 640, "250:20,16,12;620:17,12.5;"); for (size_t i = 0; i < snow.size(); i++) snow[i] = goal[i]; to(X(900), X(600)); rest(6); check(stars.size() > 8 && at(X(250))->eyes < .5f, "stars out, snowman asleep"); shot("night"); to(X(250), X(560)); rest(1.5f); check(at(X(250))->eyes > .5f, "wakes up when the mouse is near");
        int a = 0; vector<int> ring{a}; for (int k = 0; k < 3; k++) { int best = -1; float bd = 1e9; for (size_t i = 0; i < stars.size(); i++) if (std::find(ring.begin(), ring.end(), int(i)) == ring.end()) { float d = len(stars[i].x - stars[ring.back()].x, stars[i].y - stars[ring.back()].y) + .8f * len(stars[i].x - stars[a].x, stars[i].y - stars[a].y); if (d < bd) { bd = d; best = int(i); } } ring.push_back(best); }
        ring.push_back(a); to(stars[a].x - 30 * S, stars[a].y - 30 * S); for (int i : ring) { run(.5f, stars[i].x, stars[i].y); if (i == ring[2]) shot("linking"); } check(links.size() >= 3 && links[0].gold, "stars link up, closed loop turns gold"); check(loops == 1 && shower + meteors.size() > 0, "closing a loop starts a meteor shower"); rest(1.6f); shot("meteors"); check(!meteors.empty(), "meteors fly"); to(sunX, moonY); check(touch(sunX, moonY) == 3, "moon can be grabbed"); rest(30); check(links.empty(), "links fade away");
    }
    if (group("cloud")) {
        fresh(CLOUD, 1300, 480, "250:20,16,12;620:17,12.5;"); rest(2); shot("cloudy"); check(clouds.size() == 4 && clouds[0]->dark < .1f, "white clouds"); Cloud *k = clouds[1]; to(k->x, k->y); press(k->x, k->y); run(1, X(620), X(150)); rest(2); shot("squeeze"); check(active[F_SHOWER] > 5, "squeezing makes a shower"); check(at(X(620))->umb && at(X(620))->umb->open > .5f, "snowman under the shower opens umbrella"); rest(3); release(); float w0 = 0; for (int i = int(X(540) / STEP); i < int(X(700) / STEP); i++) w0 = max(w0, wet[i]); check(w0 > .5f, "ground gets wet"); rest(6); check(umbrellas.empty(), "umbrella closes after the shower");
        while (clouds.size() > 1 && k->mass < 2.1f) { Cloud *o = clouds[0] == k ? clouds[1] : clouds[0]; float ox = o->x, oy = o->y; to(k->x, k->y); if (cloudAt(k->x, k->y) != k) { k->x = X(rnd(200, 1100)); continue; } press(k->x, k->y); run(.6f, ox, oy); run(.5f, o->x, o->y); release(); } check(k->mass > 2, "clouds merge"); rest(2); shot("merged"); check(k->dark > .7f, "big cloud turns into a thundercloud"); k->x = X(620); to(k->x, k->y); press(k->x, k->y); rest(.07f); release(); rest(.05f); check(!bolts.empty(), "thundercloud strikes"); shot("cloud_strike");
        rest(3); for (size_t i = 0; i < snow.size(); i++) snow[i] = goal[i] * .6f; rest(1); k->mass = 1.2f; k->x = X(900); to(k->x, k->y); press(k->x, k->y); rest(5); shot("cloud_snow"); release(); check(active[F_PUFF] > 0, "over snow it snows instead");
    }
    if (group("wind")) {
        fresh(SNOW, 1300, 560, "350:20,16,12;900:17,12.5;"); setScene(RAIN); rest(6); setScene(WIND); windDir = 1; rest(.9f); shot("umbrella_flies"); rest(8); check(umbrellas.empty(), "wind takes the umbrellas"); check(kite.s && !kite.lost, "snowman flies a kite"); check(active[F_LEAF] > 8, "leaves fly"); shot("windy"); check(kite.y < H - 180 * S, "kite is up");
        to(kite.x, kite.y); check(touch(kite.x, kite.y) == 3, "kite can be grabbed"); press(kite.x, kite.y); run(.6f, kite.x + X(60), kite.y + X(60)); shot("kite_pulled"); check(kite.held && !kite.lost, "pulling a little is fine"); run(1, X(1250), X(30)); check(kite.lost, "pulling too far snaps the line"); release(); rest(.5f); shot("kite_lost"); rest(12); check(kite.s && !kite.lost, "a new kite goes up"); windDir = 1; to(X(1200), X(200)); run(.2f, X(100), X(200)); check(windDir < 0, "a fast swipe turns the wind"); rest(6); shot("wind_turned");
    }
    if (group("fog")) {
        fresh(FOG, 1300, 420, "350:20,16,12;"); rest(6); shot("fog"); check(fogS && at(X(350))->lamp, "fog and lantern"); check(bun.st == Rabbit::HIDE && bun.s->o < .2f, "rabbit is hidden"); check(!touch(bun.x, H - 40 * S), "fog never blocks clicks");
        bool dark = true; for (int k = 0; k < 400; k++) dark &= std::fabs(hideout(rnd() * W) - at(X(350))->x) >= 200 * S; check(dark, "rabbit never hides in the lantern light");
        for (int k = 0; k < 3; k++) { float x = bun.x; to(x - X(60), H - 60 * S); run(.4f, x + X(60), H - 40 * S); run(.4f, x - X(50), H - 25 * S); run(.3f, x + X(30), H - 40 * S); if (!k) shot("rabbit_found"); check(bun.found == k + 1, "wiping the fog finds the rabbit"); rest(1.1f); if (!k) shot("rabbit_hops"); rest(7); } check(bun.st == Rabbit::FRIEND && std::fabs(bun.x - at(X(350))->x) < 110 * S, "third time it stays with the snowman"); to(X(900), X(20)); rest(3); shot("rabbit_friend"); setScene(SUN); rest(5); check(!fogS, "sun clears the fog"); check(bun.st == Rabbit::FRIEND && bun.s->o > .9f, "rabbit stays"); shot("fog_to_sun");
    }
    if (group("mix")) {                                     // 所有天气两两切换，再加上乱点乱拖
        fresh(SNOW, 900, 360, "250:20,16,12;620:17,12.5;800:20;"); bool ok = true; for (int a = 0; a < SCENES && ok; a++) for (int b = 0; b < SCENES && ok; b++) if (a != b) { setScene(Scene(a)); rest(3); setScene(Scene(b)); rest(1); ok = sane(); } check(ok, "all 56 scene switches stay sane");
        for (int i = 0; i < 9000 && ok; i++) { if (i % 90 == 0) setScene(Scene(int(rnd() * 7.99f))); float x = rnd() * W, y = rnd() < .6f ? H - rnd() * rnd() * 200 * S : rnd() * H; if (i % 3 == 0) press(x, y); run(.03f + rnd() * .1f, x + (rnd() - .5f) * 500 * S, y); if (i % 3 == 2) release(); if (i % 700 == 0) restart(); ok = sane(); if (!ok) printf("      broke at %d in scene %d\n", i, scene); } release(); check(ok, "random play in every weather stays sane"); shot("random");
        auto settleDown = [&] { restart(); setScene(SNOW); to(5, 5); rest(40); freeRabbit(); while (!spare.empty()) { freeSprite(spare.back()); spare.pop_back(); } return liveTex; };
        int first = settleDown(), sprites = int(allSprites.size()); for (int i = 0; i < 3; i++) { for (int a = 0; a < SCENES; a++) { setScene(Scene(a)); rest(12); } } int last = settleDown(); printf("      textures %d -> %d, sprites %d -> %d\n", first, last, sprites, (int)allSprites.size()); check(last <= first + 2 && int(allSprites.size()) <= sprites + 4, "nothing leaks after cycling through all scenes");
    }
    if (!only.empty() && group("bench")) {                  // 每种天气推进一帧要多少微秒：静置，和一直在玩
        LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); auto time = [&](int n, float dt, bool play) { QueryPerformanceCounter(&a); for (int i = 0; i < n; i++) { if (play) { curX = W * .5f + std::sin(T * 3) * W * .2f; curY = H - 6 * S; } step(dt); } QueryPerformanceCounter(&b); return double(b.QuadPart - a.QuadPart) * 1e6 / f.QuadPart / n; };
        for (int k = 0; k < SCENES; k++) { fresh(Scene(k), 2560, 1392, "430:20,16,12;900:17,12.5;"); rest(14); double idle = time(300, k >= SUN ? .045f : .033f, false); to(W * .5f, H - 6 * S); press(curX, curY); double play = time(900, .0083f, true); release(); wprintf(L""); printf("      scene %d  idle %6.0f us/frame (%.2f%% of a core)   playing %6.0f us/frame (%.2f%%)\n", k, idle, idle / (k >= SUN ? 45000 : 33000) * 100, play, play / 8300 * 100); }
    }
    if (group("polite")) {                                  // 不挡内容、不抢点击；场上总有雪人；记得住化了多少
        static int below; skyOpen = [](float, float) { return below; };
        below = 0; fresh(SUN, 1300, 640, "250:20,16,12;"); rest(4); check(sunS[3]->o < .45f && sunS[3]->o > .3f, "sun dims over a window"); shot("sun_over_window"); to(sunX, sunY); rest(1.5f); check(sunS[3]->o < .15f, "sun almost vanishes under the pointer");
        below = -1; to(5, 5); rest(2); check(sunS[3]->o < .45f, "keeps its state when it cannot tell"); below = 1; rest(2); check(sunS[3]->o > .95f, "sun is back over the desktop");
        below = 0; fresh(CLOUD, 1300, 640, "250:20,16,12;"); rest(5); Cloud *k = clouds[0]; check(k->s->o < .45f, "clouds dim over a window"); to(k->x, k->y); rest(1.2f); check(k->s->o < .2f && clouds[1]->s->o > .3f, "only the cloud under the pointer clears"); below = 1; to(5, 5); rest(2); check(k->s->o > .95f, "clouds are back over the desktop");
        below = 0; fresh(WIND, 1300, 640, "250:20,16,12;"); rest(6); check(kite.s && kite.s->o < .55f, "kite dims over a window"); fresh(FOG, 1300, 640, "250:20,16,12;"); rest(6); check(fogS->o < .55f, "fog dims over a window"); below = 1; rest(2); check(fogS->o > .95f, "fog is back over the desktop"); skyOpen = nullptr;
        fresh(RAIN, 1300, 420, "221:20;"); company(); company(); check(bodies.size() == 2 && bodies[1]->n == 2 && std::fabs(bodies[1]->x - bodies[0]->x) > 55 * S, "a snowman joins an empty stage, once"); rest(2); check(bodies[1]->umb && bodies[1]->umb->open > .9f, "and opens an umbrella");
        fresh(NIGHT, 1300, 420, "250:20,16,12*0.10;"); check(bodies.size() == 1 && bodies[0]->gone(), "leftovers are restored"); company(); check(bodies.size() == 1, "leftovers count as company"); check(saveBodies() == "250:20.0,16.0,12.0*0.10;", "leftovers are saved"); rest(40); check(bodies[0]->man(), "grows back on a clear night"); shot("regrown");
        auto lose = [&](float speed) { fresh(SUN, 1300, 420, "250:20,16,12;"); pace = speed; rest(40); pace = 1; return 1 - bodies[0]->m; }; float fast = lose(1), slow = lose(1 / 60.f); printf("      40 s in the sun: -%.0f%%, following the real weather: -%.2f%%\n", fast * 100, slow * 100); check(fast > .05f && slow < fast / 20, "melts slowly when following the real weather");
    }
    if (!only.empty() && group("look")) { fresh(FOG, 2560, 420, "430:17,12.5;1500:26,20,15;"); to(X(5), X(5)); rest(9); shot("fog_wide"); run(1.2f, X(900), X(380)); run(1, X(1300), X(330)); shot("fog_wiped"); }
    if (group("text")) {
        struct { const wchar_t *t; bool night; int want; } k[] = {{L"小组件 23°C 局部晴朗", false, SUN}, {L"小组件 23°C 局部晴朗", true, NIGHT}, {L"小组件 3°C 雷阵雨", false, STORM}, {L"小组件 -2°C 小雪", true, SNOW}, {L"小组件 1°C 雨夹雪", false, SNOW}, {L"小组件 18°C 大雨", false, RAIN}, {L"小组件 9°C 大部分多云", true, CLOUD}, {L"小组件 9°C 阴", false, CLOUD}, {L"小组件 6°C 雾", false, FOG}, {L"小组件 6°C 霾", false, FOG}, {L"小组件 12°C 大风", false, WIND}, {L"Widgets 54°F Mostly sunny", false, SUN}, {L"Widgets 40°F Rain showers", false, RAIN}, {L"Widgets 70°F T-storms", false, STORM}, {L"小组件", false, -1}};
        bool ok = true; for (auto &t : k) if (parseWeather(t.t, t.night) != t.want) { ok = false; printf("      wrong: %d vs %d\n", parseWeather(t.t, t.night), t.want); } check(ok, "weather text recognised");
    }
    printf("%d passed, %d failed\n", passes, fails); return fails;
}
