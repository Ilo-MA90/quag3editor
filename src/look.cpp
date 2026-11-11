// Sammy's art and where each piece goes, as measured in the original game (see tools/make_sammy_art.py).
#include "look.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <vector>
#include "sammy_art.inc"
#include <cstring>

int Look::sheet(const char* name) const {
    for (int i = 0; i < kArtSheetCount && i < 48; i++) if (!std::strcmp(kArtSheets[i].name, name)) return i;
    return -1;
}

bool Look::init(SDL_Renderer* ren) {
    r = ren;
    for (int i = 0; i < kArtSheetCount && i < 48; i++) {
        const ArtSheet& a = kArtSheets[i];
        std::vector<Uint8> px((size_t)a.w * a.h * 4);
        size_t o = 0;
        for (unsigned k = 0; k + 4 < a.len && o < px.size(); k += 5)
            for (int n = 0; n < a.rle[k] && o < px.size(); n++) { px[o] = a.rle[k + 1]; px[o + 1] = a.rle[k + 2]; px[o + 2] = a.rle[k + 3]; px[o + 3] = a.rle[k + 4]; o += 4; }
        tex[i] = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, a.w, a.h);
        if (!tex[i]) return false;
        SDL_UpdateTexture(tex[i], nullptr, px.data(), a.w * 4);
        SDL_SetTextureBlendMode(tex[i], SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(tex[i], SDL_ScaleModeNearest);
        tw[i] = a.w; th[i] = a.h;
    }
    screen = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, kLevelW, kLevelH);
    if (!screen) return false;
    SDL_SetTextureScaleMode(screen, SDL_ScaleModeNearest);
    return true;
}

void Look::begin() { SDL_SetRenderTarget(r, screen); SDL_RenderSetScale(r, 1, 1); SDL_RenderSetClipRect(r, nullptr); }
void Look::end() { SDL_SetRenderTarget(r, nullptr); }

void Look::blit(int sheet, int sx, int sy, int w, int h, float dx, float dy, bool flip, Uint8 alpha) {
    if (!tex[sheet]) return;
    SDL_Rect src{sx, sy, w, h};
    SDL_Rect dst{(int)std::lround(dx), (int)std::lround(dy), w, h};
    SDL_SetTextureAlphaMod(tex[sheet], alpha);
    SDL_RenderCopyEx(r, tex[sheet], &src, &dst, 0, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    SDL_SetTextureAlphaMod(tex[sheet], 255);
}

void Look::background(int n) {
    char nm[8]; snprintf(nm, sizeof nm, "bg%d", std::max(1, std::min(10, n)));
    int i = sheet(nm);
    if (i < 0 || !tex[i]) return;
    for (int y = 0; y < kLevelH; y += th[i]) for (int x = 0; x < kLevelW; x += tw[i]) { SDL_Rect d{x, y, tw[i], th[i]}; SDL_RenderCopy(r, tex[i], nullptr, &d); }
}

// Sammy's thin platform: six rows of pixels - black, white, black, two of colour, black - under the walking surface.
// Quagmire 3 floors can slope and curve, so the band follows the floor pixel by pixel.
void Look::floor(const Floor& f) {
    static const SDL_Color red{221, 0, 0, 255}, green{0, 187, 0, 255};
    const SDL_Color c = f.goal ? green : red;
    const SDL_Color rows[6] = {{0, 0, 0, 255}, {255, 255, 255, 255}, {0, 0, 0, 255}, c, c, {0, 0, 0, 255}};
    for (int row = 0; row < 6; row++) {
        SDL_SetRenderDrawColor(r, rows[row].r, rows[row].g, rows[row].b, 255);
        for (auto& sg : f.segs) {
            bool flat = std::fabs(sg.tx) >= std::fabs(sg.ty);
            float nx = sg.ty, ny = -sg.tx;                     // the side Sammy stands on; the band goes the other way
            int ox = flat ? 0 : (nx > 0 ? -row : row), oy = flat ? (ny < 0 ? row : -row) : 0;
            SDL_RenderDrawLine(r, (int)std::floor(sg.x1) + ox, (int)std::floor(sg.y1) + oy, (int)std::floor(sg.x2) + ox, (int)std::floor(sg.y2) + oy);
        }
    }
}

float Look::floorTop(const Level& L, float x, float y, float reach) {
    float best = 1e9f;
    for (auto& F : L.floors) for (auto& s : F.segs) {
        float x1 = std::min(s.x1, s.x2), x2 = std::max(s.x1, s.x2);
        if (x < x1 || x > x2 || std::fabs(s.tx) < 0.2f) continue;
        float yy = s.y1 + (x - s.x1) / s.tx * s.ty;
        if (yy >= y - 6 && yy - y <= reach && yy < best) best = yy;
    }
    return best < 1e8f ? best : y;
}

// Teleporter domes hang 52 px above the floor, as Sammy's do (the robot appears below the start dome).
void Look::startDome(const Level& L) {
    float fy = floorTop(L, L.start.x, L.start.y, 400);
    blit(MISC, 30, 0, 27, 18, L.start.x - 13.5f, fy - 52 - 18);
}
void Look::goalDomes(const Level& L) {
    for (auto& f : L.floors) if (f.goal && f.pts.size() >= 2) {
        float x = (f.pts.front().x + f.pts.back().x) / 2;
        float fy = floorTop(L, x, std::min(f.pts.front().y, f.pts.back().y) - 2, 400);
        blit(MISC, 0, 46, 27, 18, x - 13.5f, fy - 52 - 18);
    }
}
void Look::pad(const Pad& p) { blit(PAD, 0, 0, 42, 12, p.p.x - 21, p.p.y - 12); }

void Look::item(const Item& it, Uint8 a) {
    if (it.type == ITEM_FUEL) blit(ITEMS, 0, 64, 11, 9, it.p.x - 5.5f, it.p.y - 4.5f, false, a);   // Sammy's fuel can
    else blit(MISC, 38, 32, 7, 13, it.p.x - 3.5f, it.p.y - 6.5f, false, a);                          // boost: Sammy's potion bottle for now
}

// Sammy's robot frames on sheet 137 (facing right; the game mirrors them for left), as the original draws them.
struct Frame { short x, y, w, h; };
static const Frame F_STAND{187, 49, 17, 44}, F_FRONT{78, 49, 12, 44}, F_JUMP{114, 4, 12, 43};
static const Frame F_ROLL[3] = {{96, 4, 17, 44}, {78, 4, 17, 44}, {60, 4, 17, 44}};
static const Frame F_START[2] = {{35, 4, 11, 44}, {47, 4, 12, 44}};
static const Frame F_TURN[3] = {{0, 4, 11, 44}, {12, 4, 10, 44}, {23, 4, 11, 44}};
static const Frame F_DUCK[6] = {{99, 94, 12, 42}, {111, 94, 12, 39}, {123, 94, 12, 35}, {135, 94, 12, 30}, {147, 94, 12, 26}, {159, 94, 12, 23}};
static const Frame F_THROW[3] = {{205, 49, 17, 44}, {223, 49, 17, 44}, {241, 49, 17, 44}};
// rotor blades (sheet 186), spinning, with their x offset from the robot's left edge
struct Blade { Frame f; short dx; };
static const Blade B_SPIN[9] = {{{0, 32, 15, 7}, -2}, {{0, 24, 21, 7}, -5}, {{0, 16, 25, 7}, -7}, {{0, 8, 29, 7}, -9}, {{0, 0, 33, 7}, -11},
                                {{0, 40, 29, 7}, -9}, {{4, 48, 25, 7}, -7}, {{8, 56, 21, 7}, -5}, {{14, 64, 15, 7}, -2}};

void Look::sammyStanding(float x, float y, Uint8 a) { blit(ROBOT, F_STAND.x, F_STAND.y, F_STAND.w, F_STAND.h, x - F_STAND.w / 2.0f, y - F_STAND.h, false, a); }

void Look::sammy(const Sammy& s, Uint8 a) {
    if (s.dead) return;
    if (s.hurtT > 0 && (s.t / 3) % 2) a = (Uint8)(a / 2);         // being hurt: flickers
    // Sammy's picture drawn into his box (stretched if they differ, as CopyMask does)
    // (the original draws left-facing pictures from a mirrored copy of the whole sheet, so it is the same picture flipped)
    QR fr = s.fr;
    int sw = fr.r - fr.l, sh = fr.b - fr.t, dw = s.r.r - s.r.l, dh = s.r.b - s.r.t;
    if (sw > 0 && sh > 0 && dw > 0 && dh > 0 && tex[ROBOT]) {
        SDL_Rect src{fr.l, fr.t, sw, sh}, dst{s.r.l, s.r.t, dw, dh};
        SDL_SetTextureAlphaMod(tex[ROBOT], a);
        SDL_RenderCopyEx(r, tex[ROBOT], &src, &dst, 0, nullptr, s.face ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL);
        SDL_SetTextureAlphaMod(tex[ROBOT], 255);
    }
    // the rotor (CODE 3 $1136): blades centred over his (narrowed) box, 6 px above his head; the mast as it rises
    int dl, dr; sammyNarrowing(s, dl, dr);
    int nl = s.r.l + dl, nr = s.r.r + dr, nt = s.r.t;
    if (s.rotor) {
        // the picture drawn is the one before the blade counter moved on: indexed by the counter's new value 20..29
        static const short B[10][5] = {{14, 64, 29, 71, 15}, {16, 32, 25, 39, 9}, {0, 32, 15, 39, 15}, {0, 24, 21, 31, 21}, {0, 16, 25, 23, 25},
                                       {0, 8, 29, 15, 29}, {0, 0, 33, 7, 33}, {0, 40, 29, 47, 29}, {4, 48, 29, 55, 25}, {8, 56, 29, 63, 21}};
        int k = std::max(0, std::min(9, s.rsub - 20)); const short* b = B[k];
        int w = b[4], x = nl - (w - (nr - nl)) / 2;
        blit(ITEMS, b[0], b[1], b[2] - b[0], b[3] - b[1], (float)x, (float)(nt - 6), false, a);
    } else if (s.runfold && s.rsub > 0) {                          // unfolding (1..7) or folding away (17..10)
        int h = s.rsub < 10 ? s.rsub - 1 : s.rsub + 1 - 10;        // (drawn before the counter moved on)
        h = std::max(0, std::min(9, h));
        if (h > 0) blit(ITEMS, 16, 32, 9, h, (float)(nl + 1), (float)(nt - h), false, a);
    }
}

// one piece of an enemy sheet drawn into a box (Sammy's CopyMask: stretched if the sizes differ)
void Look::piece(int sh, const QR& src, const QR& dst, Uint8 a) {
    if (sh < 0 || !tex[sh]) return;
    int sw = src.r - src.l, shh = src.b - src.t, dw = dst.r - dst.l, dh = dst.b - dst.t;
    if (sw <= 0 || shh <= 0 || dw <= 0 || dh <= 0) return;
    SDL_Rect s{src.l, src.t, sw, shh}, d{dst.l, dst.t, dw, dh};
    SDL_SetTextureAlphaMod(tex[sh], a);
    SDL_RenderCopy(r, tex[sh], &s, &d);
    SDL_SetTextureAlphaMod(tex[sh], 255);
}
int Look::foeSheet(int type) const { const EnemyInfo* in = enemyInfo(type == 25 ? 16 : type); return in ? sheet(type == 25 ? "pic214" : in->sheet) : -1; }

// what an enemy leaves in the background (posts, nests, pads, wrecks): drawn behind everything that moves
void Look::foeBack(const Foe& f, Uint8 a) {
    int sh = foeSheet(f.type);
    for (auto& st : f.stamps) piece(sh, st.src, st.dst, a);
    if (f.beam) { SDL_SetRenderDrawColor(r, 252, 243, 5, a);   // QuickDraw yellow (ForeColor 69)
                  SDL_Rect b{f.beamR.l, f.beamR.t, f.beamR.r - f.beamR.l, f.beamR.b - f.beamR.t}; SDL_RenderFillRect(r, &b); }
}
void Look::foe(const Foe& f, Uint8 a) {
    int sh = foeSheet(f.type);
    if (f.visible()) piece(sh, f.f, f.r, a);
    if (f.yOn) piece(sh, f.yf, f.yr, a);
    if (f.xOn) piece(sh, f.xf, f.xr, a);
}
// an enemy in the editor: exactly as it looks on its first tick in the game
void Look::enemy(const Enemy& e, const std::vector<Plat>& plats, Uint8 a) {
    Foe f = makeFoe(e, 2, plats);
    FoeWorld w; int hp = 131, gas = 0, lives = 3, ammo = 10; long score = 0;
    std::vector<RockView> none; std::vector<Foe> one;
    w.sam = mkRect(-500, -500, -483, -456); w.health = &hp; w.score = &score; w.gas = &gas; w.lives = &lives; w.ammo = &ammo;
    w.sState = 1; w.plats = &plats; w.rocks = &none; w.foes = &one; w.rng = 1;
    stepFoe(f, w);
    foeBack(f, a);
    bool onScreen = f.r.b > 0 && f.r.r > 0 && f.r.l < kLevelW && f.r.t < kLevelH;
    if (f.visible() && f.f.r > f.f.l && f.r.r > f.r.l && onScreen) { foe(f, a); return; }
    const EnemyInfo* in = enemyInfo(e.type); if (!in) return;   // not showing yet on its first tick: show its picture faintly
    QR box = placedBox(e);
    if (e.type == 24) box = mkRect((int)e.x, (int)e.y, (int)e.x + 40, (int)e.y + 8);
    if (e.type == 4 || e.type == 11 || e.type == 13) return;     // their posts / base / pad are already drawn
    piece(foeSheet(e.type), mkRect(in->fx, in->fy, in->fx + in->fw, in->fy + in->fh), mkRect(box.l, box.t, box.l + in->fw, box.t + in->fh), (e.type == 21 || e.type == 24) ? a : (Uint8)(a / 2));
}
// items dropped by enemies (Sammy's item pictures are in the platform tile set)
void Look::drops(const Sammy& s) {
    int sh = sheet("tiles1");
    for (auto& d : s.drops) {
        if (!d.on) continue;
        QR src;
        switch (d.type) {
        case 1: case 6: case 7: case 8: src = mkRect(107, 0, 112, 14); break;
        case 2: case 9: case 10: case 11: src = mkRect(113, 0, 118, 14); break;
        case 3: src = mkRect(107, 14, 117, 20); break;
        case 4: src = mkRect(107, 21, 117, 26); break;
        case 5: src = mkRect(107, 26, 117, 29); break;
        case 12: { QR b = dropBox(12, d.x, d.y); blit(ITEMS, 0, 64, 11, 9, b.l, b.t); continue; }
        default: { QR b = dropBox(13, d.x, d.y); blit(MISC, 38, 32, 7, 13, b.l, b.t); continue; }
        }
        QR b = dropBox(d.type, d.x, d.y);                              // Sammy places it by its left edge, on the floor
        int w = src.r - src.l, h = src.b - src.t, x = b.l, y = b.b - h;
        piece(sh, src, mkRect(x, y, x + w, y + h));
    }
}
void Look::enemyIcon(int type, float x, float y, float w, float h) {
    const EnemyInfo* in = enemyInfo(type); if (!in) return;
    int sh = sheet(in->sheet); if (sh < 0) return;
    float k = std::min(w / in->fw, h / in->fh); k = k >= 1 ? std::floor(std::min(k, 3.0f)) : k;
    SDL_Rect src{in->fx, in->fy, in->fw, in->fh};
    SDL_FRect dst{x + (w - in->fw * k) / 2, y + (h - in->fh * k) / 2, in->fw * k, in->fh * k};
    SDL_RenderCopyF(r, tex[sh], &src, &dst);
}
void Look::rocks(const Sammy& s) { for (auto& sh : s.shots) blit(MISC, 0, 0, 4, 4, sh.x - 2, sh.y - 2); }

// Sammy's status bar at y 396: health (red, x 75-139), gas (green from x 153, 1 px per 10 gas), lives, rocks (10 dots).
void Look::hud(const Sammy* s) {
    blit(HUD, 0, 0, 640, 52, 0, 396);
    { SDL_Rect box{75, 409, 65, 15}; SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderFillRect(r, &box); }
    int hpw = s ? std::max(0, s->health) * 65 / kHealthMax : 65;
    if (hpw > 0) { SDL_Rect hp{75, 409, hpw, 15}; SDL_SetRenderDrawColor(r, 255, 0, 0, 255); SDL_RenderFillRect(r, &hp); }
    int gas = s ? s->gas : 0;
    { SDL_Rect box{153, 409, 66, 15}; SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderFillRect(r, &box); }   // empty gas box is black
    if (gas > 0) { SDL_Rect g{153, 409, std::min(66, gas / 10), 15}; SDL_SetRenderDrawColor(r, 0, 255, 0, 255); SDL_RenderFillRect(r, &g); }
    for (int i = 0; i < (s ? std::min(3, s->lives) : 3); i++) blit(MISC, 4, 0, 25, 32, 240.0f + 30 * i, 406);
    int ammo = s ? s->ammo : kAmmoStart;
    for (int i = 0; i < std::min(10, ammo); i++) blit(MISC, 0, 0, 4, 4, 379.0f + 12 * (i % 5), 414.0f + 10 * (i / 5));
}
