// Quagmire 3 - Sammy's own movement, translated from the original game's code.
//
// Sammy is a box (r) with a picture (fr, a frame of the robot sheet) and a state machine (st, sub) that runs
// 30 times a second (CODE 6 $41FC). Every picture change moves the box's edges by set amounts (CODE 6 $7280,
// here SFR), given for facing right and mirrored for facing left. Keys only switch states (CODE 2 $6CEE-$7126,
// polled by CODE 5 $665E); the states do the moving. Platforms are flat and one-way: Sammy lands on them from
// above and rolls off their ends (CODE 2 $624C edge check, $6480 landing).
//
// Quagmire 3's additions, which do nothing on flat ground without the boost (so there Sammy plays exactly as
// in the original): floors may slope or curve (Sammy's feet follow the surface), downhill builds speed and uphill
// costs it, the boost item gives top speed, a fast Sammy flies off the end of a floor instead of stopping at the
// edge, and a jump pressed just after rolling off an edge still counts.
#include "world.h"
#include <algorithm>
#include <cmath>

static const QR kStand = mkRect(78, 49, 90, 93);

// CODE 6 $7280: set the picture, move the box's edges (deltas for facing right, mirrored for left), next sub-state
static void SFR(Sammy& s, int next, int l, int t, int r, int b, int dl, int dt, int dr, int db) {
    if (s.face == 0) { int a = dl; dl = -dr; dr = -a; }
    s.fr = mkRect(l, t, r, b);
    s.r.l += dl; s.r.t += dt; s.r.r += dr; s.r.b += db;
    s.sub = next;
}
static void SFR(Sammy& s, int next, const QR& f, int dl, int dt, int dr, int db) { SFR(s, next, f.l, f.t, f.r, f.b, dl, dt, dr, db); }
static bool sect(const QR& a, const QR& b) { return std::max(a.l, b.l) < std::min(a.r, b.r) && std::max(a.t, b.t) < std::min(a.b, b.b); }
static int roundHalfUp(float x) { int t = (int)x; if (x - (float)t >= 0.5f) t++; return t; }
static int arcDy(int t) {                                        // Sammy: round(0.2 * 4 * t) - 6 px per tick
    if (t < 1) return (int)std::floor(0.8 * t + 0.5) - 6;          // (Quagmire 3: faster launches off steep ramps)
    return roundHalfUp((float)((double)0.2f * 4 * t)) - 6;
}

// ---------- floors as Sammy's platforms ----------
static bool floorSpan(const Floor& F, int& l, int& r) {
    if (F.pts.size() < 2) return false;
    float a = F.pts[0].x, b = a;
    for (auto& p : F.pts) { a = std::min(a, p.x); b = std::max(b, p.x); }
    l = (int)std::lround(a); r = (int)std::lround(b);
    return true;
}
static bool floorY(const Floor& F, float x, int& y) {          // the floor's top surface at x (the highest if it folds back)
    bool got = false; float best = 0;
    for (auto& g : F.segs) {
        float x1 = std::min(g.x1, g.x2), x2 = std::max(g.x1, g.x2);
        if (x < x1 - 0.01f || x > x2 + 0.01f) continue;
        float yy = std::fabs(g.x2 - g.x1) < 1e-3f ? std::min(g.y1, g.y2) : g.y1 + (x - g.x1) / (g.x2 - g.x1) * (g.y2 - g.y1);
        if (!got || yy < best) { best = yy; got = true; }
    }
    if (got) y = (int)std::lround(best);
    return got;
}
static int cxOf(const QR& r) { return (r.l + r.r) / 2; }
static bool platY(const Level& L, int f, int x, int& y) {     // surface of floor f under x, x kept on the floor
    if (f < 0 || f >= (int)L.floors.size()) return false;
    int l, r; if (!floorSpan(L.floors[f], l, r)) return false;
    return floorY(L.floors[f], (float)std::max(l, std::min(r, x)), y);
}

// CODE 2 $5B80: aiming or throwing, his box is narrower in front (by the arm's height); rolling (from the 3rd
// picture) or jumping, 6 px narrower at the back
static QR narrowed(const Sammy& s, QR q) {
    if (s.st == 13 || s.st == 14) {
        int b = s.aim, d = (b >= 4 && b <= 7) || (b >= 12 && b <= 14) ? 4 : (b >= 8 && b <= 11) ? 6 : 0;
        if (s.face == 0) q.l += d; else q.r -= d;
    }
    if ((s.st == 5 && s.sub >= 3) || s.st == 11) { if (s.face == 0) q.r -= 6; else q.l += 6; }
    return q;
}

void sammyNarrowing(const Sammy& s, int& dl, int& dr) { QR z = mkRect(0, 0, 0, 0), n = narrowed(s, z); dl = n.l; dr = n.r; }

// CODE 2 $624C: has Sammy rolled off the end of his platform? (never while the rotor is up)
static bool offEdge(const Level& L, const Sammy& s) {
    if (s.rotor) return false;
    if (!s.onPlat || s.plat < 0) return true;
    int l, r, y; if (!floorSpan(L.floors[s.plat], l, r) || !platY(L, s.plat, cxOf(s.r), y)) return true;
    QR band = mkRect(l, y, r, y + 5), feet = mkRect(s.r.l + 2, s.r.b - 8, s.r.r - 2, s.r.b + 2);
    if (sect(band, feet)) return false;
    // Quagmire 3: on a slope the floor under his wheel may sit a little lower or higher; he follows it unless it
    // falls away faster than he can (steeper than about 55 degrees for his speed). Flat floors never get here.
    int cx = cxOf(s.r);
    if (cx >= l && cx <= r) { int drop = y - s.r.b, can = (int)std::ceil(4 * s.mult * 1.5f) + 2; if (drop >= -8 && drop <= can) return false; }
    return true;
}

// CODE 2 $6480: has Sammy, coming down, crossed the top of a platform? Lands on it.
static bool landed(const Level& L, Sammy& s) {
    QR feet = narrowed(s, mkRect(s.r.l + 2, s.r.b - 8, s.r.r - 2, s.r.b));
    int best = -1, by = 0;
    for (size_t i = 0; i < L.floors.size(); i++) {               // every platform in turn: the last one crossed wins
        int l, r, y; if (!floorSpan(L.floors[i], l, r)) continue;
        if (!(feet.r > l && feet.l < r)) continue;
        if (!floorY(L.floors[i], (float)std::max(l, std::min(r, cxOf(s.r))), y)) continue;
        if (s.pr.b < y && s.r.b >= y) { best = (int)i; by = y; }
    }
    if (best < 0) return false;
    s.onPlat = true; s.plat = best;
    s.r.b = (short)by; s.r.t = (short)(by - 44);
    return true;
}

// CODE 2 $6018: flying up with the rotor, his head can't pass up through a platform (12 px thick)
static void rotorCeiling(const Level& L, Sammy& s) {
    for (size_t i = 0; i < L.floors.size(); i++) {
        int l, r, y; if (!floorSpan(L.floors[i], l, r) || !floorY(L.floors[i], (float)std::max(l, std::min(r, cxOf(s.r))), y)) continue;
        QR h = narrowed(s, mkRect(s.r.l, s.r.t, s.r.r, s.r.t + 8));
        if (h.r > l && h.l < r && s.pr.t > y + 12 && s.r.t <= y + 12) { s.r.t += 1; s.r.b += 1; }
    }
}
// CODE 2 $5E9C: sinking with the rotor, he stops on top of a platform (the rotor stays up)
static void rotorFloor(const Level& L, Sammy& s) {
    for (size_t i = 0; i < L.floors.size(); i++) {
        int l, r, y; if (!floorSpan(L.floors[i], l, r) || !floorY(L.floors[i], (float)std::max(l, std::min(r, cxOf(s.r))), y)) continue;
        QR f = narrowed(s, mkRect(s.r.l, s.r.b - 8, s.r.r, s.r.b));
        if (f.r > l && f.l < r && s.pr.b < y + 1 && s.r.b >= y + 1) { int h = s.r.b - s.r.t; s.r.b = (short)y; s.r.t = (short)(y - h); }
    }
}

// Quagmire 3: on a sloping floor Sammy's wheel follows the surface. A step up of more than 8 px (or, when he
// moves faster, steeper than about 45 degrees) is a wall.
static bool followFloor(const Level& L, Sammy& s, int moved = 0) {
    if (!s.onPlat || s.rotor || s.plat < 0) return true;
    int l, r, y; if (!floorSpan(L.floors[s.plat], l, r)) return true;
    int cx = cxOf(s.r);
    if (cx < l || cx > r || !floorY(L.floors[s.plat], (float)cx, y)) return true;
    if (y < s.r.b - std::max(8, std::abs(moved) + 2)) return false;
    int h = s.r.b - s.r.t; s.r.b = (short)y; s.r.t = (short)(y - h);
    return true;
}
static float slopeAt(const Level& L, const Sammy& s);
// Quagmire 3: landing on a floor that slopes down the way he faces turns the fall into speed (and doesn't hurt)
static bool rampLanding(const Level& L, Sammy& s, const Params& P) {
    float uy = slopeAt(L, s);
    if (uy < 0.15f) return false;
    float m = 1 + std::max(0, s.lastDy) * uy * 0.08f;
    s.mult = std::min(P.maxMult, std::max(s.mult, m));
    return true;
}
static float slopeAt(const Level& L, const Sammy& s) {         // downhill amount in the direction Sammy faces (+ down, - up)
    if (!s.onPlat || s.plat < 0) return 0;
    float x = (float)cxOf(s.r);
    { int l, r; if (floorSpan(L.floors[s.plat], l, r)) x = std::max((float)l + 0.5f, std::min((float)r - 0.5f, x)); }   // past an end: the end's slope
    for (auto& g : L.floors[s.plat].segs) {
        float x1 = std::min(g.x1, g.x2), x2 = std::max(g.x1, g.x2);
        if (x < x1 || x > x2 || g.len < 1e-3f) continue;
        float ty = (g.x2 >= g.x1 ? g.ty : -g.ty);               // y change per unit length going right
        return ty * (s.face ? 1.0f : -1.0f);
    }
    return 0;
}

// ---------- Quagmire 3's speed: a multiple of Sammy's 4 px a tick, built on hills and by the boost ----------
static void updateSpeed(const Level& L, Sammy& s, const Params& P) {
    float sp = kBase * s.mult;                                   // px a frame, as in the Physics Lab
    const float M = kBase * P.maxMult, taper = (M - kBase) / std::max(1.0f, P.taperSec * 60);
    float uy = slopeAt(L, s), steep = std::min(1.0f, std::fabs(uy) / 0.7071f);
    for (int k = 0; k < 2; k++) {                                // two frames a tick
        if (s.boost > 0) { sp = M; continue; }
        if (uy > 0.02f) sp = std::max(sp, kBase) + P.gain * steep;
        else if (uy < -0.02f) { float slow = kBase * (1 - (P.uphillSlow / 100) * steep); sp = sp > slow ? std::max(slow, sp - P.climbDrain * steep - taper) : slow; }
        else sp = sp > kBase ? std::max(kBase, sp - taper) : kBase;
        sp = std::min(sp, M);
    }
    s.mult = sp / kBase;
}
static int rollStep(Sammy& s) {                                  // Sammy's 4 px, scaled by the speed (exactly 4 at base speed)
    if (std::fabs(s.mult - 1.0f) < 1e-4f) { s.fracX = 0; return 4; }
    s.fracX += 4 * s.mult; int d = (int)std::floor(s.fracX); s.fracX -= d; return d;
}

// Quagmire 3: the point in Sammy's arc that matches leaving the floor at its angle and speed (7 = level: dy 0)
static int launchJt(const Level& L, const Sammy& s) {
    float uy = slopeAt(L, s), tn = uy / std::sqrt(std::max(0.05f, 1 - uy * uy));
    float dy0 = tn * 4 * s.mult; int jt = 7;
    for (int k = -12; k <= 7; k++) if (std::fabs(arcDy(k) - dy0) < std::fabs(arcDy(jt) - dy0)) jt = k;
    return jt;
}

// ---------- the keys (CODE 2 $6CEE-$7126), polled once a tick ----------
// A jump starts 6 steps earlier in the arc than rolling off level would (jt 1, as in Sammy); off a rising ramp, earlier still
static void startJump(const Level& L, Sammy& s) { s.st = 11; s.sub = 1; s.jumped = true; s.jumpJt = std::min(1, launchJt(L, s) - 6); }
static void keyJump(const Level& L, Sammy& s, const Params& P) {                // CODE 2 $7034
    if (s.rotor) return;
    if (s.st == 0) { s.st = 7; s.sub = 1; return; }
    if (s.st == 5 && !offEdge(L, s)) {
        if (s.sub > 4) startJump(L, s); else s.jumpBuf = true;
        return;
    }
    // Quagmire 3: a jump just after rolling off an edge (or flying off a fast floor's end) still counts
    int grace = (int)std::ceil(P.coyote / 2);                    // 0 in the physics settings: none, exactly as Sammy
    if (grace > 0 && s.edgeT <= grace && (s.st == 6 || (s.st == 11 && s.launched))) { s.launched = false; startJump(L, s); }
}
static void keyLeftRight(Sammy& s, int want) {                    // CODE 2 $6E58 (left) / $6EEA (right)
    if (!s.onPlat && !s.rotor) return;                           // Sammy needs to be standing (or flying with the rotor)
    if (s.st != 0) return;
    if ((want < 0 && s.face == 1) || (want > 0 && s.face == 0)) { s.held = true; s.st = want < 0 ? 3 : 4; s.sub = 1; }
    else { s.st = 5; s.sub = 1; s.held = true; }
}
static void keyRelease(Sammy& s) {                                // CODE 2 $6CEE / $6D1C
    s.held = false;
    if (!s.jumpBuf && s.st == 5) s.st = 6;
}

// ---------- the aim (CODE 5 $633A): while aiming, the arm follows the pointer one step a tick ----------
static int aimGroup(int band) { return band <= 3 ? 1 : band <= 7 ? 2 : band <= 11 ? 3 : band <= 14 ? 4 : 5; }

// ---------- the state machine (CODE 6 $41FC) ----------
static void states(const Level& L, Sammy& s, const Params& P) {
    if (s.st == 0 && s.ammo > 0) { s.st = 12; s.sub = 1; }       // CODE 2 $7A28: standing with rocks, Sammy raises his arm
    static const short throwX[5][7] = {{151, 163, 175, 163, 151, 139, 11}, {339, 355, 371, 355, 339, 323, 15},
                                       {205, 223, 241, 223, 205, 187, 17}, {275, 291, 307, 291, 275, 259, 15}, {103, 115, 127, 115, 103, 91, 11}};
    static const short aimX[5] = {139, 323, 187, 259, 91}, aimW[5] = {11, 15, 17, 15, 11};
    const int g = aimGroup(s.aim) - 1;
    switch (s.st) {
    case 0:                                                       // standing (no rocks): looks round now and then
        switch (s.sub) {
        case 1: SFR(s, 2, kStand, 0, 0, 0, 0); break;
        case 2: SFR(s, 3, 0, 49, 12, 93, 0, 0, 0, 0); break;
        case 3: SFR(s, 4, 13, 49, 25, 93, 0, 0, 0, 0); break;
        case 4: SFR(s, 5, 26, 49, 38, 93, 0, 0, 0, 0); break;
        case 5: SFR(s, 6, 39, 49, 51, 93, 0, 0, 0, 0); break;
        case 6: SFR(s, 7, 52, 49, 64, 93, 0, 0, 0, 0); break;
        case 7: SFR(s, 8, 65, 49, 77, 93, 0, 0, 0, 0); break;
        case 8: SFR(s, 9, kStand, 0, 0, 0, 0); break;
        case 36: SFR(s, 1, kStand, 0, 0, 0, 0); break;
        default: if (s.sub >= 9 && s.sub <= 35) SFR(s, s.sub + 1, kStand, 0, 0, 0, 0); else { SFR(s, 1, kStand, 0, 0, 0, 0); } break;
        }
        if (s.dieFlag) { s.st = 30; s.sub = 1; }                  // standing at last: now he dies
        break;
    case 1: {                                                     // appearing (CODE 6 $56D0): one more line of him a tick
        int k = s.sub;
        SFR(s, k + 1, 78, 93 - k, 90, 93, 0, -1, 0, 0);
        if (s.sub > 43) { s.fr.t = s.fr.b - 44; s.r.t = s.r.b - 44; }
        if (s.sub == 44) { s.st = 0; s.sub = 1; }
        break;
    }
    case 30:                                                      // dying (CODE 6 $4D5E): falls apart, then a life is lost
        switch (s.sub) {
        case 1: SFR(s, 2, 255, 0, 267, 46, 0, -2, 0, 0); break;
        case 2: SFR(s, 3, 268, 0, 280, 48, 0, -2, 0, 0); break;
        case 3: SFR(s, 4, 255, 0, 267, 46, 0, 2, 0, 0); break;
        case 4: SFR(s, 5, 281, 0, 295, 45, 0, 1, 2, 0); break;
        case 5: SFR(s, 6, 296, 0, 311, 39, 0, 6, 1, 0); break;
        case 6: SFR(s, 7, 312, 0, 328, 28, 0, 11, 1, 0); break;
        case 7: SFR(s, 8, 329, 0, 345, 21, 0, 7, 0, 0); break;
        case 8: SFR(s, 9, 329, 22, 345, 39, 0, 4, 0, 0); break;
        case 9: SFR(s, 10, 312, 29, 328, 46, 0, 0, 0, 0); break;
        case 21: s.lifeLost = true; break;
        default:
            if (s.sub >= 10 && s.sub <= 20) SFR(s, s.sub + 1, 312, 29, 328, 46, 0, 0, 0, 0);
            else { SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; }
            break;
        }
        break;
    case 45: {                                                    // bending down to pick something up (CODE 6 $4644)
        static const short px[] = {0, 0, 11, 22, 33, 44, 55, 66, 77, 88};      // pictures for subs 2..10 (x of a 11 px frame)
        int k = s.sub;
        if (k == 1) SFR(s, 2, 91, 49, 102, 93, 0, 0, -1, 0);
        else if (k >= 2 && k <= 10) SFR(s, k + 1, px[k - 1], 94, px[k - 1] + 11, 138, 0, 0, 0, 0);
        else if (k == 11) { SFR(s, 12, 77, 94, 88, 138, 0, 0, 0, 0); s.pickNow = true; }   // the item is taken now
        else if (k >= 12 && k <= 18) { int x = 66 - (k - 12) * 11; SFR(s, k + 1, x, 94, x + 11, 138, 0, 0, 0, 0); }
        else if (k == 19) SFR(s, 20, 91, 49, 102, 93, 0, 0, 0, 0);
        else if (k == 20) { SFR(s, 1, kStand, 0, 0, 1, 0); s.st = 0; }
        else { SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; }
        break;
    }
    case 3: case 4:                                               // turning round
        switch (s.sub) {
        case 1: SFR(s, 2, 0, 4, 11, 48, 0, 0, -1, 0); break;
        case 2: SFR(s, 3, 12, 4, 22, 48, 0, 0, -1, 0); break;
        case 3: SFR(s, 4, 23, 4, 34, 48, -1, 0, 0, 0); break;
        case 4: SFR(s, 5, 12, 4, 22, 48, 1, 0, 0, 0); s.face = s.face ? 0 : 1; break;
        case 5: SFR(s, 6, 0, 4, 11, 48, 0, 0, 1, 0); break;
        case 6: SFR(s, 1, kStand, 0, 0, 1, 0); s.st = s.held ? 5 : 0; break;
        default: SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; break;
        }
        break;
    case 5: {                                                     // rolling
        int d;
        switch (s.sub) {
        case 1: SFR(s, 2, 35, 4, 46, 48, 0, 0, -1, 0); break;
        case 2: SFR(s, 3, 47, 4, 59, 48, -1, 0, 0, 0); break;
        case 3: SFR(s, 4, 96, 4, 113, 48, -4, 0, 1, 0); break;
        case 4: SFR(s, 5, 78, 4, 95, 48, 2, 0, 2, 0); break;
        case 5: updateSpeed(L, s, P); d = rollStep(s); SFR(s, 6, 60, 4, 77, 48, d, 0, d, 0);
                if (s.jumpBuf) { s.jumpBuf = false; if (s.kJump) keyJump(L, s, P); }   // (only if the key is still down)
                break;
        case 6: updateSpeed(L, s, P); d = rollStep(s); SFR(s, 7, 60, 4, 77, 48, d, 0, d, 0); break;
        case 7: updateSpeed(L, s, P); d = rollStep(s); SFR(s, 8, 78, 4, 95, 48, d, 0, d, 0); break;
        case 8: updateSpeed(L, s, P); d = rollStep(s); SFR(s, 6, 96, 4, 113, 48, d, 0, d, 0); break;
        default: SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; break;
        }
        if (s.st == 11) break;                                    // (a buffered jump took off)
        {
            bool edge = offEdge(L, s);
            if (edge) s.edgeT = 0;
            if (edge && s.st == 5 && s.mult > 1.05f) {           // Quagmire 3: fast enough to fly off the end
                // leaves the floor at its angle: a ramp's lip throws him up, a level end sends him straight on
                s.st = 11; s.sub = 10; s.jt = launchJt(L, s); s.launched = true; s.jumped = false;
                break;
            }
            if (edge || s.dieFlag) s.st = 6;                      // Sammy: stops at the edge (or to die), then drops
            if (!s.kLeft && !s.kRight) keyRelease(s);             // neither way held: he stops (CODE 6 $5BEE)
        }
        break;
    }
    case 6:                                                       // stopping
        if (s.sub > 6) s.sub = 6;
        switch (s.sub) {
        case 6: SFR(s, 5, 78, 4, 95, 48, 2, 0, 2, 0); break;
        case 5: SFR(s, 4, 96, 4, 113, 48, 1, 0, 1, 0); break;
        case 4: SFR(s, 3, 47, 4, 59, 48, 4, 0, -1, 0); break;
        case 3: SFR(s, 2, 35, 4, 46, 48, 1, 0, 0, 0); break;
        case 2: SFR(s, 1, kStand, 0, 0, 1, 0); s.st = 0; if (offEdge(L, s)) s.st = 10; break;
        default: SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; break;
        }
        s.mult = 1; s.fracX = 0;
        break;
    case 7:                                                       // jumping straight up
        if (s.sub == 1) { s.sub = 10; s.jt = 1; s.sounds.push_back(426); }
        if (s.sub == 10) {
            int dy = arcDy(s.jt);
            SFR(s, 10, kStand, 0, dy, 0, dy);
            s.jt++; s.lastDy = s.r.b - s.pr.b;
            if (landed(L, s)) { s.sub = 11; s.jt = rampLanding(L, s, P) ? 0 : s.lastDy; }
            if (s.r.t > kLevelH) { s.sub = 3; s.st = 10; s.sounds.push_back(413); }
        } else if (s.sub == 11) {
            if (s.jt > 12) s.health -= 6 * s.jt;
            SFR(s, 16, 114, 4, 126, 47, 0, 1, 0, 0);
        } else if (s.sub == 16) { s.st = 0; SFR(s, 1, kStand, 0, -1, 0, 0); s.held = false; }
        else { SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; }
        break;
    case 10:                                                      // falling (rolled off an edge)
        if (s.sub == 1) { if (s.health > -1) s.dieFlag = false; s.jt = 10; SFR(s, 2, kStand, 0, 0, 0, 0); }
        else if (s.sub == 2) {
            int dy = arcDy(s.jt);
            SFR(s, 2, kStand, 0, dy, 0, dy);
            s.jt++; s.lastDy = s.r.b - s.pr.b;
            if (landed(L, s)) {
                bool ramp = rampLanding(L, s, P);
                s.held = false; s.st = 7; s.sub = 11; s.jt = ramp ? 0 : s.lastDy;
            }
            else if (s.r.t > kLevelH) { s.sub = 3; s.sounds.push_back(413); }
        } else if (s.sub == 3) {                                  // fallen off the screen: health drains away
            s.dieFlag = true; s.health -= 7; SFR(s, 3, kStand, 0, 0, 0, 0);
            if (s.health <= 0) s.sub = 11;
        } else if (s.sub == 11) s.lifeLost = true;                // then a life is lost
        else { SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; }
        break;
    case 11:                                                      // jumping from a roll
        if (s.sub == 1) { s.sub = 10; s.jt = s.jumpJt; s.sounds.push_back(426); }
        if (s.sub == 10) {
            int d = rollStep(s), dy = arcDy(s.jt);
            SFR(s, 10, 60, 4, 77, 48, d, dy, d, dy);
            s.jt++; s.lastDy = s.r.b - s.pr.b;
            if (landed(L, s)) {
                s.sub = 11; s.launched = false;
                if (!rampLanding(L, s, P) && s.jt - 6 > 21) s.health -= (s.jt - 6) * 3;
            }
            if (s.r.t > kLevelH) { s.sub = 3; s.st = 10; s.sounds.push_back(413); }
        } else if (s.sub == 11) SFR(s, 16, 153, 4, 170, 47, 3, 1, 3, 0);
        else if (s.sub == 16) {
            if (s.held) { SFR(s, 10, 60, 4, 77, 48, 4, -1, 4, 0); s.sub = 6; s.st = 5; s.jumpBuf = false; }
            else { SFR(s, 16, 60, 4, 77, 48, 4, -1, 4, 0); s.st = 6; }
        } else { SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; }
        break;
    case 12: {                                                    // raising the arm to aim
        static const short dr[5] = {-1, 3, 5, 3, -1};
        SFR(s, 1, aimX[g], 49, aimX[g] + aimW[g], 93, 0, 0, dr[g], 0); s.st = 13; s.prevAimGroup = g;
        break;
    }
    case 13: SFR(s, 1, aimX[g], 49, aimX[g] + aimW[g], 93, 0, 0, 0, 0); break;   // aiming
    case 14: {                                                    // throwing
        int k = std::max(1, std::min(6, (int)s.sub));
        SFR(s, k + 1, throwX[g][k - 1], 49, throwX[g][k - 1] + throwX[g][6], 93, 0, 0, 0, 0);
        if (s.sub == 4) s.sounds.push_back(427);
        if (s.sub == 7) {
            s.sub = 1; s.st = 13;
            s.throwNow = true;                                   // CODE 2 $755E: the rock leaves his hand
            if (s.ammo <= 1) s.st = 15;                          // (the rock is counted off when it is thrown)
        }
        break;
    }
    case 15: {                                                    // lowering the arm
        static const short dr[5] = {1, -3, -5, -3, 1};
        SFR(s, 1, kStand, 0, 0, dr[g], 0); s.st = 0;
        break;
    }
    case 16: case 17: {                                           // the arm moves to the next aim
        static const short up[5] = {-4, -2, 2, 4, 0}, down[5] = {0, 4, 2, -2, -4};
        SFR(s, 1, aimX[g], 49, aimX[g] + aimW[g], 93, 0, 0, s.st == 16 ? up[g] : down[g], 0); s.st = 13;
        break;
    }
    case 40:                                                      // ducking
        switch (s.sub) {
        case 1: SFR(s, 2, 99, 94, 111, 136, 0, 2, 0, 0); break;
        case 2: SFR(s, 3, 111, 94, 123, 133, 0, 3, 0, 0); break;
        case 3: SFR(s, 4, 123, 94, 135, 129, 0, 4, 0, 0); break;
        case 4: SFR(s, 5, 135, 94, 147, 124, 0, 5, 0, 0); break;
        case 5: SFR(s, 6, 147, 94, 159, 120, 0, 4, 0, 0); break;
        case 6: SFR(s, 7, 159, 94, 171, 117, 0, 3, 0, 0); break;
        case 7: SFR(s, 7, 159, 94, 171, 117, 0, 0, 0, 0); if (s.health <= 0) s.st = 41; break;
        default: SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; break;
        }
        break;
    case 41:                                                      // standing up again
        switch (s.sub) {
        case 2: SFR(s, 1, kStand, 0, -2, 0, 0); s.st = 0; break;
        case 3: SFR(s, 2, 99, 94, 111, 136, 0, -3, 0, 0); break;
        case 4: SFR(s, 3, 111, 94, 123, 133, 0, -4, 0, 0); break;
        case 5: SFR(s, 4, 123, 94, 135, 129, 0, -5, 0, 0); break;
        case 6: SFR(s, 5, 135, 94, 147, 124, 0, -4, 0, 0); break;
        case 7: SFR(s, 6, 147, 94, 159, 120, 0, -3, 0, 0); break;
        default: SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; break;
        }
        break;
    case 46:                                                      // no gas for the rotor: a shrug
        switch (s.sub) {
        case 1: SFR(s, 2, 255, 0, 267, 46, 0, -2, 0, 0); break;
        case 2: SFR(s, 3, 268, 0, 280, 48, 0, -2, 0, 0); break;
        case 3: SFR(s, 4, 255, 0, 267, 46, 0, 2, 0, 0); break;
        case 4: SFR(s, 1, kStand, 0, 2, 0, 0); s.st = 0; break;
        default: SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; break;
        }
        break;
    default: SFR(s, 1, kStand, 0, 0, 0, 0); s.st = 0; break;
    }
}

// ---------- the rotor (CODE 3 $1136 and the keys): unfolds from standing, flies Sammy, uses gas ----------
static void rotorTick(Sammy& s) {
    if (s.rotor) {
        s.rsub = s.rsub >= 29 ? 20 : s.rsub + 1;                 // the blades: pictures 20..29 round and round
        if (s.rsub == 25) { s.gas -= 2; s.sounds.push_back(460); }
        if (s.gas <= 0) s.rst = 10;
        if ((s.rsub == 21 && s.rst == 10) || s.st == 30) {       // folds away (or he died): Sammy falls
            s.rotor = false; s.rsub = 17; s.events |= EV_ROTOR_OFF;
            if (s.face == 0) s.r.l = s.r.r - 12; else s.r.r = s.r.l + 12;
            s.r.t -= 1; s.r.b -= 1;
            s.st = 10; s.sub = 1;
        }
    } else if (s.runfold) {                                      // unfolding (1..7) or folding (17..10)
        if (s.rsub < 10) s.rsub++; else s.rsub--;
        if (s.rsub == 7) { s.rotor = true; s.rsub = 20; s.events |= EV_ROTOR_ON; }
        else if (s.rsub == 10) { s.runfold = false; s.rsub = 0; }
    }
}
static void keyExtra(Sammy& s) {                                  // CODE 2 $7126 (the "extra" key, Q)
    if (s.st != 0) return;
    // standing over an item: bend down and pick it up
    if (s.health > 0) {
        QR zone = mkRect(s.r.l + 5, s.r.b - 60, s.r.r - 5, s.r.b);
        for (size_t i = 0; i < s.pickable.size(); i++)
            if (s.pickable[i].r > s.pickable[i].l && sect(s.pickable[i], zone)) { s.st = 45; s.sub = 1; s.pickItem = (int)i; return; }
    }
    // the rotor: unfold it (with more than 6 gas), or fold it away
    if (!s.runfold && s.gas > 6) { s.runfold = true; s.rotor = false; s.rsub = 1; s.rst = 2; return; }
    if (s.runfold && s.rotor) { s.rst = 10; return; }
    if (!s.runfold) { s.st = 46; s.sub = 1; }                    // no gas: a shrug
}

// CODE 6 $4196: out of health, he dies as soon as he is standing (or straight away if he is)
static void deathCheck(Sammy& s) {
    if (s.health <= 0 && !s.dieFlag) {
        s.dieFlag = true;
        if (s.st == 0) { s.st = 30; s.sub = 1; s.sounds.push_back(410); }
        if (s.st == 40) s.st = 41;
    }
    if (s.st == 0 && s.dieFlag) { s.st = 30; s.sounds.push_back(410); }
}

static void syncOld(Sammy& s);
// one of Sammy's ticks (30 a second), in the original's order (CODE 5 $6B96)
void sammyTick(const Level& L, Sammy& s, const Params& P, const Input& in) {
    s.pr = s.r;                                                   // where he was last drawn
    s.throwNow = false; s.lifeLost = false; s.pickNow = false;
    if (s.boost > 0) s.boost = std::max(0, s.boost - 2);
    if (s.edgeT < 99) s.edgeT++;
    const bool jump = in.jumpHeld || s.qJump, fire = in.fireHeld || s.qFire, extra = in.rotorHeld || s.qRotor;
    s.qJump = s.qFire = s.qRotor = false;
    // the mouse button (CODE 5 $665E -> CODE 2 $7A28): raise the arm, or throw while aiming
    if (fire && s.fireOK && s.ammo > 0) {
        if (s.st == 0) { s.st = 12; s.sub = 1; }
        else if (s.st == 13) { s.st = 14; s.sub = 1; }
    }
    // keys let go since the last tick (CODE 5 $689E)
    if (s.kLeft && !in.left) keyRelease(s);
    if (s.kRight && !in.right) keyRelease(s);
    if (s.kDown && !in.down && s.st == 40) s.st = 41;
    // keys held (CODE 5 $6918), in the order of their key codes (A, S, D, Q, W, Space). While he aims, a key's own
    // routine doesn't run; instead it lowers his arm (up and down don't, while the rotor flies him)
    s.kJumpPrev = s.kJump; s.kJump = jump;
    auto key = [&](int k) {
        if (s.st != 13 || s.rotor) {
            if (s.health > 0) switch (k) {
                case 0: keyLeftRight(s, -1); break;
                case 1:
                    if (s.rotor) { s.r.t += 2; s.r.b += 2; rotorFloor(L, s); }
                    else if (s.st == 0) { s.st = 40; s.sub = 1; }
                    break;
                case 2: keyLeftRight(s, 1); break;
                case 3: keyExtra(s); break;
                case 4: if (s.rotor) { s.r.t -= 1; s.r.b -= 1; s.gas -= 1; rotorCeiling(L, s); } break;
                case 5: keyJump(L, s, P); break;
            }
        }
        if (s.st == 13 && s.health > 0) {
            bool lowers = k == 0 || k == 2 || k == 3 || k == 5 || (k == 1 && !s.rotor);
            if (lowers) s.st = 15;
        }
    };
    if (in.left) key(0);
    if (in.down) key(1);
    if (in.right) key(2);
    if (extra) key(3);
    if (in.up) key(4);
    if (jump) key(5);
    s.kLeft = in.left; s.kRight = in.right; s.kDown = in.down;
    if (s.st == 13 && s.dieFlag) s.st = 15;
    deathCheck(s);
    const QR before = s.r;
    states(L, s, P);
    if (s.st == 0) s.r.r = s.r.l + 12;                            // standing, his box is always 12 wide (CODE 6 $7264)
    // Quagmire 3: on a sloping floor the wheel follows it; a steep step up stops Sammy like a wall
    if (s.onPlat && !s.rotor && s.st != 7 && s.st != 10 && s.st != 11 && s.st != 30 && s.st != 1 && !followFloor(L, s, cxOf(s.r) - cxOf(before))) {
        int dx = cxOf(s.r) - cxOf(before); s.r.l -= dx; s.r.r -= dx; followFloor(L, s);
        if (s.st == 5) s.st = 6;
        s.mult = 1;
    }
    syncOld(s);
}

// the rest of Sammy's tick, after the enemies have moved (CODE 5 $6C12 on): the rotor, then the aim
void sammyAfter(Sammy& s, const Input& in) {
    rotorTick(s);
    // the aim follows the pointer one band a tick while aiming (CODE 5 $633A); a new arm picture shows next tick
    if (s.st == 13) {
        int want = std::max(1, std::min(kAimBands, in.aim));
        int before = aimGroup(s.aim);
        if (want > s.aim) s.aim++; else if (want < s.aim) s.aim--;
        int now = aimGroup(s.aim);
        if (now != before) s.st = now > before ? 17 : 16;
    }
    syncOld(s);
}

// keep the old position fields in step for the rest of the game
static void syncOld(Sammy& s) {
    s.x = (s.r.l + s.r.r) / 2.0f; s.y = s.r.b;
    s.facing = s.face ? 1 : -1;
    s.mode = (s.onPlat && !s.rotor && s.st != 7 && s.st != 10 && s.st != 11 && s.st != 30 && s.st != 1) ? Sammy::GROUND : Sammy::AIR;
    s.g = s.onPlat ? s.plat : -1;
    s.ducking = s.st == 40 || s.st == 41;
    s.sp = s.st == 5 ? kBase * s.mult : 0;
}

void placeSammy(const Level& L, Sammy& s, Vec2 at) {
    int cx = (int)std::lround(at.x);
    s.r = mkRect(cx - 6, 0, cx + 6, 44); s.fr = kStand; s.st = 0; s.sub = 1;
    // stands on the floor under the start (Sammy appears standing on his platform)
    int best = -1, by = 0;
    for (size_t i = 0; i < L.floors.size(); i++) {
        int y; if (!floorY(L.floors[i], (float)cx, y)) continue;
        if (y >= at.y - 4 && y - at.y < 400 && (best < 0 || y < by)) { best = (int)i; by = y; }
    }
    if (best >= 0) {                                             // Sammy beams in from his feet up (state 1)
        s.onPlat = true; s.plat = best; s.r.b = (short)by; s.r.t = (short)by;
        s.fr = mkRect(78, 93, 90, 93); s.st = 1; s.sub = 1;
    }
    else { s.onPlat = false; s.r.b = (short)std::lround(at.y); s.r.t = s.r.b - 44; s.st = 10; s.sub = 1; }
    s.face = s.r.r < 250 ? 1 : 0;                               // Sammy: faces right in the left part of the screen
    s.pr = s.r;
    s.x = (s.r.l + s.r.r) / 2.0f; s.y = s.r.b; s.facing = s.face ? 1 : -1;
    s.mode = s.onPlat ? Sammy::GROUND : Sammy::AIR; s.g = s.onPlat ? s.plat : -1;
}
