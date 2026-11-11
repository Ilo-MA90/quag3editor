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
    placeSammy(L, s, at);
    s.itemsLeft.assign(L.items.size(), true);
    s.plats = levelPlats(L);
    for (size_t i = 0; i < L.enemies.size(); i++) s.foes.push_back(makeFoe(L.enemies[i], (int)i + 2, s.plats));
    return s;
}

// Sammy's box as the enemies see it
static QR sammyBox(const Sammy& s) { return s.r; }

// one of Sammy's ticks for the enemies (every 2nd frame), in the original's order:
// enemies move, rocks move, enemies are drawn (their "last drawn" box is updated), rocks hit enemies
static void enemyTick(Sammy& s, bool present, const Params&) {
    std::vector<RockView> rocks;
    for (auto& sh : s.shots) { RockView v; v.r = mkRect((int)sh.x - 2, (int)sh.y - 2, (int)sh.x + 2, (int)sh.y + 2); v.dx = sh.dx; v.age = sh.age; rocks.push_back(v); }
    FoeWorld w;
    w.sam = sammyBox(s);
    w.health = &s.health; w.score = &s.score; w.gas = &s.gas; w.lives = &s.lives; w.ammo = &s.ammo;
    w.sState = present ? s.st : 1;
    w.samGround = s.onPlat; w.samFloor = s.plat;                     // the original's own flags (enemies.h)
    w.samRotor = s.runfold; w.samLeft = s.face != 0; w.samTrack = false;
    sammyNarrowing(s, w.nL, w.nR);
    w.plats = &s.plats; w.rocks = &rocks; w.foes = &s.foes; w.boss = s.boss; w.rng = s.rng;
    for (auto& f : s.foes) stepFoe(f, w);
    s.boss = w.boss; s.rng = w.rng;
    for (int id : w.sounds) s.sounds.push_back(id);
    for (size_t i = 0; i + 2 < w.drops.size(); i += 3) s.drops.push_back({w.drops[i], (float)w.drops[i + 1], (float)w.drops[i + 2], true});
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

static void rotorOff(Sammy& s) { if (s.rotor) { s.rotor = false; s.events |= EV_ROTOR_OFF; } }

// the items Sammy could pick up (CODE 2 $7126 looks through Sammy's 12 item slots): the level's, then dropped ones
static QR levelItemBox(const Item& it) {
    if (it.type == ITEM_FUEL) { int l = (int)std::lround(it.p.x - 5.5f), t = (int)std::lround(it.p.y - 4.5f); return mkRect(l, t, l + 11, t + 9); }
    int l = (int)std::lround(it.p.x - 3.5f), t = (int)std::lround(it.p.y - 6.5f); return mkRect(l, t, l + 7, t + 13);
}
// a dropped item's box, as CODE 5 $2BD2 places Sammy's items: its left edge at x, sitting on the floor at y
QR dropBox(int type, float x, float y) {
    int dy = -14, w = 5, h = 14;
    switch (type) { case 3: dy = -6; w = 10; h = 6; break; case 4: dy = -5; w = 10; h = 5; break; case 5: dy = -3; w = 10; h = 3; break;
                    case 12: dy = -9; w = 11; h = 9; break; case 13: dy = -13; w = 7; h = 13; break; }
    int l = (int)std::lround(x), t = (int)std::lround(y) + dy; return mkRect(l, t, l + w, t + h);
}

// rocks (CODE 2 $755E): where a thrown rock starts (a 4 x 4 box by his hand) and its move per step for each aim band
static const signed char kRockDy[18] = {0, -7, -8, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8};
static const signed char kRockDx[18] = {0, 1, 0, 2, 3, 4, 5, 6, 7, 8, 7, 6, 5, 4, 3, 2, 1, 0};
Shot newRock(const Sammy& s) {
    int b = std::max(1, std::min(kAimBands, s.aim)), l, t;
    const QR& r = s.r;
    if (s.face == 1) {
        if (b <= 3) { l = r.l + 3; t = r.t - 1; } else if (b <= 7) { l = r.r + 1; t = r.t; } else if (b <= 11) { l = r.r + 1; t = r.t + 15; }
        else if (b <= 14) { l = r.r + 1; t = r.t + 23; } else { l = r.l + 3; t = r.t + 29; }
    } else {
        if (b <= 3) { l = r.r - 7; t = r.t - 1; } else if (b <= 7) { l = r.l - 5; t = r.t; } else if (b <= 11) { l = r.l - 5; t = r.t + 15; }
        else if (b <= 14) { l = r.l - 5; t = r.t + 23; } else { l = r.r - 7; t = r.t + 29; }
    }
    return Shot{(float)(l + 2), (float)(t + 2), kRockDx[b] * (s.face ? 1 : -1), kRockDy[b], 0};
}
static void throwRock(Sammy& s) {
    s.ammo--;
    if (s.shots.size() >= (size_t)kMaxShots) return;                  // (Sammy has room for 5 rocks in the air)
    s.events |= EV_FIRE;
    s.shots.push_back(newRock(s));
}
// one step of a rock (CODE 3 $1EF2): across by dx, down by dy plus round(age / 5); false once it is off the screen
bool moveRock(Shot& sh) {
    sh.x += sh.dx; sh.y += sh.dy + (float)((2 * sh.age + 5) / 10); sh.age++;
    QR rr = mkRect((int)sh.x - 2, (int)sh.y - 2, (int)sh.x + 2, (int)sh.y + 2);
    return !(rr.l > kLevelW || rr.r < 0 || rr.t > kLevelH || rr.b < 0);
}

// Quagmire 3's goal: Sammy standing (or rolling, rotor or not) with his wheel on a goal floor
static bool onGoal(const Level& L, const Sammy& s) {
    if (s.st == 1 || s.st == 7 || s.st == 10 || s.st == 11 || s.st == 30) return false;
    float cx = (s.r.l + s.r.r) / 2.0f;
    for (auto& f : L.floors) {
        if (!f.goal) continue;
        for (auto& g : f.segs) {
            float x1 = std::min(g.x1, g.x2), x2 = std::max(g.x1, g.x2);
            if (cx < x1 || cx > x2 || std::fabs(g.x2 - g.x1) < 1e-3f) continue;
            float y = g.y1 + (cx - g.x1) / (g.x2 - g.x1) * (g.y2 - g.y1);
            if (std::fabs(y - s.r.b) <= 1.5f) return true;
        }
    }
    return false;
}

// a life is lost (CODE 2 $5288): one fewer left (none left: game over); he is back at the start with 10 rocks
static void loseLife(const Level& L, Sammy& s) {
    s.lives--; s.events |= EV_LIFE_LOST;
    if (s.lives < 0) { s.lives = 0; s.dead = true; return; }
    int gas = s.gas;
    rotorOff(s); s.runfold = false; s.rsub = 0; s.rst = 0;
    placeSammy(L, s, L.start);
    s.ammo = kAmmoStart; s.aim = 2; s.health = kHealthMax; s.dieFlag = false; s.gas = gas;
    s.held = false; s.jumpBuf = false; s.mult = 1; s.fracX = 0; s.boost = 0;
}

void stepSammy(const Level& L, Sammy& s, const Params& P, const Input& in) {
    s.events = 0;
    if (s.won || s.dead) return;
    s.t++;
    s.sounds.clear();
    const bool tick = s.t % 2 == 0;                                     // Sammy's game runs 30 ticks a second
    const int healthBefore = s.health;
    if (in.jumpPressed) s.qJump = true;                                // presses between ticks still count
    if (in.firePressed) s.qFire = true;
    if (in.rotorPressed) s.qRotor = true;
    if (tick) {
        // the order of one of Sammy's ticks (CODE 5 $6B96): keys and Sammy's state machine, the enemies, the rotor,
        // rocks hit enemies, rocks hit Sammy and move, the aim
        s.pickable.clear();
        for (size_t i = 0; i < L.items.size(); i++) s.pickable.push_back(i < s.itemsLeft.size() && s.itemsLeft[i] ? levelItemBox(L.items[i]) : mkRect(0, 0, 0, 0));
        for (auto& d : s.drops) s.pickable.push_back(d.on ? dropBox(d.type, d.x, d.y) : mkRect(0, 0, 0, 0));
        sammyTick(L, s, P, in);                                         // Sammy moves 30 times a second (sammy.cpp)
        if (s.throwNow) throwRock(s);                                   // the throw's last picture: the rock leaves his hand
        if (s.pickNow && s.pickItem >= 0) {                             // bent down: the item is his
            size_t k = (size_t)s.pickItem;
            if (k < L.items.size()) {
                if (k < s.itemsLeft.size() && s.itemsLeft[k]) {
                    s.itemsLeft[k] = false; s.events |= EV_PICKUP;
                    if (L.items[k].type == ITEM_BOOST) s.boost = (int)std::lround(P.boostSec * 60);
                    else if (L.items[k].type == ITEM_FUEL) s.gas = std::min(kGasMax, s.gas + kFuelCan);
                }
            } else if (k - L.items.size() < s.drops.size()) {
                auto& d = s.drops[k - L.items.size()];
                if (d.on) { d.on = false; pickUp(s, d.type); s.events |= EV_PICKUP; }
            }
        }
        if (s.lifeLost) loseLife(L, s);
        if (s.dead) return;
        { long before = s.score; enemyTick(s, true, P); scoreLives(s, before); }
        sammyAfter(s, in);
        { long before = s.score; enemiesDrawn(s); rocksHitEnemies(s); scoreLives(s, before); }
        // rocks (CODE 3 $1EF2): one coming down (after 10 moves) on Sammy kills him; then each moves; off the screen it's gone
        for (size_t i = 0; i < s.shots.size();) {
            Shot& sh = s.shots[i];
            QR rr = mkRect((int)sh.x - 2, (int)sh.y - 2, (int)sh.x + 2, (int)sh.y + 2), me = mkRect(s.r.l + 4, s.r.t, s.r.r - 4, s.r.b);
            if (std::max(rr.l, me.l) < std::min(rr.r, me.r) && std::max(rr.t, me.t) < std::min(rr.b, me.b) && sh.age > 10 && s.st != 0x37 && s.st != 1) s.health = 0;
            if (!moveRock(sh)) s.shots.erase(s.shots.begin() + i); else i++;
        }
    }
    s.rotorT2 = s.rotor ? s.rotorT2 + 1 : 0;

    // teleporter pads: roll onto one and come out of its partner, keeping going the same way
    if (s.padLock >= 0) {
        const Pad& lp = L.pads[s.padLock];
        if (std::fabs(s.x - lp.p.x) > 14 || std::fabs(s.y - lp.p.y) > 16) s.padLock = -1;
    }
    if (tick && s.mode == Sammy::GROUND && !s.rotor) {
        for (size_t i = 0; i < L.pads.size(); i++) {
            if ((int)i == s.padLock) continue;
            const Pad& a = L.pads[i];
            if (std::fabs(s.x - a.p.x) < 8 && std::fabs(s.y - a.p.y) < 10) {
                for (size_t j = 0; j < L.pads.size(); j++) if (j != i && L.pads[j].pair == a.pair) {
                    const Pad& b = L.pads[j];
                    int w = s.r.r - s.r.l, h = s.r.b - s.r.t, cx = (int)std::lround(b.p.x);
                    s.r.l = (short)(cx - w / 2); s.r.r = (short)(s.r.l + w); s.r.b = (short)std::lround(b.p.y); s.r.t = (short)(s.r.b - h);
                    s.pr = s.r; s.onPlat = false; s.plat = -1;
                    for (size_t f = 0; f < L.floors.size(); f++) {      // the floor the pad sits on
                        for (auto& g : L.floors[f].segs) {
                            float x1 = std::min(g.x1, g.x2), x2 = std::max(g.x1, g.x2);
                            if (b.p.x < x1 || b.p.x > x2 || std::fabs(g.x2 - g.x1) < 1e-3f) continue;
                            float y = g.y1 + (b.p.x - g.x1) / (g.x2 - g.x1) * (g.y2 - g.y1);
                            if (std::fabs(y - b.p.y) < 12) { s.onPlat = true; s.plat = (int)f; s.r.b = (short)std::lround(y); s.r.t = (short)(s.r.b - h); }
                        }
                    }
                    if (!s.onPlat && s.st != 10) { s.st = 10; s.sub = 1; }
                    s.x = (s.r.l + s.r.r) / 2.0f; s.y = s.r.b; s.padLock = (int)j;
                    s.events |= EV_TELEPORT;
                    break;
                }
                break;
            }
        }
    }
    if (onGoal(L, s)) { s.won = true; s.events |= EV_GOAL; }
    if (!s.won) { if (s.health < healthBefore) { s.hurtT = 8; s.events |= EV_HURT; } else if (s.hurtT > 0) s.hurtT--; }
    s.trail.push_back({s.x, s.y});
    if (s.trail.size() > 900) s.trail.erase(s.trail.begin());
}
