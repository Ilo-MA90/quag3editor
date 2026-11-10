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
    for (int f = 0; f < frames && !s.won && !s.dead; f++) { Input in; plan(s, f, in); stepSammy(L, s, P, in); }
    return s;
}

// Frames (relative to rolling off the ramp lip) in which one jump press reaches the goal.
static std::vector<int> jumpWindow(const Level& L, const Params& P) {
    int lip = -1;
    { Sammy s = newSammy(L); for (int f = 0; f < 900 && lip < 0 && !s.dead; f++) { Input in; in.right = true; auto m = s.mode; stepSammy(L, s, P, in); if (m == Sammy::GROUND && s.mode == Sammy::AIR && s.x > 200) lip = f; } }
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

    // Sammy's flat hop at base speed (measured in Sammy: about 48 px)
    { Level f; f.load("quagmire3-level 1\nstart 40 320\nfloor 20,330 600,330\n");
      Sammy s = play(f, P, [](const Sammy&, int fr, Input& in) { in.right = fr < 140; in.jumpPressed = fr == 60; }, 200);
      check(std::fabs(s.lastJump - 46) <= 3, "flat hop distance " + std::to_string((int)std::lround(s.lastJump)) + " px (lab: 46)"); }

    // The Drop: jump window matches the Physics Lab (5 frames), hard version 2 frames, no jump falls short
    { auto w = jumpWindow(drop, P); std::string t; for (int v : w) t += std::to_string(v) + " ";
      check(w.size() == 5, "The Drop jump window " + std::to_string(w.size()) + " frames [ " + t + "] (lab: 5)"); }
    { auto w = jumpWindow(hard, P); check(w.size() == 2, "The Drop: Hard jump window " + std::to_string(w.size()) + " frames (lab: 2)"); }
    { Sammy s = play(drop, P, [](const Sammy&, int, Input& in) { in.right = true; }); check(s.dead, "The Drop without a jump falls short"); }

    // Boost Gap: needs the boost
    { auto jumpAtEdge = [](const Sammy& s, int, Input& in) { in.right = true; in.jumpPressed = s.mode == Sammy::GROUND && s.x > 292; };
      Sammy a = play(boost, P, jumpAtEdge); Level nb = boost; nb.items.clear(); Sammy b = play(nb, P, jumpAtEdge);
      check(a.won && !b.won, "Boost Gap: cleared with the boost, not without"); }

    // Hills: rolling right reaches the goal; speed goes above base downhill and below base uphill
    { float mx = 0, mn = 99; Sammy s = newSammy(hills);
      for (int f = 0; f < 1500 && !s.won && !s.dead; f++) { Input in; in.right = true; stepSammy(hills, s, P, in); if (s.mode == Sammy::GROUND && f > 30) { mx = std::max(mx, s.sp); mn = std::min(mn, s.sp); } }
      char b[96]; snprintf(b, sizeof b, "Hills: speed ranged %.1f to %.1f px/frame (base 2), goal reached", mn, mx);
      check(s.won && mx > 2.5f && mn < 1.5f, b); }

    // Pad Maze: rolling right through the pads, jumping the trap pad, reaches the goal; not jumping it drops Sammy in the pit
    { int tele = 0;
      auto run = [&](bool jumpTrap) { tele = 0; Sammy s = newSammy(maze);
        for (int f = 0; f < 2000 && !s.won && !s.dead; f++) { Input in; in.right = true;
          if (jumpTrap && s.mode == Sammy::GROUND && std::fabs(s.y - 250) < 2 && s.x > 82 && s.x < 92) in.jumpPressed = true;
          stepSammy(maze, s, P, in); if (s.events & EV_TELEPORT) tele++; }
        return s; };
      Sammy a = run(true); int ta = tele; Sammy b = run(false);
      check(a.won && ta == 4, "Pad Maze: through 4 pads to the goal (" + std::to_string(ta) + " teleports)");
      check(b.dead, "Pad Maze: rolling onto the trap pad drops Sammy in the pit"); }

    // Up and Over: fuel, rotor on, climb, fly right, sink onto the high goal; without fuel the rotor won't start
    { auto plan = [](const Sammy& s, int f, Input& in) {
          if (s.gas == 0 && !s.rotor) { in.right = s.x < 205; return; }
          if (!s.rotor && s.mode == Sammy::GROUND) { in.rotorPressed = (f % 2) == 0; return; }
          if (s.x < 460) { in.up = s.y > 130; in.right = s.y <= 140; } };
      Sammy a = play(rotor, P, plan, 3000);
      Level nf = rotor; nf.items.clear(); Sammy b = play(nf, P, [](const Sammy& s, int f, Input& in) { in.rotorPressed = f % 10 == 0; in.up = true; (void)s; }, 300);
      check(a.won, "Up and Over: fuel, rotor and flight reach the high goal (gas left " + std::to_string(a.gas) + ")");
      check(!b.rotor && b.mode == Sammy::GROUND, "Up and Over: no fuel, no rotor"); }

    // Shooting as in Sammy: pointer height aims (band 9 level, 1 straight up), 8 px per frame, 5 shots at once, shots stop at floors
    { Level f; f.load("quagmire3-level 1\nstart 100 320\nfloor 20,330 600,330\nfloor 300,200 300,329\n");
      check(aimBandFromY(188) == 9 && aimBandFromY(0) == 2 && aimBandFromY(479) == 17, "aim bands from the pointer's height match Sammy (y 188 level)");
      Sammy s = newSammy(f); for (int i = 0; i < 30; i++) { Input in; stepSammy(f, s, P, in); }
      Input fire; fire.firePressed = true; fire.aim = 9; stepSammy(f, s, P, fire);
      bool level = s.shots.size() == 1 && s.shots[0].vx == 8 && s.shots[0].vy == 0;
      int hit = 0; for (int i = 0; i < 60; i++) { Input in; stepSammy(f, s, P, in); if (s.events & EV_SHOT_HIT) hit++; }
      check(level && s.shots.empty() && hit == 1, "a level shot flies at 8 px/frame and stops at the wall");
      Input up; up.firePressed = true; up.aim = 1; stepSammy(f, s, P, up);
      check(s.shots.size() == 1 && s.shots[0].vx == 0 && s.shots[0].vy == -8, "aim band 1 fires straight up");
      for (int i = 0; i < 10; i++) { Input in; in.firePressed = true; in.aim = 5; stepSammy(f, s, P, in); }
      check(s.shots.size() == 5, "no more than 5 shots in the air");
      float x0 = s.x; for (int i = 0; i < 30; i++) { Input in; in.down = true; in.right = true; stepSammy(f, s, P, in); }
      check(s.ducking && std::fabs(s.x - x0) < 1, "ducking (S) stops Sammy"); }

    printf("%d failed\n", fails);
    return fails ? 1 : 0;
}
