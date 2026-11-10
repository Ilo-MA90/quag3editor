// Quagmire 3 - levels, the level file format, and Sammy's movement (ported from the Physics Lab).
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

void Floor::build() {
    segs.clear();
    if (pts.size() >= 2 && pts.back().x < pts.front().x) std::reverse(pts.begin(), pts.end());   // floors run left to right, so their top is always up
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        Seg s{pts[i].x, pts[i].y, pts[i + 1].x, pts[i + 1].y, 0, 0, 0};
        float dx = s.x2 - s.x1, dy = s.y2 - s.y1;
        s.len = std::sqrt(dx * dx + dy * dy);
        if (s.len < 0.01f) continue;                     // repeated point
        s.tx = dx / s.len; s.ty = dy / s.len;
        segs.push_back(s);
    }
}

// ---------- level files ----------
// A plain text file, one thing per line, so levels can also be read or fixed by hand:
//   quagmire3-level 1
//   name The Drop
//   start 52 60
//   floor 30,70 96,70 118,200          (a floor: its points, left to right or any order)
//   floor goal 480,240 560,240         (the goal floor)
//   item boost 140 318                 (items: boost, fuel)
//   pad 1 100 330                      (teleporter pads: two pads with the same number are linked)
static std::string num(float v) {
    char b[32];
    if (std::fabs(v - std::round(v)) < 0.05f) snprintf(b, sizeof b, "%d", (int)std::lround(v));
    else snprintf(b, sizeof b, "%.1f", v);
    return b;
}
static const char* kItemNames[ITEM_TYPES] = {"boost", "fuel"};

std::string Level::save() const {
    std::ostringstream o;
    o << "quagmire3-level 1\n";
    o << "name " << name << "\n";
    if (background != 1) o << "background " << background << "\n";
    o << "start " << num(start.x) << " " << num(start.y) << "\n";
    for (auto& f : floors) {
        if (f.pts.size() < 2) continue;
        o << "floor" << (f.goal ? " goal" : "");
        for (auto& p : f.pts) o << " " << num(p.x) << "," << num(p.y);
        o << "\n";
    }
    for (auto& it : items) o << "item " << kItemNames[it.type] << " " << num(it.p.x) << " " << num(it.p.y) << "\n";
    for (auto& p : pads) o << "pad " << p.pair << " " << num(p.p.x) << " " << num(p.p.y) << "\n";
    for (auto& e : enemies) o << "enemy " << e.type << " " << num(e.x) << " " << num(e.y) << " " << (enemyFacesRight(e) ? "right" : "left") << " " << e.w6 << " " << e.wA << "\n";
    return o.str();
}

bool Level::load(const std::string& text, std::string* err) {
    Level L;
    std::istringstream in(text);
    std::string line; int n = 0; bool header = false;
    while (std::getline(in, line)) {
        n++;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t a = line.find_first_not_of(" \t");
        if (a == std::string::npos || line[a] == '#') continue;
        std::istringstream ls(line.substr(a));
        std::string key; ls >> key;
        auto bad = [&](const char* why) { if (err) *err = "line " + std::to_string(n) + ": " + why; return false; };
        if (key == "quagmire3-level") { header = true; }
        else if (key == "name") { std::string rest; std::getline(ls, rest); size_t b = rest.find_first_not_of(' '); L.name = b == std::string::npos ? "" : rest.substr(b); }
        else if (key == "background") { if (!(ls >> L.background)) return bad("background needs a number 1-10"); L.background = std::max(1, std::min(10, L.background)); }
        else if (key == "start") { if (!(ls >> L.start.x >> L.start.y)) return bad("start needs x and y"); }
        else if (key == "floor") {
            Floor f; std::string tok;
            while (ls >> tok) {
                if (tok == "goal") { f.goal = true; continue; }
                Vec2 p; char c;
                std::istringstream ts(tok);
                if (!(ts >> p.x >> c >> p.y) || c != ',') return bad("floor points are written x,y");
                f.pts.push_back(p);
            }
            if (f.pts.size() < 2) return bad("a floor needs at least two points");
            L.floors.push_back(f);
        } else if (key == "item") {
            std::string t; Item it;
            if (!(ls >> t >> it.p.x >> it.p.y)) return bad("item needs a type, x and y");
            it.type = -1; for (int i = 0; i < ITEM_TYPES; i++) if (t == kItemNames[i]) it.type = i;
            if (it.type < 0) return bad("unknown item type");
            L.items.push_back(it);
        } else if (key == "enemy") {
            Enemy e; std::string face;
            if (!(ls >> e.type >> e.x >> e.y)) return bad("enemy needs a type, x and y");
            const EnemyInfo* in = enemyInfo(e.type);
            if (in) { e.w6 = in->w6; e.wA = in->wA; }
            if (ls >> face) {
                std::vector<int> v; int k; while (ls >> k) v.push_back(k);
                if (v.size() >= 4) { e.w6 = v[0]; e.wA = v[2]; }             // older files: Sammy's four record words
                else { if (v.size() > 0) e.w6 = v[0]; if (v.size() > 1) e.wA = v[1]; }
                setEnemyFacing(e, face != "left");
            } else setEnemyFacing(e, true);
            L.enemies.push_back(e);
        } else if (key == "pad") {
            Pad p; if (!(ls >> p.pair >> p.p.x >> p.p.y)) return bad("pad needs a number, x and y");
            L.pads.push_back(p);
        } else return bad(("unknown word '" + key + "'").c_str());
    }
    if (!header) { if (err) *err = "not a Quagmire 3 level file"; return false; }
    L.build();
    *this = L;
    return true;
}

int Level::nextPair() const { int m = 0; for (auto& p : pads) m = std::max(m, p.pair); return m + 1; }

// ---------- movement settings file ----------
std::string saveParams(const Params& P) {
    char b[1024];
    snprintf(b, sizeof b,
        "# Quagmire 3 movement settings. Change a number, save, and press P in the editor to try it.\n"
        "# Delete this file to go back to the agreed defaults.\n"
        "top_speed %.2f        # top speed as a multiple of Sammy's base speed\n"
        "downhill_gain %.2f    # speed gained per frame on a steep downhill\n"
        "speed_fade %.2f       # seconds for extra speed to fade back to base on flat ground\n"
        "uphill_slowdown %.0f   # percent slower than base on a steep uphill\n"
        "climb_drain %.2f      # extra speed lost per frame on a steep climb\n"
        "boost_length %.2f     # seconds the boost item holds top speed\n"
        "jump_grace %.0f         # frames after leaving a ramp lip in which a jump still counts\n",
        P.maxMult, P.gain, P.taperSec, P.uphillSlow, P.climbDrain, P.boostSec, P.coyote);
    return b;
}
bool loadParams(const std::string& text, Params& P) {
    std::istringstream in(text); std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line); std::string k; float v;
        if (!(ls >> k) || k[0] == '#' || !(ls >> v)) continue;
        if (k == "top_speed") P.maxMult = std::max(1.0f, v);
        else if (k == "downhill_gain") P.gain = v;
        else if (k == "speed_fade") P.taperSec = std::max(0.05f, v);
        else if (k == "uphill_slowdown") P.uphillSlow = std::min(95.0f, std::max(0.0f, v));
        else if (k == "climb_drain") P.climbDrain = v;
        else if (k == "boost_length") P.boostSec = v;
        else if (k == "jump_grace") P.coyote = v;
    }
    return true;
}

// ---------- movement ----------
std::vector<Plat> levelPlats(const Level& L) {
    std::vector<Plat> out;
    for (size_t i = 0; i < L.floors.size(); i++)
        for (const Seg& g : L.floors[i].segs) {
            Plat p; p.on = true; p.floor = (int)i;
            p.l = (short)std::lround(std::min(g.x1, g.x2)); p.r = (short)std::lround(std::max(g.x1, g.x2));
            p.y = (short)std::lround(std::min(g.y1, g.y2));
            if (p.r > p.l) out.push_back(p);
        }
    return out;
}

Sammy newSammy(const Level& L, Vec2 at) {
    Sammy s; s.x = at.x; s.y = at.y;
    s.itemsLeft.assign(L.items.size(), true);
    s.plats = levelPlats(L);
    for (size_t i = 0; i < L.enemies.size(); i++) s.foes.push_back(makeFoe(L.enemies[i], (int)i + 2, s.plats));
    return s;
}

// Sammy's box as the enemies see it
static QR sammyBox(const Sammy& s) {
    int l = (int)std::lround(s.x - 8.5f), b = (int)std::lround(s.y);
    return mkRect(l, b - (s.ducking ? 23 : 44), l + 17, b);
}

// one of Sammy's ticks for the enemies (every 2nd frame), in the original's order:
// enemies move, rocks move, enemies are drawn (their "last drawn" box is updated), rocks hit enemies
static void enemyTick(Sammy& s, bool present, const Params&) {
    std::vector<RockView> rocks;
    for (auto& sh : s.shots) { RockView v; v.r = mkRect((int)sh.x - 2, (int)sh.y - 2, (int)sh.x + 2, (int)sh.y + 2); v.dx = sh.dx; v.age = sh.age; rocks.push_back(v); }
    FoeWorld w;
    w.sam = sammyBox(s);
    w.health = &s.health; w.score = &s.score; w.gas = &s.gas; w.lives = &s.lives; w.ammo = &s.ammo;
    w.sState = present ? 0 : 1;
    w.samGround = present && s.mode == Sammy::GROUND; w.samFloor = w.samGround ? s.g : -1;
    w.samRotor = s.rotor; w.samLeft = s.facing < 0;
    w.plats = &s.plats; w.rocks = &rocks; w.foes = &s.foes; w.boss = s.boss; w.rng = s.rng;
    for (auto& f : s.foes) stepFoe(f, w);
    s.boss = w.boss; s.rng = w.rng;
    for (int id : w.sounds) s.sounds.push_back(id);
    for (size_t i = 0; i + 2 < w.drops.size(); i += 3) s.drops.push_back({w.drops[i], (float)w.drops[i + 1], (float)w.drops[i + 2], true});
    if (w.knock && present && s.mode == Sammy::GROUND && !s.rotor) {   // tripped by a snake: Sammy is thrown up a little
        s.mode = Sammy::AIR; s.vx = s.sp * s.dir; s.vy = -2.5f; s.launchT = 99; s.leftG = -1; s.hasTakeoff = false;
    }
}
static void enemiesDrawn(Sammy& s) { for (auto& f : s.foes) if (f.visible()) f.p = f.r; }
static void rocksHitEnemies(Sammy& s) {
    std::vector<RockView> none;
    FoeWorld w; w.score = &s.score; w.health = &s.health; w.rocks = &none; w.rng = s.rng;
    for (size_t i = 0; i < s.shots.size();) {
        const Shot& sh = s.shots[i];
        QR rr = mkRect((int)sh.x - 2, (int)sh.y - 2, (int)sh.x + 2, (int)sh.y + 2);
        bool used = false;
        for (auto& f : s.foes) if (rockHitsFoe(f, rr, w)) { used = true; s.events |= EV_SHOT_HIT; break; }
        if (used) s.shots.erase(s.shots.begin() + i); else i++;
    }
}

// Sammy gives an extra life at 10,000 and at 20,000 points (CODE 2 $580A)
static void scoreLives(Sammy& s, long before) {
    if ((s.score >= 10000 && before < 10000) || (s.score >= 20000 && before < 20000)) { s.lives++; s.sounds.push_back(412); }
}

// Sammy's own item types (dropped by enemies): what they do when picked up, as in Sammy (CODE 6 $3E58)
static void pickUp(Sammy& s, int type) {
    switch (type) {
    case 1: s.health = std::min(kHealthMax, s.health + 60); break;
    case 2: s.health -= 45; break;
    case 3: s.ammo = std::min(20, s.ammo + 5); break;
    case 4: s.ammo = std::min(20, s.ammo + 3); break;
    case 6: s.health = kHealthMax; break;
    case 7: s.lives++; break;
    case 8: s.score += 5000; break;
    case 9: s.health = 0; break;
    case 10: s.score /= 2; break;
    case 11: s.score = 0; break;
    case 12: s.gas = std::min(kGasMax, s.gas + kFuelCan); break;
    case 13: s.boost = 6 * 60; break;
    }
}

static void setPos(Sammy& s, const Seg& g) { s.x = g.x1 + g.tx * s.along; s.y = g.y1 + g.ty * s.along; }

static void launch(Sammy& s, const Seg& g, int dirSign) {
    s.mode = Sammy::AIR;
    s.vx = g.tx * dirSign * s.sp; s.vy = g.ty * dirSign * s.sp;
    s.launchT = 0; s.jumped = false; s.takeoffX = s.x; s.hasTakeoff = true; s.leftG = s.g;
}

struct Hit { float u, v, x, y; };
// signed distance from a floor segment: positive on its top (landing) side, negative behind/below it
static float side(float x, float y, const Seg& s) { return (x - s.x1) * s.ty - (y - s.y1) * s.tx; }
static bool segHit(float ax, float ay, float bx, float by, const Seg& s, Hit& h) {
    float rx = bx - ax, ry = by - ay, sx = s.x2 - s.x1, sy = s.y2 - s.y1;
    float den = rx * sy - ry * sx; if (std::fabs(den) < 1e-9f) return false;
    float qx = s.x1 - ax, qy = s.y1 - ay;
    float u = (qx * sy - qy * sx) / den, v = (qx * ry - qy * rx) / den;
    if (u < 0 || u > 1 || v < 0 || v > 1) return false;
    h = {u, v, ax + rx * u, ay + ry * u};
    return true;
}

// Speed rules on the ground. uy = downhill amount along the direction of travel (+ downhill, - uphill).
static void groundSpeed(Sammy& s, const Params& P, bool held, float uy) {
    const float M = kBase * P.maxMult;
    const float taper = (M - kBase) / std::max(1.0f, P.taperSec * 60);
    const float steep = std::min(1.0f, std::fabs(uy) / 0.7071f);       // 1 at 45 degrees and steeper
    if (!held) { s.sp = std::max(0.0f, s.sp - 0.35f); return; }          // no direction held: Sammy brakes
    if (s.boost > 0) { s.sp = std::max(s.sp, M); return; }
    if (uy > 0.02f) s.sp = std::max(s.sp, kBase) + P.gain * steep;      // downhill: speed builds
    else if (uy < -0.02f) {                                             // uphill: effort
        float slow = kBase * (1 - (P.uphillSlow / 100) * steep);
        if (s.sp > slow) s.sp = std::max(slow, s.sp - P.climbDrain * steep - taper);
        else s.sp = slow;
    } else {                                                            // flat: extra speed fades back to base
        if (s.sp > kBase) s.sp = std::max(kBase, s.sp - taper);
        else s.sp = kBase;
    }
    s.sp = std::min(s.sp, M);
}

static void rotorOff(Sammy& s) { if (s.rotor) { s.rotor = false; s.events |= EV_ROTOR_OFF; } }

void stepSammy(const Level& L, Sammy& s, const Params& P, const Input& in) {
    s.events = 0;
    if (s.won || s.dead) return;
    s.t++;
    s.sounds.clear();
    const bool tick = s.t % 2 == 0;                                     // Sammy's game runs 30 ticks a second
    if (s.respawnT > 0) {                                               // lost a life: reappear at the start
        if (tick) { enemyTick(s, false, P); enemiesDrawn(s); }          // enemies keep going while Sammy is away
        if (--s.respawnT == 0) {
            Sammy n = newSammy(L, L.start);
            n.foes = s.foes; n.itemsLeft = s.itemsLeft; n.lives = s.lives; n.t = s.t; n.trail = s.trail; n.ammo = s.ammo;
            n.score = s.score; n.boss = s.boss; n.rng = s.rng; n.drops = s.drops;
            s = n;
        }
        return;
    }
    const int healthBefore = s.health;
    if (s.boost > 0) s.boost--;
    s.ducking = in.down && s.mode == Sammy::GROUND && !s.rotor;
    s.duckT = s.ducking ? s.duckT + 1 : 0;
    const int prevDir = s.dir; const float prevSp = s.sp; const bool wasGround = s.mode == Sammy::GROUND;
    const int want = s.ducking ? 0 : (in.right ? 1 : 0) - (in.left ? 1 : 0);

    // rotor: X switches it on (needs gas) or off; it uses gas while on, more while climbing
    if (in.rotorPressed) { if (s.rotor) rotorOff(s); else if (s.gas > 0) { s.rotor = true; s.rotorT = 0; s.events |= EV_ROTOR_ON; } }
    if (s.rotor) {
        s.rotorT++;
        if (s.rotorT % 20 == 0) s.gas -= 2;
        if (in.up && s.rotorT % 2 == 0) s.gas -= 1;
        if (s.gas <= 0) { s.gas = 0; rotorOff(s); }
    }
    if (s.rotor && in.up && s.mode == Sammy::GROUND) { s.mode = Sammy::AIR; s.vx = 0; s.vy = 0; s.leftG = s.g; s.launchT = 99; s.hasTakeoff = false; }

    if (s.mode == Sammy::GROUND) {
        const Floor& F = L.floors[s.g];
        const Seg* seg = &F.segs[s.s];
        if (want && want != s.dir) {                                    // turning round: drop any extra speed first
            if (s.sp > 0.5f) s.sp = std::max(0.0f, s.sp - 0.5f); else { s.dir = want; s.sp = 0; }
        }
        s.facing = s.dir;
        float uy = seg->ty * s.dir;
        groundSpeed(s, P, want == s.dir, uy);
        if (uy < -0.9f && s.sp < 2.5f) launch(s, *seg, s.dir);          // too steep to climb slowly: falls off
        else if (in.jumpPressed && !s.rotor) {                          // jump: keep speed, add the hop
            launch(s, *seg, s.dir); s.vy -= kHop; s.jumped = true; s.events |= EV_JUMP;
        } else {
            float px = s.x, py = s.y, pAlong = s.along; int ps = s.s;
            float rem = s.sp;
            while (rem > 0 && s.mode == Sammy::GROUND) {
                float left = s.dir > 0 ? seg->len - s.along : s.along;
                if (rem < left) { s.along += rem * s.dir; rem = 0; break; }
                rem -= left; s.along = s.dir > 0 ? seg->len : 0;
                int ni = s.s + s.dir;
                if (ni < 0 || ni >= (int)F.segs.size()) { setPos(s, *seg); launch(s, *seg, s.dir); break; }   // end of the floor
                const Seg& nx = F.segs[ni];
                float cross = seg->tx * nx.ty - seg->ty * nx.tx;
                float turn = std::asin(std::max(-1.0f, std::min(1.0f, cross))) * s.dir;
                if (turn > 0.45f) { setPos(s, *seg); launch(s, *seg, s.dir); break; }   // ledge or ramp lip: Sammy flies off
                if (turn < -1.2f) { s.sp = 0; rem = 0; break; }                         // sharp inside corner: a wall
                s.s = ni; seg = &nx; s.along = s.dir > 0 ? 0 : seg->len;
            }
            if (s.mode == Sammy::GROUND) {
                setPos(s, *seg);
                // rolling into another floor's wall from behind stops Sammy
                for (size_t gi = 0; gi < L.floors.size(); gi++) {
                    if ((int)gi == s.g) continue;
                    for (auto& sg : L.floors[gi].segs) {
                        Hit h; float nx = sg.ty, ny = -sg.tx;
                        if ((s.x - px) * nx + (s.y - py) * ny > 0 && side(px, py - 2, sg) < -0.01f && segHit(px, py - 2, s.x, s.y - 2, sg, h)) {
                            s.s = ps; s.along = pAlong; setPos(s, F.segs[ps]); s.sp = 0; goto stopped;
                        }
                    }
                }
                stopped:;
            }
        }
    } else {
        s.launchT++;
        if (in.jumpPressed && !s.jumped && !s.rotor && s.launchT <= P.coyote && s.leftG >= 0) { s.vy -= kHop; s.jumped = true; s.events |= EV_JUMP; }
        if (s.rotor) {                                                  // flying: steer left/right at base speed, climb with up, sink slowly otherwise
            s.vx = want * kBase; s.vy = in.up ? -kRotorRise : kRotorRise;
            if (want) s.facing = want;
        } else s.vy = std::min(kFallMax, s.vy + kGrav);
        float px = s.x, py = s.y;
        float nxp = s.x + s.vx, nyp = s.y + s.vy;
        // floors are solid from behind and below: slide along them instead of passing through
        for (auto& F : L.floors) for (auto& sg : F.segs) {
            float nx = sg.ty, ny = -sg.tx; Hit h;
            float vn = s.vx * nx + s.vy * ny;
            bool feet = side(px, py, sg) < -0.01f && segHit(px, py, nxp, nyp, sg, h);
            bool head = ny < -0.5f && side(px, py - kSammyHeight, sg) < -0.01f && segHit(px, py - kSammyHeight, nxp, nyp - kSammyHeight, sg, h);
            if (vn > 0 && (feet || head)) {
                s.vx -= vn * nx; s.vy -= vn * ny;
                nxp = px + s.vx; nyp = py + s.vy;
            }
        }
        s.x = nxp; s.y = nyp;
        if (s.vx) s.facing = s.vx > 0 ? 1 : -1;
        if (s.y < kSammyHeight) { s.y = kSammyHeight; if (s.vy < 0) s.vy = 0; }      // top of the screen
        // landing: crossing a floor from its top side
        bool found = false; Hit best{}; int bg = -1, bs = -1;
        for (size_t gi = 0; gi < L.floors.size(); gi++) {
            if ((int)gi == s.leftG && s.launchT < 6) continue;          // just left this floor: don't snap straight back onto it
            const auto& segs = L.floors[gi].segs;
            for (size_t si = 0; si < segs.size(); si++) {
                const Seg& sg = segs[si];
                float nx = sg.ty, ny = -sg.tx;
                if (s.vx * nx + s.vy * ny >= 0) continue;
                Hit h;
                if (segHit(px, py, s.x, s.y, sg, h) && (!found || h.u < best.u)) { best = h; bg = (int)gi; bs = (int)si; found = true; }
            }
        }
        if (found) {
            const Seg& sg = L.floors[bg].segs[bs];
            float vt = s.vx * sg.tx + s.vy * sg.ty;
            s.mode = Sammy::GROUND; s.g = bg; s.s = bs; s.along = best.v * sg.len;
            s.dir = vt >= 0 ? 1 : -1; if (std::fabs(vt) < 0.05f && s.facing) s.dir = s.facing;
            s.sp = std::min(std::fabs(vt), kBase * P.maxMult);
            if (s.hasTakeoff) { s.lastJump = std::fabs(best.x - s.takeoffX); s.hasTakeoff = false; }
            setPos(s, sg);
            s.events |= EV_LAND;
        }
        if (s.y > kLevelH + 40) { s.health = 0; s.events |= EV_FELL; rotorOff(s); }
    }

    // rocks, as measured in Sammy: fire starts the throw; 10 frames later the rock leaves Sammy's hand.
    // Aim band b gives dy = b - 9 and dx = 8 - |dy| (towards where Sammy faces). Rocks move every 2nd frame,
    // and fall 1 px per move faster every 5 moves. Sammy carries 10 rocks; 5 can be in the air at once.
    if (tick) { long before = s.score; enemyTick(s, true, P); scoreLives(s, before); }
    if (tick) for (size_t i = 0; i < s.shots.size();) {
        Shot& sh = s.shots[i];
        float nx = sh.x + sh.dx, ny = sh.y + sh.dy + (float)((sh.age + 3) / 5); sh.age++;
        bool gone = nx < -10 || nx > kLevelW + 10 || ny > kLevelH + 10 || ny < -400;     // rocks fly through floors, as in Sammy
        if (gone) s.shots.erase(s.shots.begin() + i); else { sh.x = nx; sh.y = ny; i++; }
    }
    if (tick) { long before = s.score; enemiesDrawn(s); rocksHitEnemies(s); scoreLives(s, before); }
    if (in.firePressed && s.throwT == 0 && s.ammo > 0 && (int)s.shots.size() < kMaxShots && !s.rotor) {
        s.throwT = 1; s.throwAim = std::max(1, std::min(kAimBands, in.aim)); s.ammo--; s.events |= EV_FIRE;
    } else if (s.throwT > 0) {
        s.throwT++;
        if (s.throwT == kThrowDelay) {
            int dy = s.throwAim - kAimLevel, dx = (kRockSpeed - std::abs(dy)) * s.facing;
            s.shots.push_back({s.x + s.facing * 19.5f, s.y - (s.ducking ? 14.0f : 27.0f), dx, dy, 0});
        }
        if (s.throwT >= kThrowDelay + 2) s.throwT = 0;
    }
    // drawing state: rolling distance, setting off, turning round, rotor spin
    if (s.mode == Sammy::GROUND || s.rotor) s.rollDist += s.mode == Sammy::GROUND ? s.sp : std::fabs(s.vx);
    if (s.dir != prevDir && wasGround) { s.animKind = 2; s.animT = 0; s.animFace = prevDir; }
    else if (wasGround && prevSp < 0.01f && s.sp > 0.01f && s.animKind == 0) { s.animKind = 1; s.animT = 0; }
    if (s.animKind) { s.animT++; if (s.animT >= (s.animKind == 1 ? 6 : 16)) s.animKind = 0; }
    s.rotorT2 = s.rotor ? s.rotorT2 + 1 : 0;

    // items
    for (size_t i = 0; i < L.items.size() && i < s.itemsLeft.size(); i++) {
        const Item& it = L.items[i];
        if (s.itemsLeft[i] && std::fabs(s.x - it.p.x) < 12 && std::fabs(s.y - kSammyHeight / 2 - it.p.y) < 20) {
            s.itemsLeft[i] = false; s.events |= EV_PICKUP;
            if (it.type == ITEM_BOOST) s.boost = (int)std::lround(P.boostSec * 60);
            else if (it.type == ITEM_FUEL) s.gas = std::min(kGasMax, s.gas + kFuelCan);
        }
    }
    // teleporter pads: roll onto one and come out of its partner, keeping speed and direction
    if (s.padLock >= 0) {
        const Pad& lp = L.pads[s.padLock];
        if (std::fabs(s.x - lp.p.x) > 14 || std::fabs(s.y - lp.p.y) > 16) s.padLock = -1;
    }
    if (s.mode == Sammy::GROUND && !s.rotor) {
        for (size_t i = 0; i < L.pads.size(); i++) {
            if ((int)i == s.padLock) continue;
            const Pad& a = L.pads[i];
            if (std::fabs(s.x - a.p.x) < 8 && std::fabs(s.y - a.p.y) < 10) {
                for (size_t j = 0; j < L.pads.size(); j++) if (j != i && L.pads[j].pair == a.pair) {
                    const Pad& b = L.pads[j];
                    float carry = s.sp * s.dir;
                    s.mode = Sammy::AIR; s.x = b.p.x; s.y = b.p.y - 1; s.vx = carry; s.vy = 0;
                    s.launchT = 99; s.leftG = -1; s.hasTakeoff = false; s.padLock = (int)j;
                    s.events |= EV_TELEPORT;
                    break;
                }
                break;
            }
        }
    }
    if (s.mode == Sammy::GROUND && L.floors[s.g].goal) { s.won = true; s.events |= EV_GOAL; }
    // items dropped by enemies
    for (auto& d : s.drops) if (d.on && std::fabs(s.x - d.x) < 12 && s.y > d.y - 20 && s.y < d.y + 30) { d.on = false; pickUp(s, d.type); s.events |= EV_PICKUP; }
    // the enemies took health (each type does its own damage, as in Sammy); none left loses a life
    if (!s.won) {
        if (s.health < healthBefore) { s.hurtT = 8; s.events |= EV_HURT; } else if (s.hurtT > 0) s.hurtT--;
        if (s.health <= 0) {
            s.health = 0;
            s.lives--; s.events |= EV_LIFE_LOST; rotorOff(s); s.shots.clear();
            if (s.lives <= 0) { s.lives = 0; s.dead = true; }
            else s.respawnT = kRespawnFrames;
        }
    }
    s.trail.push_back({s.x, s.y});
    if (s.trail.size() > 900) s.trail.erase(s.trail.begin());
}
