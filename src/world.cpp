// Quagmire 3 - levels, the level file format, and Sammy's movement (ported from the Physics Lab).
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

void Floor::build() {
    segs.clear();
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
    o << "start " << num(start.x) << " " << num(start.y) << "\n";
    for (auto& f : floors) {
        if (f.pts.size() < 2) continue;
        o << "floor" << (f.goal ? " goal" : "");
        for (auto& p : f.pts) o << " " << num(p.x) << "," << num(p.y);
        o << "\n";
    }
    for (auto& it : items) o << "item " << kItemNames[it.type] << " " << num(it.p.x) << " " << num(it.p.y) << "\n";
    for (auto& p : pads) o << "pad " << p.pair << " " << num(p.p.x) << " " << num(p.p.y) << "\n";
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
Sammy newSammy(const Level& L, Vec2 at) {
    Sammy s; s.x = at.x; s.y = at.y;
    s.itemsLeft.assign(L.items.size(), true);
    return s;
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
    if (s.boost > 0) s.boost--;
    s.ducking = in.down && s.mode == Sammy::GROUND && !s.rotor;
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
        if (s.y > kLevelH + 40) { s.dead = true; s.events |= EV_FELL; rotorOff(s); }
    }

    // shots: Sammy's diamond aim - 8 px per frame split between across and up/down by the aim band
    if (in.firePressed && (int)s.shots.size() < kMaxShots) {
        int b = std::max(1, std::min(kAimBands, in.aim));
        float vy = (float)(b - kAimLevel), vx = (kShotSpeed - std::fabs(vy)) * s.facing;
        float hy = s.ducking ? 14.0f : 23.0f;
        s.shots.push_back({s.x + s.facing * 6.0f, s.y - hy, vx, vy});
        s.events |= EV_FIRE;
    }
    for (size_t i = 0; i < s.shots.size();) {
        Shot& sh = s.shots[i];
        float nx = sh.x + sh.vx, ny = sh.y + sh.vy; bool gone = nx < -20 || nx > kLevelW + 20 || ny < -20 || ny > kLevelH + 20;
        for (size_t gi = 0; gi < L.floors.size() && !gone; gi++) for (auto& sg : L.floors[gi].segs) { Hit h; if (segHit(sh.x, sh.y, nx, ny, sg, h)) { gone = true; s.events |= EV_SHOT_HIT; break; } }
        if (gone) s.shots.erase(s.shots.begin() + i); else { sh.x = nx; sh.y = ny; i++; }
    }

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
    s.trail.push_back({s.x, s.y});
    if (s.trail.size() > 900) s.trail.erase(s.trail.begin());
}
