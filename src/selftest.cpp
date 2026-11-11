// Quagmire 3 self-test: plays the sample levels with scripted buttons and checks the results.
// Run:  quagmire3 --selftest <levels folder>     (prints PASS/FAIL lines, exit code 0 when all pass)
#include "world.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <sstream>

static bool readLevel(const std::string& path, Level& L) {
    std::ifstream f(path); if (!f) return false;
    std::stringstream ss; ss << f.rdbuf(); std::string err;
    if (!L.load(ss.str(), &err)) { printf("  %s: %s\n", path.c_str(), err.c_str()); return false; }
    return true;
}

using Plan = std::function<void(const Sammy&, int, Input&)>;
static Sammy play(const Level& L, const Params& P, const Plan& plan, int frames = 1500) {
    Sammy s = newSammy(L);
    for (int f = 0; f < frames && !s.won && !s.dead && s.lives == 3; f++) { Input in; plan(s, f, in); stepSammy(L, s, P, in); }   // one attempt: stops at the first lost life
    return s;
}

// waits until Sammy has finished beaming in (and raised his arm if he has rocks)
static void settle(const Level& L, Sammy& s, const Params& P) {
    for (int i = 0; i < 300 && (s.st == 1 || s.st == 12 || s.respawnT > 0); i++) { Input in; stepSammy(L, s, P, in); }
    for (int i = 0; i < 4; i++) { Input in; stepSammy(L, s, P, in); }
}

// Picks up level item k as in Sammy: roll over to it, stand still, hold Q (he bends down for it); then follows 'then'
static Plan pickThen(const Level& L, int k, Plan then) {
    float ix = L.items[k].p.x;
    return [=](const Sammy& s, int f, Input& in) {
        if (k >= (int)s.itemsLeft.size() || !s.itemsLeft[k]) { then(s, f, in); return; }
        float cx = s.r.l + 6.5f;                                // the middle of his 12 px standing box
        if (s.st == 45) return;
        if (cx < ix - 2) in.right = true; else if (cx > ix + 2) in.left = true; else in.rotorHeld = true;
    };
}

// Frames (relative to rolling off the ramp lip) in which one jump press reaches the goal.
static std::vector<int> jumpWindow(const Level& L, const Params& P) {
    int lip = -1;
    { Sammy s = newSammy(L); for (int f = 0; f < 900 && lip < 0 && s.lives == 3; f++) { Input in; in.right = true; auto m = s.mode; stepSammy(L, s, P, in); if (m == Sammy::GROUND && s.mode == Sammy::AIR && s.x > 200) lip = f; } }
    std::vector<int> w;
    for (int jf = 0; jf < 300; jf++) {
        Sammy s = play(L, P, [&](const Sammy&, int f, Input& in) { in.right = true; in.jumpPressed = f == jf; }, 900);
        if (s.won) w.push_back(jf - lip);
    }
    return w;
}

int selftest(const std::string& dir) {
    int fails = 0;
    auto check = [&](bool ok, const std::string& what) { printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str()); if (!ok) fails++; };
    Params P;
    Level drop, hard, boost, hills, maze, rotor;
    check(readLevel(dir + "/001 The Drop.q3l", drop) && readLevel(dir + "/002 The Drop - Hard.q3l", hard) && readLevel(dir + "/003 Boost Gap.q3l", boost) &&
          readLevel(dir + "/004 Hills.q3l", hills) && readLevel(dir + "/005 Pad Maze.q3l", maze) && readLevel(dir + "/006 Up and Over.q3l", rotor), "sample levels load");

    // save and load give the same level back
    { Level b; b.load(drop.save()); check(b.save() == drop.save() && b.floors.size() == 2 && b.floors[1].goal, "level file save/load round trip"); }

    // Sammy's rolling hop on the flat, recorded in the original: the box's left edge goes 115 -> 171 (56 px), up to 19 px high
    { Level f; f.load("quagmire3-level 1\nstart 40 330\nfloor 20,330 600,330\n");
      Sammy s = newSammy(f); settle(f, s, P); int x0 = -1, x1 = -1, top = 0, t0 = 0;
      for (int fr = 0; fr < 300 && x1 < 0; fr++) { Input in; in.right = true; in.jumpPressed = fr == 40; int was = s.st; int wl = s.r.l; stepSammy(f, s, P, in);
          if (s.st == 11 && was == 5) { x0 = wl; t0 = s.r.b; } if (s.st == 11) top = std::max(top, t0 - (int)s.r.b + 5); if (x0 >= 0 && s.st == 11 && s.sub == 11) x1 = s.r.l; }
      check(x1 - x0 == 56 && top == 19, "rolling hop " + std::to_string(x1 - x0) + " px long, " + std::to_string(top) + " px high (Sammy: 56, 19)"); }

    // The Drop: a jump on the edge at speed reaches the goal (a 6-frame window; the hard version 2), no jump falls short
    { auto w = jumpWindow(drop, P); std::string t; for (int v : w) t += std::to_string(v) + " ";
      check(w.size() == 6, "The Drop jump window " + std::to_string(w.size()) + " frames [ " + t + "] (wanted 6)"); }
    { auto w = jumpWindow(hard, P); check(w.size() == 2, "The Drop: Hard jump window " + std::to_string(w.size()) + " frames (wanted 2)"); }
    { Sammy s = play(drop, P, [](const Sammy&, int, Input& in) { in.right = true; }); check(s.lives < 3, "The Drop without a jump falls short (loses a life)"); }

    // Boost Gap: needs the boost
    { Plan jumpAtEdge = [](const Sammy& s, int, Input& in) { in.right = true; in.jumpPressed = s.mode == Sammy::GROUND && s.x > 270; };
      Sammy a = play(boost, P, pickThen(boost, 0, jumpAtEdge)); Level nb = boost; nb.items.clear(); Sammy b = play(nb, P, jumpAtEdge);
      check(a.won && !b.won, "Boost Gap: cleared with the boost, not without"); }

    // Hills: rolling right reaches the goal; speed goes above base downhill and below base uphill
    { float mx = 0, mn = 99; Sammy s = newSammy(hills);
      for (int f = 0; f < 1500 && !s.won && s.lives == 3; f++) { Input in; in.right = true; stepSammy(hills, s, P, in); if (s.mode == Sammy::GROUND && f > 30) { mx = std::max(mx, s.sp); mn = std::min(mn, s.sp); } }
      char b[96]; snprintf(b, sizeof b, "Hills: speed ranged %.1f to %.1f px/frame (base 2), goal reached", mn, mx);
      check(s.won && mx > 2.5f && mn < 1.5f, b); }

    // Pad Maze: rolling right through the pads, jumping the trap pad, reaches the goal; not jumping it drops Sammy in the pit
    { int tele = 0;
      auto run = [&](bool jumpTrap) { tele = 0; Sammy s = newSammy(maze);
        for (int f = 0; f < 2000 && !s.won && s.lives == 3; f++) { Input in; in.right = true;
          if (jumpTrap && s.mode == Sammy::GROUND && std::fabs(s.y - 250) < 2 && s.x > 82 && s.x < 92) in.jumpPressed = true;
          stepSammy(maze, s, P, in); if (s.events & EV_TELEPORT) tele++; }
        return s; };
      Sammy a = run(true); int ta = tele; Sammy b = run(false);
      check(a.won && ta == 4, "Pad Maze: through 4 pads to the goal (" + std::to_string(ta) + " teleports)");
      check(b.lives < 3, "Pad Maze: rolling onto the trap pad drops Sammy in the pit (loses a life)"); }

    // Up and Over: fuel, rotor on, climb, fly right, press down onto the high goal; without fuel the rotor won't start
    { Plan plan = [](const Sammy& s, int, Input& in) {
          if (!s.rotor) { in.rotorHeld = true; return; }                                         // Q held: the rotor unfolds
          if (s.x < 460) { in.up = s.y > 130; in.right = s.y <= 140; } else in.down = true; };   // over the ledge: down lands him
      Sammy a = play(rotor, P, pickThen(rotor, 0, plan), 3000);
      Level nf = rotor; nf.items.clear(); Sammy b = play(nf, P, [](const Sammy& s, int f, Input& in) { in.rotorPressed = f % 10 == 0; in.up = true; (void)s; }, 300);
      check(a.won, "Up and Over: fuel, rotor and flight reach the high goal (gas left " + std::to_string(a.gas) + ")");
      check(!b.rotor && b.mode == Sammy::GROUND, "Up and Over: no fuel, no rotor"); }

    // Rocks, compared with throws recorded in the original Sammy (moves every 2nd frame):
    //   level throw (aim 9):  dx 8, y steps 0 0 1 1 1 1 1 2 2 2 2 2 3
    //   straight up (aim 2):  dx 0, y steps -8 -8 -7 -7 -7 -7 -7 -6 -6 -6 -6 -6 -5   (band 1 is a little forward: dx 1, dy -7)
    //   up-right (aim 6):     dx 5, y steps -3 -3 -2 -2 -2 -2 -2 -1 -1 -1 -1 -1 0
    { check(aimBandFromY(188) == 9 && aimBandFromY(0) == 2 && aimBandFromY(479) == 17, "aim bands from the pointer's height match Sammy (y 188 level)");
      auto throwRock = [&](int aim, std::vector<int>& dys, int& dx) {
          Level f; f.load("quagmire3-level 1\nstart 100 350\nfloor 20,350 600,350\n");
          Sammy s = newSammy(f); settle(f, s, P);
          for (int i = 0; i < 100 && !(s.aim == aim && s.st == 13); i++) { Input in; in.aim = aim; stepSammy(f, s, P, in); }
          Input fire; fire.firePressed = true; fire.aim = aim; stepSammy(f, s, P, fire);
          std::vector<float> ys; size_t was = 0; dys.clear(); dx = 99;
          for (int i = 0; i < 80; i++) { Input in; in.aim = aim; stepSammy(f, s, P, in);
              if (!s.shots.empty()) { if (was == 0 || s.t % 2 == 0) ys.push_back(s.shots[0].y); dx = s.shots[0].dx; } was = s.shots.size(); }
          for (size_t k = 1; k < ys.size() && dys.size() < 13; k++) dys.push_back((int)std::lround(ys[k] - ys[k - 1]));
          return s; };
      auto same = [](const std::vector<int>& a, std::vector<int> b) { if (a.size() < b.size()) { printf("    got:"); for (int v : a) printf(" %d", v); printf("\n"); return false; } std::vector<int> c(a.begin(), a.begin() + b.size()); if (c != b) { printf("    got:"); for (int v : a) printf(" %d", v); printf("\n"); } return c == b; };
      std::vector<int> d; int dx;
      throwRock(9, d, dx); check(dx == 8 && same(d, {0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3}), "level throw arcs down like Sammy's");
      throwRock(2, d, dx); check(dx == 0 && same(d, {-8, -8, -7, -7, -7, -7, -7, -6, -6, -6, -6, -6, -5}), "straight-up throw slows like Sammy's");
      throwRock(6, d, dx); check(dx == 5 && same(d, {-3, -3, -2, -2, -2, -2, -2, -1, -1, -1, -1, -1, 0}), "up-right throw matches Sammy's");
      Level f; f.load("quagmire3-level 1\nstart 100 350\nfloor 20,350 600,350\n");
      Sammy s = newSammy(f); settle(f, s, P);
      int thrown = 0, used = 0, ammo0 = s.ammo; for (int i = 0; i < 600; i++) { Input in; in.fireHeld = true; in.aim = 9; int a = s.ammo; stepSammy(f, s, P, in); if (s.events & EV_FIRE) thrown++; if (s.ammo < a) used++; }
      check(ammo0 == kAmmoStart && used == kAmmoStart && s.ammo == 0 && thrown >= 5 && s.lives == 3, "Sammy has 10 rocks; throwing stops when they run out (" + std::to_string(thrown) + " flew, at most 5 at once)");
      for (int i = 0; i < 10; i++) { Input in; in.down = true; stepSammy(f, s, P, in); }
      float x0 = s.x; for (int i = 0; i < 30; i++) { Input in; in.down = true; in.right = true; stepSammy(f, s, P, in); }
      check(s.ducking && std::fabs(s.x - x0) < 1, "ducking (S) stops Sammy"); }

    // Enemies run Sammy's own routines (enemies.cpp). Red bird, compared with level 1 of the original: starting at
    // x 500 facing left it walks to x 147 (44 steps of 8 px, 1 px every 2nd frame), pauses 34 frames, turns. Touching it
    // costs 2 health every 2nd frame (131 to start). Spikes kill outright; Sammy falls apart and appears at the start.
    // A rock stuns the bird for 142 frames. Rocks fly through floors.
    { Level f; f.load("quagmire3-level 1\nstart 40 340\nfloor 20,350 620,350\nenemy 3 500 323 left 1 45\n");   // Sammy's level 1 places it at x 500
      Sammy s = newSammy(f); int minX = 9999, turnAt = -1;
      for (int i = 0; i < 900; i++) { Input in; stepSammy(f, s, P, in); minX = std::min(minX, (int)s.foes[0].r.l); if (turnAt < 0 && s.foes[0].face == 1) turnAt = i; }
      check(minX == 147 && turnAt >= 704 + 30 && turnAt <= 704 + 38, "red bird walks 500 -> 147, pauses, turns round (as on level 1 of Sammy) [turn at " + std::to_string(turnAt) + "]");
      Level g; g.load("quagmire3-level 1\nstart 300 340\nfloor 20,350 620,350\nenemy 3 200 323 right 1 45\n");
      Sammy t = newSammy(g); int h0 = -1, h1 = -1;
      for (int i = 0; i < 600 && t.health == kHealthMax; i++) { Input in; stepSammy(g, t, P, in); }   // until the bird walks into him
      for (int i = 0; i < 30; i++) { Input in; stepSammy(g, t, P, in); if (i == 0) h0 = t.health; if (i == 20) h1 = t.health; }
      check(h0 - h1 == 20, "touching the red bird costs 2 health every 2nd frame, as in Sammy");
      Level st; st.load("quagmire3-level 1\nstart 300 340\nfloor 20,350 620,350\nenemy 8 288 347 right 10 11\n"); t = newSammy(st);
      int deadAt = -1, lostAt = -1;
      for (int i = 0; i < 600 && lostAt < 0; i++) { Input in; stepSammy(st, t, P, in); if (deadAt < 0 && t.health <= 0) deadAt = i; if (t.events & EV_LIFE_LOST) lostAt = i; }
      check(deadAt >= 0 && lostAt > deadAt && t.lives == 2 && t.health == kHealthMax && t.st == 1 && t.ammo == kAmmoStart,
            "spikes kill Sammy: he falls apart, then is back at the start appearing, with 10 rocks (" + std::to_string(lostAt - deadAt) + " frames)");
      Level k; k.load("quagmire3-level 1\nstart 100 350\nfloor 20,350 620,350\nenemy 3 200 323 left 1 45\n");
      Sammy u = newSammy(k); settle(k, u, P);
      Input fire; fire.firePressed = true; fire.aim = 9; stepSammy(k, u, P, fire);
      int stunFrames = 0; int bx = u.foes[0].r.l; bool hit = false;
      for (int i = 0; i < 400; i++) { Input in; stepSammy(k, u, P, in); if (u.foes[0].w6 >= 500) { stunFrames++; hit = true; if (u.foes[0].r.l != bx) hit = false; } bx = u.foes[0].r.l; }
      check(hit && stunFrames == kStunFrames && u.score == 100, "a rock stuns the red bird for 142 frames (100 points)");
      Level m; m.load("quagmire3-level 1\nstart 100 350\nfloor 20,350 620,350\n");
      Sammy v = newSammy(m); settle(m, v, P);
      stepSammy(m, v, P, fire); float lowest = 0; for (int i = 0; i < 80; i++) { Input in; stepSammy(m, v, P, in); for (auto& r : v.shots) lowest = std::max(lowest, r.y); }
      check(lowest > 360, "rocks fly through floors, as in Sammy"); }

    // every enemy type: placed on a test level, run for a minute and a half of play with Sammy rolling to and fro
    // and throwing; nothing may run off into nonsense (boxes stay near the screen or the enemy is gone)
    { int bad = 0; std::string which;
      for (int i = 0; i < kEnemyTypeCount; i++) {
          const EnemyInfo& in = kEnemyTypes[i];
          Enemy e; e.type = in.type; e.w6 = in.w6; e.wA = in.wA; setEnemyFacing(e, i % 2 == 0);
          e.x = 380; e.y = in.onFloor ? 300 + in.placeA : 220; if (e.type == 7) e.y = 200 + 6; if (e.type == 20) e.wA = 220; if (e.type == 24) e.y = 120;
          Level t; t.load("quagmire3-level 1\nstart 120 300\nfloor 20,300 620,300\nfloor 300,200 500,200\n"); t.enemies.push_back(e);
          Sammy s = newSammy(t); bool ok = true;
          for (int f = 0; f < 5400 && !s.dead; f++) { Input c; c.right = (f / 300) % 2 == 0; c.left = !c.right; c.firePressed = f % 90 == 0; c.aim = 9 - (f / 500) % 3;
              stepSammy(t, s, P, c);
              for (auto& fo : s.foes) if (fo.on && (fo.r.l < -2000 || fo.r.l > 3000 || fo.r.t < -2000 || fo.r.t > 3000)) ok = false; }
          if (!ok) { bad++; which += std::string(" ") + in.name; }
      }
      check(bad == 0, "every enemy type runs a long play-test without going wrong" + (bad ? " (" + which + ")" : std::string())); }

    printf("%d failed\n", fails);
    return fails ? 1 : 0;
}
