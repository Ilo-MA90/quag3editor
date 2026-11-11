// Quagmire 3 - levels and Sammy's movement.
// Units are Sammy's own: pixels on a 640 x 480 screen, one step per frame at 60 frames a second.
#pragma once
#include <string>
#include <vector>
#include <cmath>
#include <cstdint>
#include "enemies.h"

struct Vec2 { float x = 0, y = 0; };

// Movement settings. Defaults are the ones agreed in the Physics Lab (every dial at its top, 3-frame jump grace).
struct Params {
    float maxMult = 4.0f;     // top speed as a multiple of base speed
    float gain = 0.20f;       // speed gained per frame on a 45-degree (or steeper) downhill
    float taperSec = 3.0f;    // time for extra speed to fade back to base on flat ground
    float uphillSlow = 60;    // % slower than base on a 45-degree (or steeper) uphill
    float climbDrain = 0.40f; // extra speed lost per frame on a steep climb
    float boostSec = 6.0f;    // how long the boost item holds top speed
    float coyote = 3;         // frames after rolling off a ramp lip in which a jump still counts
};

constexpr float kBase = 2.0f;        // Sammy's base rolling speed (px/frame), as measured in Sammy
constexpr float kGrav = 0.264f;      // gravity giving Sammy's hop: about 19 px high, 24 frames in the air
constexpr float kHop = 3.17f;        // upward speed of a hop
constexpr float kFallMax = 9.0f;
constexpr int kGasMax = 655;         // Sammy's gas tank
constexpr int kFuelCan = 450;        // gas from one fuel can
constexpr float kRotorRise = 0.5f;   // rotor climb speed (Sammy: about 15 px every half second)
constexpr float kSammyHeight = 36;   // wheel contact to top of head
constexpr int kLevelW = 640, kLevelH = 480;

struct Seg { float x1, y1, x2, y2, len, tx, ty; };

struct Floor {
    std::vector<Vec2> pts;
    bool goal = false;
    std::vector<Seg> segs;   // rebuilt from pts by build()
    void build();
};

enum ItemType { ITEM_BOOST, ITEM_FUEL, ITEM_TYPES };
struct Item { int type = ITEM_BOOST; Vec2 p; };
struct Pad { int pair = 1; Vec2 p; };          // teleporter pad: the two pads with the same number are linked

struct Level {
    std::string name = "Untitled";
    int background = 1;                     // Sammy's level backgrounds 1-10
    Vec2 start{60, 60};
    std::vector<Floor> floors;
    std::vector<Item> items;
    std::vector<Pad> pads;
    std::vector<Enemy> enemies;
    void build() { for (auto& f : floors) f.build(); }
    std::string save() const;
    bool load(const std::string& text, std::string* err = nullptr);
    int nextPair() const;
};

struct Input {
    bool left = false, right = false, up = false, down = false, jumpPressed = false, rotorPressed = false;
    bool firePressed = false; int aim = 9;
    bool jumpHeld = false, fireHeld = false, rotorHeld = false;   // held down now (Sammy polls the keys every tick)   // aim band 1..17 as in Sammy: 9 = level, 1 = straight up, 17 = straight down
};
constexpr int kAimBands = 17, kAimLevel = 9, kMaxShots = 5;   // Sammy: 5 rocks in the air at once
constexpr int kRockSpeed = 8;            // Sammy: |dx| + |dy| = 8 px per move; rocks move every 2nd frame
constexpr int kAmmoStart = 10;           // Sammy starts a level with 10 rocks; each throw uses one
constexpr int kThrowDelay = 10;          // frames from pressing fire to the rock leaving Sammy's hand
// Sammy aims by the pointer's height on the screen: 17 bands of 28 px, band 9 (level) is y 174-201.
inline int aimBandFromY(float y) { int b = (int)std::floor((y - 174) / 28) + kAimLevel; return b < 1 ? 1 : b > kAimBands ? kAimBands : b; }
struct Shot { float x, y; int dx, dy, age; };   // a rock: centre, move per step (Sammy's aim), steps since thrown

struct Sammy {
    enum Mode { AIR, GROUND } mode = AIR;
    float x = 0, y = 0, vx = 0, vy = 0;
    int g = -1, s = -1; float along = 0;   // on the ground: floor, segment, distance along it
    int dir = 1, facing = 1; float sp = 0;
    int boost = 0, launchT = 99, leftG = -1; bool jumped = false;
    float takeoffX = 0; bool hasTakeoff = false; float lastJump = -1;
    int gas = 0; bool rotor = false; int rotorT = 0;
    bool ducking = false; int duckT = 0;
    int ammo = kAmmoStart, throwT = 0, throwAim = kAimLevel;
    float rollDist = 0; int animKind = 0, animT = 0, animFace = 1;   // for drawing: 1 = setting off, 2 = turning round
    int rotorT2 = 0;
    std::vector<Shot> shots;
    int padLock = -1;                      // pad just arrived on: ignored until Sammy rolls off it
    // health and lives, as in Sammy: 131 health, 3 lives; touching an enemy costs 1 health a frame
    int health = 131, lives = 3, respawnT = 0, hurtT = 0;
    // Sammy's own movement (sammy.cpp): his box, picture and state machine, as in the original game
    QR r, pr, fr;                          // box, box when last drawn, picture in the robot sheet
    int st = 0, sub = 1, face = 1;         // state, sub-state, facing (1 = right)
    bool held = false, jumpBuf = false, onPlat = false, launched = false;   // onPlat (-$1817) stays set once he has landed
    bool dieFlag = false, lifeLost = false, pickNow = false, kJump = false, kJumpPrev = false, fireOK = true; int pickItem = -1;
    std::vector<QR> pickable;              // items he could pick up (the level's, then dropped ones), set by the world each tick   // -$180F: he must die when next standing; a life was lost this tick; item being picked up
    int jumpJt = 1, plat = -1, jt = 0, lastDy = 0, edgeT = 99, aim = 9, prevAimGroup = 0;
    float mult = 1, fracX = 0;             // Quagmire 3's speed (a multiple of Sammy's 4 px a tick)
    bool kLeft = false, kRight = false, kDown = false, qJump = false, qFire = false, qRotor = false;
    bool runfold = false, throwNow = false; int rsub = 0, rst = 0;   // rotor unfolding / folding, blade picture
    std::vector<Foe> foes;
    std::vector<Plat> plats;               // the floors as Sammy's platforms (for the enemies)
    long score = 0; int boss = 0; uint32_t rng = 12345;
    struct Drop { int type; float x, y; bool on; };
    std::vector<Drop> drops;               // items dropped by enemies (Sammy's item types 1-13)
    std::vector<int> sounds;               // Sammy sound numbers asked for this frame
    bool won = false, dead = false; int t = 0;
    int padT = 0;   // dead = game over (no lives left)
    std::vector<bool> itemsLeft;
    std::vector<Vec2> trail;
    int events = 0;                        // bit flags of things that happened this frame (for sounds later)
};
constexpr int kHealthMax = 131, kStunFrames = 142, kRespawnFrames = 45;
enum { EV_HURT = 1024, EV_LIFE_LOST = 2048, EV_STUN = 4096, EV_FIRE = 256, EV_SHOT_HIT = 512, EV_JUMP = 1, EV_LAND = 2, EV_PICKUP = 4, EV_TELEPORT = 8, EV_ROTOR_ON = 16, EV_ROTOR_OFF = 32, EV_GOAL = 64, EV_FELL = 128 };

Sammy newSammy(const Level& L, Vec2 at);
inline Sammy newSammy(const Level& L) { return newSammy(L, L.start); }
void stepSammy(const Level& L, Sammy& s, const Params& P, const Input& in);
void sammyTick(const Level& L, Sammy& s, const Params& P, const Input& in);   // sammy.cpp: keys and the state machine
void sammyAfter(Sammy& s, const Input& in);                                    // sammy.cpp: rotor and aim (after the enemies)
void sammyNarrowing(const Sammy& s, int& dl, int& dr);
QR dropBox(int type, float x, float y);
Shot newRock(const Sammy& s);                                                  // a thrown rock, before its first step
bool moveRock(Shot& sh);                                                       // one step; false once off the screen                                        // a dropped item's box (CODE 5 $2BD2)                         // how CODE 2 $5B80 narrows his box now
void placeSammy(const Level& L, Sammy& s, Vec2 at);
std::vector<Plat> levelPlats(const Level& L);         // the floors as Sammy's platforms
bool loadParams(const std::string& text, Params& P);
std::string saveParams(const Params& P);
