// Quagmire 3 - levels and Sammy's movement.
// Units are Sammy's own: pixels on a 640 x 480 screen, one step per frame at 60 frames a second.
#pragma once
#include <string>
#include <vector>
#include <cmath>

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
    Vec2 start{60, 60};
    std::vector<Floor> floors;
    std::vector<Item> items;
    std::vector<Pad> pads;
    void build() { for (auto& f : floors) f.build(); }
    std::string save() const;
    bool load(const std::string& text, std::string* err = nullptr);
    int nextPair() const;
};

struct Input {
    bool left = false, right = false, up = false, down = false, jumpPressed = false, rotorPressed = false;
    bool firePressed = false; int aim = 9;   // aim band 1..17 as in Sammy: 9 = level, 1 = straight up, 17 = straight down
};
constexpr int kAimBands = 17, kAimLevel = 9, kMaxShots = 5;   // Sammy: 5 shots in the air at once
constexpr float kShotSpeed = 8;                                // Sammy: |dx| + |dy| = 8 px per frame
// Sammy aims by the pointer's height on the screen: 17 bands of 28 px, band 9 (level) is y 174-201.
inline int aimBandFromY(float y) { int b = (int)std::floor((y - 174) / 28) + kAimLevel; return b < 1 ? 1 : b > kAimBands ? kAimBands : b; }
struct Shot { float x, y, vx, vy; };

struct Sammy {
    enum Mode { AIR, GROUND } mode = AIR;
    float x = 0, y = 0, vx = 0, vy = 0;
    int g = -1, s = -1; float along = 0;   // on the ground: floor, segment, distance along it
    int dir = 1, facing = 1; float sp = 0;
    int boost = 0, launchT = 99, leftG = -1; bool jumped = false;
    float takeoffX = 0; bool hasTakeoff = false; float lastJump = -1;
    int gas = 0; bool rotor = false; int rotorT = 0;
    bool ducking = false;
    std::vector<Shot> shots;
    int padLock = -1;                      // pad just arrived on: ignored until Sammy rolls off it
    bool won = false, dead = false; int t = 0;
    std::vector<bool> itemsLeft;
    std::vector<Vec2> trail;
    int events = 0;                        // bit flags of things that happened this frame (for sounds later)
};
enum { EV_FIRE = 256, EV_SHOT_HIT = 512, EV_JUMP = 1, EV_LAND = 2, EV_PICKUP = 4, EV_TELEPORT = 8, EV_ROTOR_ON = 16, EV_ROTOR_OFF = 32, EV_GOAL = 64, EV_FELL = 128 };

Sammy newSammy(const Level& L, Vec2 at);
inline Sammy newSammy(const Level& L) { return newSammy(L, L.start); }
void stepSammy(const Level& L, Sammy& s, const Params& P, const Input& in);
bool loadParams(const std::string& text, Params& P);
std::string saveParams(const Params& P);
