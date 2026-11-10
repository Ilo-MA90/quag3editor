// Quagmire 3 - level editor and play-test, in one window.
// Edit mode: draw floors, place Sammy's start, the goal, items and teleporter pads. P plays the level, Esc comes back.
#define SDL_MAIN_HANDLED
#include "gfx.h"
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
int selftest(const std::string& dir);

// ---------------- colours ----------------
static const Col C_BG = rgb(0x121419), C_PANEL = rgb(0x1a1d25), C_LINE = rgb(0x2a2e3a), C_TEXT = rgb(0xebe8df), C_MUTED = rgb(0x9a9daa),
    C_FIELD = rgb(0x0d0f15), C_GRID = rgb(0x1b1f29), C_FLOOR = rgb(0xc9ccd4), C_FLOOR_UNDER = rgb(0xa3322a), C_GOAL = rgb(0x6fcf7a),
    C_GOAL_UNDER = rgb(0x2f8f43), C_YELLOW = rgb(0xf2c230), C_BLUE = rgb(0x3b6fd8), C_CYAN = rgb(0x4fd1e8), C_ORANGE = rgb(0xf08a3c),
    C_PAD = rgb(0xb07cf0), C_SEL = rgb(0xffffff), C_RED = rgb(0xe0574a);

// ---------------- files ----------------
static std::string readFile(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::stringstream ss; ss << f.rdbuf(); return ss.str(); }
static bool writeFile(const fs::path& p, const std::string& s) { std::ofstream f(p, std::ios::binary); f << s; return (bool)f; }

static fs::path homeDir() {
    if (const char* h = std::getenv("Q3_HOME")) return h;                    // tests: use another folder
    const char* home = std::getenv("HOME");
#ifdef _WIN32
    if (!home) home = std::getenv("USERPROFILE");
#endif
    return fs::path(home ? home : ".") / "Documents" / "Quagmire 3";
}
static fs::path bundledLevels() {
    char* b = SDL_GetBasePath();                                            // in the Mac app: .../Contents/Resources/
    fs::path p = b ? fs::path(b) / "levels" : fs::path("levels");
    SDL_free(b);
    return p;
}

// ---------------- the app ----------------
enum Tool { T_SELECT, T_FLOOR, T_START, T_GOAL, T_BOOST, T_FUEL, T_PAD, T_ERASE, T_COUNT };
static const char* kToolName[T_COUNT] = {"Select / move", "Floor", "Sammy's start", "Goal floor", "Boost item", "Fuel can", "Teleporter pads", "Erase"};
static const char* kToolKey[T_COUNT] = {"V", "F", "S", "O", "B", "U", "T", "E"};
static const SDL_Keycode kToolSym[T_COUNT] = {SDLK_v, SDLK_f, SDLK_s, SDLK_o, SDLK_b, SDLK_u, SDLK_t, SDLK_e};

struct Sel { enum K { NONE, START, FLOOR, POINT, ITEM, PAD } k = NONE; int i = -1, p = -1; };

struct Button { SDL_FRect rc; int id; };

struct App {
    SDL_Window* win = nullptr; SDL_Renderer* ren = nullptr; Gfx g;
    fs::path home, levelDir, paramsPath;
    std::vector<fs::path> files; int cur = 0;
    Level L; bool dirty = false; std::string status; Uint32 statusT = 0;
    Params P;
    std::vector<std::string> undo, redo;
    // editor
    Tool tool = T_SELECT; Sel sel; bool snap = true, showTrail = true, help = false;
    std::vector<Vec2> draft; bool drafting = false, pressing = false, draftFree = false;
    bool dragging = false, dragMoved = false; Vec2 dragFrom; std::string dragUndo;
    int padPending = -1;                                   // index of a placed pad waiting for its partner
    Uint32 lastClickT = 0; float lastClickX = -99, lastClickY = -99;
    bool renaming = false; std::string nameEdit;
    // play
    bool playing = false; Sammy sam; Input held; bool jumpQ = false, rotorQ = false, fireQ = false; int deadT = 0, playFrames = 0;
    float padAim = kAimLevel; bool padAiming = false; float padStickY = 0; bool trigHeld = false;   // controller aim (right stick), stays where it is left
    SDL_Cursor* crossCursor = nullptr; SDL_Cursor* arrowCursor = nullptr;
    std::vector<Vec2> lastTrail; std::string lastResult;
    SDL_GameController* pad = nullptr;
    // layout (window points)
    float W = 1280, H = 800, fx = 0, fy = 0, fs_ = 1, panelX = 0;
    std::vector<Button> buttons;
    float mx = 0, my = 0;                                  // mouse in window points
    // scripted test runs
    std::vector<std::string> script; size_t sline = 0; int swait = 0; bool quit = false;

    // ---------- coordinates ----------
    void layout() {
        int w, h; SDL_GetWindowSize(win, &w, &h); W = (float)w; H = (float)h;
        const float top = 52, m = 14, panelW = 286;
        panelX = W - panelW;
        float aw = panelX - 2 * m, ah = H - top - m - 24;
        fs_ = std::max(0.3f, std::min(aw / kLevelW, ah / kLevelH));
        fx = m + (aw - kLevelW * fs_) / 2; fy = top;
    }
    float sx(float x) const { return fx + x * fs_; }
    float sy(float y) const { return fy + y * fs_; }
    Vec2 toWorld(float px, float py) const { return {(px - fx) / fs_, (py - fy) / fs_}; }
    Vec2 mouseWorld(bool snapIt) const {
        Vec2 w = toWorld(mx, my);
        if (snapIt && snap) { w.x = std::round(w.x / 10) * 10; w.y = std::round(w.y / 10) * 10; }
        return w;
    }
    bool inField(float px, float py) const { return px >= fx && py >= fy && px < fx + kLevelW * fs_ && py < fy + kLevelH * fs_; }

    // ---------- files ----------
    void scanFiles() {
        files.clear();
        std::error_code ec;
        for (auto& e : fs::directory_iterator(levelDir, ec)) if (e.path().extension() == ".q3l") files.push_back(e.path());
        std::sort(files.begin(), files.end());
    }
    void setStatus(const std::string& s) { status = s; statusT = SDL_GetTicks(); }
    void loadParams() {
        P = Params();
        if (fs::exists(paramsPath)) ::loadParams(readFile(paramsPath), P);
        else writeFile(paramsPath, saveParams(P));
    }
    bool openLevel(int i) {
        if (files.empty()) return false;
        cur = std::max(0, std::min((int)files.size() - 1, i));
        std::string err; Level n;
        if (!n.load(readFile(files[cur]), &err)) { setStatus("Could not open " + files[cur].filename().string() + ": " + err); n = Level(); n.name = files[cur].stem().string(); }
        L = n; dirty = false; undo.clear(); redo.clear(); sel = Sel(); draft.clear(); drafting = false; padPending = -1;
        lastTrail.clear(); lastResult.clear();
        return true;
    }
    void save() {
        if (files.empty()) return;
        if (writeFile(files[cur], L.save())) { dirty = false; setStatus("Saved " + files[cur].filename().string()); }
        else setStatus("Could not save " + files[cur].string());
    }
    void autosave() { if (dirty) save(); }
    static int leadingNumber(const fs::path& p) { return std::atoi(p.filename().string().c_str()); }
    std::string fileNameFor(int number, const std::string& name) {
        std::string clean; for (char c : name) clean += (c == '/' || c == '\\' || c == ':') ? '-' : c;
        char b[16]; snprintf(b, sizeof b, "%03d ", number); return b + clean + ".q3l";
    }
    void newLevel() {
        autosave();
        int n = 0; for (auto& f : files) n = std::max(n, leadingNumber(f));
        Level fresh; fresh.name = "New Level";
        fresh.start = {60, 380}; Floor f; f.pts = {{20, 400}, {300, 400}}; fresh.floors.push_back(f);
        Floor gf; gf.pts = {{460, 400}, {620, 400}}; gf.goal = true; fresh.floors.push_back(gf); fresh.build();
        fs::path p = levelDir / fileNameFor(n + 1, fresh.name);
        writeFile(p, fresh.save()); scanFiles();
        for (size_t i = 0; i < files.size(); i++) if (files[i] == p) openLevel((int)i);
        setStatus("Made " + p.filename().string());
    }
    void renameLevel(const std::string& name) {
        if (name.empty() || files.empty()) return;
        pushUndo(); L.name = name; dirty = true;
        int num = leadingNumber(files[cur]);
        fs::path np = levelDir / fileNameFor(num, name);
        std::error_code ec;
        if (np != files[cur] && !fs::exists(np)) { fs::rename(files[cur], np, ec); if (!ec) files[cur] = np; }
        save(); scanFiles();
        for (size_t i = 0; i < files.size(); i++) if (files[i] == np) cur = (int)i;
    }

    // ---------- undo ----------
    void pushUndo() { undo.push_back(L.save()); if (undo.size() > 200) undo.erase(undo.begin()); redo.clear(); }
    void changed() { L.build(); dirty = true; }
    void doUndo() { if (undo.empty()) return; padPending = -1; redo.push_back(L.save()); L.load(undo.back()); undo.pop_back(); sel = Sel(); dirty = true; setStatus("Undone"); }
    void doRedo() { if (redo.empty()) return; padPending = -1; undo.push_back(L.save()); L.load(redo.back()); redo.pop_back(); sel = Sel(); dirty = true; setStatus("Redone"); }

    // ---------- hit tests (world units) ----------
    float pick() const { return 8 / fs_; }
    static float distSeg(Vec2 p, const Seg& s, float* along = nullptr) {
        float t = (p.x - s.x1) * s.tx + (p.y - s.y1) * s.ty; t = std::max(0.0f, std::min(s.len, t));
        float x = s.x1 + s.tx * t, y = s.y1 + s.ty * t; if (along) *along = t;
        return std::hypot(p.x - x, p.y - y);
    }
    Sel hitTest(Vec2 w) const {
        Sel best; float bd = 1e9f; float r = pick();
        auto consider = [&](Sel s, float d, float lim) { if (d < lim && d < bd) { bd = d; best = s; } };
        consider({Sel::START, 0, -1}, std::hypot(w.x - L.start.x, w.y - (L.start.y - 18)), r + 14);
        for (size_t i = 0; i < L.items.size(); i++) consider({Sel::ITEM, (int)i, -1}, std::hypot(w.x - L.items[i].p.x, w.y - L.items[i].p.y), r + 8);
        for (size_t i = 0; i < L.pads.size(); i++) consider({Sel::PAD, (int)i, -1}, std::hypot(w.x - L.pads[i].p.x, w.y - (L.pads[i].p.y - 3)), r + 8);
        if (best.k != Sel::NONE) return best;
        for (size_t i = 0; i < L.floors.size(); i++) for (size_t p = 0; p < L.floors[i].pts.size(); p++)
            consider({Sel::POINT, (int)i, (int)p}, std::hypot(w.x - L.floors[i].pts[p].x, w.y - L.floors[i].pts[p].y), r * 0.9f);
        if (best.k != Sel::NONE) return best;
        for (size_t i = 0; i < L.floors.size(); i++) for (auto& s : L.floors[i].segs) consider({Sel::FLOOR, (int)i, -1}, distSeg(w, s), r);
        return best;
    }
    // the floor surface under a point (within reach below it), for setting items and pads down on floors
    bool floorBelow(Vec2 w, float reach, float& y) const {
        bool f = false;
        for (auto& F : L.floors) for (auto& s : F.segs) {
            float x1 = std::min(s.x1, s.x2), x2 = std::max(s.x1, s.x2);
            if (w.x < x1 || w.x > x2 || std::fabs(s.tx) < 0.2f) continue;
            float yy = s.y1 + (w.x - s.x1) / s.tx * s.ty;
            if (yy >= w.y - 6 && yy - w.y <= reach && (!f || yy < y)) { y = yy; f = true; }
        }
        return f;
    }

    // ---------- floors ----------
    static void simplify(std::vector<Vec2>& pts, float eps) {           // fewer points, same shape (Ramer-Douglas-Peucker)
        if (pts.size() < 3) return;
        std::vector<bool> keep(pts.size(), false); keep.front() = keep.back() = true;
        std::vector<std::pair<size_t, size_t>> st{{0, pts.size() - 1}};
        while (!st.empty()) {
            auto [a, b] = st.back(); st.pop_back();
            Seg s{pts[a].x, pts[a].y, pts[b].x, pts[b].y, 0, 0, 0};
            float dx = s.x2 - s.x1, dy = s.y2 - s.y1; s.len = std::hypot(dx, dy); if (s.len < 1e-3f) s.len = 1e-3f; s.tx = dx / s.len; s.ty = dy / s.len;
            float md = 0; size_t mi = a;
            for (size_t i = a + 1; i < b; i++) { float d = distSeg(pts[i], s); if (d > md) { md = d; mi = i; } }
            if (md > eps) { keep[mi] = true; st.push_back({a, mi}); st.push_back({mi, b}); }
        }
        std::vector<Vec2> o; for (size_t i = 0; i < pts.size(); i++) if (keep[i]) o.push_back(pts[i]);
        pts = o;
    }
    static void smooth(std::vector<Vec2>& pts) {                         // rounder curve through the same area (Chaikin), ends kept
        if (pts.size() < 3) return;
        for (int it = 0; it < 2; it++) {
            std::vector<Vec2> o{pts.front()};
            for (size_t i = 0; i + 1 < pts.size(); i++) {
                Vec2 a = pts[i], b = pts[i + 1];
                o.push_back({a.x * 0.75f + b.x * 0.25f, a.y * 0.75f + b.y * 0.25f});
                o.push_back({a.x * 0.25f + b.x * 0.75f, a.y * 0.25f + b.y * 0.75f});
            }
            o.push_back(pts.back()); pts = o;
        }
        simplify(pts, 0.25f);
    }
    void finishFloor() {
        if (draftFree) simplify(draft, 0.6f);
        if (draft.size() >= 2) { pushUndo(); Floor f; f.pts = draft; L.floors.push_back(f); changed(); sel = {Sel::FLOOR, (int)L.floors.size() - 1, -1}; setStatus("Floor added - press M to smooth it into a curve"); }
        draft.clear(); drafting = false; pressing = false; draftFree = false;
    }

    // ---------- play ----------
    void startPlay(bool fromMouse) {
        if (drafting) finishFloor();
        autosave(); loadParams(); L.build();
        Vec2 at = L.start;
        if (fromMouse && inField(mx, my)) at = toWorld(mx, my);
        sam = newSammy(L, at); playing = true; deadT = 0; playFrames = 0; held = Input(); jumpQ = rotorQ = fireQ = false; padAiming = false;
        if (crossCursor) SDL_SetCursor(crossCursor);
    }
    void stopPlay() {
        playing = false; lastTrail = sam.trail;
        if (arrowCursor) SDL_SetCursor(arrowCursor);
        char b[128];
        if (sam.won) snprintf(b, sizeof b, "Reached the goal in %.2f s", playFrames / 60.0);
        else if (sam.dead) snprintf(b, sizeof b, "Fell off after %.2f s", playFrames / 60.0);
        else snprintf(b, sizeof b, "Stopped after %.2f s", playFrames / 60.0);
        lastResult = b;
    }
    void stepPlay() {
        Input in = held; in.jumpPressed = jumpQ; in.rotorPressed = rotorQ; in.firePressed = fireQ; jumpQ = rotorQ = fireQ = false;
        in.aim = aimNow();
        if (sam.dead) { if (++deadT > 50) { Vec2 st = L.start; lastTrail = sam.trail; sam = newSammy(L, st); deadT = 0; playFrames = 0; } return; }
        if (sam.won) return;
        stepSammy(L, sam, P, in); playFrames++;
    }

    // ---------- input ----------
    int aimNow() const { return padAiming ? (int)std::lround(padAim) : aimBandFromY(toWorld(mx, my).y); }   // Sammy: the pointer's height aims
    void selectTool(Tool t) {
        if (drafting) finishFloor();
        if (padPending >= 0 && t != T_PAD) { cancelPad(); }
        tool = t; sel = Sel();
    }
    void cancelPad() { if (padPending >= 0 && padPending < (int)L.pads.size()) { L.pads.erase(L.pads.begin() + padPending); changed(); } padPending = -1; }
    void deleteSel() {
        if (sel.k == Sel::NONE) return;
        pushUndo();
        if (sel.k == Sel::FLOOR) L.floors.erase(L.floors.begin() + sel.i);
        else if (sel.k == Sel::POINT) { auto& f = L.floors[sel.i]; if (f.pts.size() > 2) f.pts.erase(f.pts.begin() + sel.p); else L.floors.erase(L.floors.begin() + sel.i); }
        else if (sel.k == Sel::ITEM) L.items.erase(L.items.begin() + sel.i);
        else if (sel.k == Sel::PAD) { int pr = L.pads[sel.i].pair; L.pads.erase(std::remove_if(L.pads.begin(), L.pads.end(), [&](const Pad& p) { return p.pair == pr; }), L.pads.end()); }
        else { undo.pop_back(); return; }                                // the start can't be deleted
        sel = Sel(); changed();
    }
    void nudge(float dx, float dy) {
        if (sel.k == Sel::NONE) return;
        pushUndo(); moveSel(dx, dy); changed();
    }
    void moveSel(float dx, float dy) {
        if (sel.k == Sel::START) { L.start.x += dx; L.start.y += dy; }
        else if (sel.k == Sel::FLOOR) for (auto& p : L.floors[sel.i].pts) { p.x += dx; p.y += dy; }
        else if (sel.k == Sel::POINT) { L.floors[sel.i].pts[sel.p].x += dx; L.floors[sel.i].pts[sel.p].y += dy; }
        else if (sel.k == Sel::ITEM) { L.items[sel.i].p.x += dx; L.items[sel.i].p.y += dy; }
        else if (sel.k == Sel::PAD) { L.pads[sel.i].p.x += dx; L.pads[sel.i].p.y += dy; }
    }

    void mouseDown(int button, bool dbl) {
        // panel buttons
        for (auto& b : buttons) if (mx >= b.rc.x && my >= b.rc.y && mx < b.rc.x + b.rc.w && my < b.rc.y + b.rc.h) { pressButton(b.id); return; }
        if (playing) { if (button == SDL_BUTTON_LEFT) { fireQ = true; padAiming = false; } return; }
        if (!inField(mx, my)) return;
        Vec2 w = mouseWorld(false), ws = mouseWorld(true);
        if (button == SDL_BUTTON_RIGHT) { if (drafting) finishFloor(); else if (padPending >= 0) cancelPad(); return; }
        switch (tool) {
        case T_SELECT: {
            sel = hitTest(w);
            if (dbl && sel.k == Sel::FLOOR) {                              // double-click a floor: add a bend point there
                auto& f = L.floors[sel.i]; float best = 1e9f; size_t at = 0;
                for (size_t i = 0; i + 1 < f.pts.size(); i++) { Seg s{f.pts[i].x, f.pts[i].y, f.pts[i + 1].x, f.pts[i + 1].y, 0, 0, 0}; float dx = s.x2 - s.x1, dy = s.y2 - s.y1; s.len = std::max(1e-3f, std::hypot(dx, dy)); s.tx = dx / s.len; s.ty = dy / s.len; float d = distSeg(w, s); if (d < best) { best = d; at = i + 1; } }
                pushUndo(); f.pts.insert(f.pts.begin() + at, w); changed(); sel = {Sel::POINT, sel.i, (int)at}; setStatus("Point added - drag it to bend the floor");
                return;
            }
            if (sel.k != Sel::NONE) { dragging = true; dragMoved = false; dragFrom = (sel.k == Sel::POINT) ? ws : w; dragUndo = L.save(); }
            break;
        }
        case T_FLOOR:
            if (dbl && drafting) { finishFloor(); return; }
            if (!drafting) { drafting = true; draft.clear(); draftFree = false; }
            if (draft.empty() || std::hypot(draft.back().x - ws.x, draft.back().y - ws.y) > 2) draft.push_back(ws);
            pressing = true;
            break;
        case T_START: pushUndo(); { float y; L.start = floorBelow(w, 200, y) ? Vec2{w.x, y - 4} : w; } changed(); break;
        case T_GOAL: {
            Sel s = hitTest(w);
            if (s.k == Sel::FLOOR || s.k == Sel::POINT) { pushUndo(); L.floors[s.i].goal = !L.floors[s.i].goal; changed(); setStatus(L.floors[s.i].goal ? "That floor is now a goal" : "That floor is no longer a goal"); }
            else setStatus("Click a floor to make it the goal");
            break;
        }
        case T_BOOST: case T_FUEL: {
            pushUndo(); Item it; it.type = tool == T_BOOST ? ITEM_BOOST : ITEM_FUEL; float y;
            it.p = floorBelow(w, 120, y) ? Vec2{ws.x, y - 12} : w;
            L.items.push_back(it); changed(); break;
        }
        case T_PAD: {
            float y; Pad p; p.p = floorBelow(w, 120, y) ? Vec2{ws.x, y} : w;
            if (padPending < 0) { pushUndo(); p.pair = L.nextPair(); L.pads.push_back(p); padPending = (int)L.pads.size() - 1; setStatus("Now click where pad " + std::to_string(p.pair) + " leads to"); }
            else { p.pair = L.pads[padPending].pair; L.pads.push_back(p); padPending = -1; setStatus("Pads " + std::to_string(p.pair) + " linked - each one leads to the other"); }
            changed(); break;
        }
        case T_ERASE: { Sel s = hitTest(w); if (s.k != Sel::NONE && s.k != Sel::START) { sel = s; if (sel.k == Sel::POINT) sel.k = Sel::FLOOR; deleteSel(); } break; }
        default: break;
        }
    }
    void mouseMove() {
        if (playing) return;
        if (tool == T_FLOOR && drafting && pressing) {                     // dragging while drawing: a freehand curve
            Vec2 w = mouseWorld(false);
            if (std::hypot(draft.back().x - w.x, draft.back().y - w.y) >= 6) { draft.push_back(w); draftFree = true; }
        }
        if (dragging) {
            Vec2 w = mouseWorld(sel.k == Sel::POINT);
            float dx = w.x - dragFrom.x, dy = w.y - dragFrom.y;
            if (dx || dy) { moveSel(dx, dy); dragFrom = w; dragMoved = true; L.build(); }
        }
    }
    void mouseUp() {
        pressing = false;
        if (dragging) {
            dragging = false;
            if (dragMoved) { undo.push_back(dragUndo); redo.clear(); changed(); }
        }
    }

    enum { B_TOOL0 = 100, B_PLAY = 1, B_SAVE, B_NEW, B_PREV, B_NEXT, B_RENAME, B_UNDO, B_REDO, B_SNAP, B_SMOOTH, B_HELP, B_FOLDER };
    void pressButton(int id) {
        if (id >= B_TOOL0 && id < B_TOOL0 + T_COUNT) { selectTool((Tool)(id - B_TOOL0)); return; }
        switch (id) {
        case B_PLAY: if (playing) stopPlay(); else startPlay(false); break;
        case B_SAVE: save(); break;
        case B_NEW: newLevel(); break;
        case B_PREV: autosave(); openLevel(cur - 1); break;
        case B_NEXT: autosave(); openLevel(cur + 1); break;
        case B_RENAME: startRename(); break;
        case B_UNDO: doUndo(); break;
        case B_REDO: doRedo(); break;
        case B_SNAP: snap = !snap; break;
        case B_SMOOTH: smoothSel(); break;
        case B_HELP: help = !help; break;
        case B_FOLDER: setStatus("Levels are in " + levelDir.string()); break;
        }
    }
    void smoothSel() {
        if (sel.k != Sel::FLOOR && sel.k != Sel::POINT) { setStatus("Select a floor first, then press M to smooth it"); return; }
        pushUndo(); smooth(L.floors[sel.i].pts); sel = {Sel::FLOOR, sel.i, -1}; changed(); setStatus("Floor smoothed");
    }
    void startRename() { if (playing) return; renaming = true; nameEdit = L.name; SDL_StartTextInput(); }

    void key(SDL_Keycode k, Uint16 mod, bool down, bool repeat) {
        bool cmd = (mod & (KMOD_GUI | KMOD_CTRL)) != 0, shift = (mod & KMOD_SHIFT) != 0;
        if (renaming) {
            if (!down) return;
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { renaming = false; SDL_StopTextInput(); renameLevel(nameEdit); }
            else if (k == SDLK_ESCAPE) { renaming = false; SDL_StopTextInput(); }
            else if (k == SDLK_BACKSPACE && !nameEdit.empty()) nameEdit.pop_back();
            return;
        }
        if (playing) {
            bool* h = nullptr;
            if (k == SDLK_a || k == SDLK_LEFT) h = &held.left;              // Sammy's own default keys: A D S W, Space, Q
            else if (k == SDLK_d || k == SDLK_RIGHT) h = &held.right;
            else if (k == SDLK_w || k == SDLK_UP) h = &held.up;
            else if (k == SDLK_s || k == SDLK_DOWN) h = &held.down;
            if (h) { *h = down; return; }
            if (!down || repeat) return;
            if (k == SDLK_SPACE) jumpQ = true;
            else if (k == SDLK_q) rotorQ = true;
            else if (k == SDLK_r) { lastTrail = sam.trail; sam = newSammy(L); deadT = 0; playFrames = 0; }
            else if (k == SDLK_ESCAPE || k == SDLK_p || k == SDLK_TAB) stopPlay();
            return;
        }
        if (!down) return;
        if (cmd) {
            if (k == SDLK_s) save();
            else if (k == SDLK_z && shift) doRedo();
            else if (k == SDLK_z) doUndo();
            else if (k == SDLK_y) doRedo();
            else if (k == SDLK_n) newLevel();
            return;
        }
        for (int t = 0; t < T_COUNT; t++) if (k == kToolSym[t]) { selectTool((Tool)t); return; }
        switch (k) {
        case SDLK_p: case SDLK_TAB: startPlay(shift); break;
        case SDLK_RETURN: case SDLK_KP_ENTER: if (drafting) finishFloor(); break;
        case SDLK_ESCAPE: if (drafting) { draft.clear(); drafting = false; } else if (padPending >= 0) cancelPad(); else sel = Sel(); break;
        case SDLK_DELETE: case SDLK_BACKSPACE: if (drafting && !draft.empty()) { draft.pop_back(); if (draft.empty()) drafting = false; } else deleteSel(); break;
        case SDLK_m: smoothSel(); break;
        case SDLK_g: snap = !snap; setStatus(snap ? "Snap to grid on (10 px)" : "Snap to grid off"); break;
        case SDLK_l: showTrail = !showTrail; break;
        case SDLK_h: case SDLK_SLASH: help = !help; break;
        case SDLK_r: startRename(); break;
        case SDLK_LEFTBRACKET: autosave(); openLevel(cur - 1); break;
        case SDLK_RIGHTBRACKET: autosave(); openLevel(cur + 1); break;
        case SDLK_LEFT: nudge(shift ? -10.0f : -1.0f, 0); break;
        case SDLK_RIGHT: nudge(shift ? 10.0f : 1.0f, 0); break;
        case SDLK_UP: nudge(0, shift ? -10.0f : -1.0f); break;
        case SDLK_DOWN: nudge(0, shift ? 10.0f : 1.0f); break;
        default: break;
        }
    }
    void padButton(Uint8 b, bool down) {                                    // game controller
        if (!playing) { if (down && b == SDL_CONTROLLER_BUTTON_START) startPlay(false); return; }
        switch (b) {
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: held.left = down; break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: held.right = down; break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: held.up = down; break;
        case SDL_CONTROLLER_BUTTON_A: case SDL_CONTROLLER_BUTTON_B: if (down) jumpQ = true; break;
        case SDL_CONTROLLER_BUTTON_X: case SDL_CONTROLLER_BUTTON_Y: if (down) rotorQ = true; break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: if (down) fireQ = true; break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: held.down = down; break;
        case SDL_CONTROLLER_BUTTON_START: if (down) stopPlay(); break;
        case SDL_CONTROLLER_BUTTON_BACK: if (down) { sam = newSammy(L); playFrames = 0; } break;
        default: break;
        }
    }

    // ---------- drawing ----------
    void drawFloor(const Floor& f, bool hi) {
        if (f.pts.size() < 2) return;
        float t = std::max(2.0f, 3 * fs_);
        Col under = f.goal ? C_GOAL_UNDER : C_FLOOR_UNDER, top = f.goal ? C_GOAL : C_FLOOR;
        for (size_t i = 0; i + 1 < f.pts.size(); i++) g.line(sx(f.pts[i].x), sy(f.pts[i].y) + t, sx(f.pts[i + 1].x), sy(f.pts[i + 1].y) + t, t, under);
        for (size_t i = 0; i + 1 < f.pts.size(); i++) g.line(sx(f.pts[i].x), sy(f.pts[i].y), sx(f.pts[i + 1].x), sy(f.pts[i + 1].y), t, hi ? C_SEL : top);
        if (f.goal) {                                                       // flag in the middle of a goal floor
            Vec2 a = f.pts.front(), b = f.pts.back(); float x = (a.x + b.x) / 2; float y; Level tmp; (void)tmp;
            y = std::min(a.y, b.y);
            float px = sx(x), py = sy(y);
            g.rect(px - 1, py - 34 * fs_, 2, 34 * fs_, C_GOAL);
            g.poly({{px + 1, py - 34 * fs_}, {px + 15 * fs_, py - 28 * fs_}, {px + 1, py - 22 * fs_}}, C_GOAL);
        }
    }
    void drawSammy(float wx, float wy, int f, float spin, bool fast, bool boosted, bool rotor, Uint8 a = 255, bool duck = false) {
        float k = fs_; float x = sx(wx), y = sy(wy);
        const float dk = duck ? 9.0f : 0.0f;   // ducking: body and head lower
        auto R = [&](float ox, float oy, float w, float h, Col c) { c.a = a; g.rect(x + ox * k, y + oy * k, w * k, h * k, c); };
        if (fast) { Col c = C_CYAN; c.a = 140; for (int i = 1; i <= 3; i++) g.line(x - f * (8 + i * 5) * k, y - (10 + i * 6) * k, x - f * (18 + i * 7) * k, y - (10 + i * 6) * k, 2 * k, c, false); }
        Col wh = rgb(0x111111, a), rim = rgb(0xe8e8e8, a);
        g.circle(x, y - 5 * k, 5 * k, wh); g.ring(x, y - 5 * k, 4 * k, 1.2f * k, rim);
        g.line(x, y - 5 * k, x + 4 * k * std::cos(spin), y - 5 * k + 4 * k * std::sin(spin), 1.2f * k, rim, false);
        R(-1, -14, 2, 6 - dk * 0.4f, C_BLUE); R(-5, -28 + dk, 10, 14 - dk * 0.4f, C_YELLOW); R(f > 0 ? 4 : -8, -25 + dk, 4, 5, C_BLUE); R(-4, -37 + dk, 8, 8, C_YELLOW); R(f > 0 ? 0 : -4, -35 + dk, 4, 2, rgb(0x1a1a1a));
        if (rotor) { Col c = C_SEL; c.a = a; float s2 = std::sin(spin * 3); R(-1, -42, 2, 5, C_BLUE); g.line(x - 10 * k * s2, y - 42 * k, x + 10 * k * s2, y - 42 * k, 1.5f * k, c, false); }
        if (boosted) { Col c = C_CYAN; c.a = (Uint8)(a * 0.8f); g.ring(x, y - 20 * k, 22 * k, 1.5f * k, c); }
    }
    void drawItem(const Item& it, Uint8 a = 255) {
        float x = sx(it.p.x), y = sy(it.p.y), k = fs_;
        if (it.type == ITEM_BOOST) {
            Col c = C_CYAN; c.a = a;
            g.poly({{x, y - 9 * k}, {x + 7 * k, y}, {x, y + 9 * k}, {x - 7 * k, y}}, c);
            g.text(">>", x - g.textWidth(">>", 9 * k, true) / 2, y - 5.5f * k, 9 * k, C_FIELD, true);
        } else {
            Col c = C_ORANGE; c.a = a;
            g.rect(x - 6 * k, y - 8 * k, 12 * k, 16 * k, c); g.rect(x - 2 * k, y - 11 * k, 5 * k, 3 * k, c);
            g.text("F", x - g.textWidth("F", 10 * k, true) / 2, y - 6 * k, 10 * k, C_FIELD, true);
        }
    }
    void drawPad(const Pad& p, bool hi) {
        float x = sx(p.p.x), y = sy(p.p.y), k = fs_;
        Col c = hi ? C_SEL : C_PAD;
        g.rect(x - 9 * k, y - 4 * k, 18 * k, 4 * k, c);
        Col glow = C_PAD; glow.a = 70; g.rect(x - 7 * k, y - 16 * k, 14 * k, 12 * k, glow);
        std::string n = std::to_string(p.pair);
        g.text(n, x - g.textWidth(n, 11 * k, true) / 2, y - 16 * k, 11 * k, C_TEXT, true);
    }

    void drawField() {
        SDL_FRect fr{fx, fy, kLevelW * fs_, kLevelH * fs_};
        g.rect(fr.x, fr.y, fr.w, fr.h, C_FIELD);
        g.clip(&fr);
        for (int x = 0; x <= kLevelW; x += 32) g.rect(sx((float)x), fy, 1, fr.h, C_GRID);
        for (int y = 0; y <= kLevelH; y += 32) g.rect(fx, sy((float)y), fr.w, 1, C_GRID);
        // last run's path
        const auto& tr = playing ? sam.trail : lastTrail;
        if ((showTrail || playing) && tr.size() > 1) { Col c = C_YELLOW; c.a = playing ? 50 : 80; for (size_t i = 1; i < tr.size(); i += 1) if (i % 3 == 0) g.line(sx(tr[i - 1].x), sy(tr[i - 1].y - 5), sx(tr[i].x), sy(tr[i].y - 5), 1.5f, c, false); }
        // pad links
        if (!playing) for (size_t i = 0; i < L.pads.size(); i++) for (size_t j = i + 1; j < L.pads.size(); j++) if (L.pads[i].pair == L.pads[j].pair) {
            Col c = C_PAD; c.a = (sel.k == Sel::PAD && (sel.i == (int)i || sel.i == (int)j)) ? 220 : 70;
            g.dashed(sx(L.pads[i].p.x), sy(L.pads[i].p.y - 8), sx(L.pads[j].p.x), sy(L.pads[j].p.y - 8), 1.5f, c);
        }
        for (size_t i = 0; i < L.floors.size(); i++) drawFloor(L.floors[i], !playing && (sel.k == Sel::FLOOR || sel.k == Sel::POINT) && sel.i == (int)i);
        for (size_t i = 0; i < L.pads.size(); i++) drawPad(L.pads[i], !playing && sel.k == Sel::PAD && L.pads[sel.i].pair == L.pads[i].pair);
        for (size_t i = 0; i < L.items.size(); i++) if (!playing || (i < sam.itemsLeft.size() && sam.itemsLeft[i])) drawItem(L.items[i]);
        if (!playing) {
            // edit handles
            if (sel.k == Sel::FLOOR || sel.k == Sel::POINT) for (size_t p = 0; p < L.floors[sel.i].pts.size(); p++) {
                auto& q = L.floors[sel.i].pts[p]; bool on = sel.k == Sel::POINT && sel.p == (int)p;
                g.rect(sx(q.x) - 3.5f, sy(q.y) - 3.5f, 7, 7, on ? C_YELLOW : C_SEL); g.rect(sx(q.x) - 2, sy(q.y) - 2, 4, 4, C_FIELD);
            }
            Sel hov = (tool == T_SELECT || tool == T_ERASE || tool == T_GOAL) && inField(mx, my) && !dragging ? hitTest(mouseWorld(false)) : Sel();
            if (hov.k == Sel::FLOOR || hov.k == Sel::POINT) { Col c = tool == T_ERASE ? C_RED : C_YELLOW; c.a = 120; auto& f = L.floors[hov.i]; for (size_t i = 0; i + 1 < f.pts.size(); i++) g.line(sx(f.pts[i].x), sy(f.pts[i].y), sx(f.pts[i + 1].x), sy(f.pts[i + 1].y), 7, c); }
            if (hov.k == Sel::ITEM || hov.k == Sel::PAD || hov.k == Sel::START) { Vec2 p = hov.k == Sel::ITEM ? L.items[hov.i].p : hov.k == Sel::PAD ? Vec2{L.pads[hov.i].p.x, L.pads[hov.i].p.y - 6} : Vec2{L.start.x, L.start.y - 18}; Col c = tool == T_ERASE ? C_RED : C_YELLOW; g.ring(sx(p.x), sy(p.y), 16 * fs_, 1.5f, c); }
            // the floor being drawn
            if (drafting && !draft.empty()) {
                for (size_t i = 0; i + 1 < draft.size(); i++) g.line(sx(draft[i].x), sy(draft[i].y), sx(draft[i + 1].x), sy(draft[i + 1].y), 3, C_YELLOW);
                Vec2 m = mouseWorld(!pressing);
                if (!pressing) g.dashed(sx(draft.back().x), sy(draft.back().y), sx(m.x), sy(m.y), 2, C_YELLOW);
                for (auto& q : draft) if (draft.size() < 40) g.rect(sx(q.x) - 2, sy(q.y) - 2, 4, 4, C_SEL);
            }
            // Sammy at the start
            bool startSel = sel.k == Sel::START;
            drawSammy(L.start.x, L.start.y, 1, 0, false, false, false, 200);
            if (startSel) g.ring(sx(L.start.x), sy(L.start.y - 18), 18 * fs_, 2, C_SEL);
            g.text("START", sx(L.start.x) - g.textWidth("START", 10, true) / 2, sy(L.start.y) + 6, 10, C_MUTED, true);
            // cursor preview for placing tools
            if (inField(mx, my) && (tool == T_FLOOR || tool == T_START || tool == T_BOOST || tool == T_FUEL || tool == T_PAD)) {
                Vec2 m = mouseWorld(true); Col c = C_SEL; c.a = 120;
                g.line(sx(m.x) - 6, sy(m.y), sx(m.x) + 6, sy(m.y), 1, c, false); g.line(sx(m.x), sy(m.y) - 6, sx(m.x), sy(m.y) + 6, 1, c, false);
            }
        } else {
            float spin = sam.t * std::max(0.2f, sam.sp) / 5.0f;
            bool fast = sam.mode == Sammy::GROUND ? sam.sp > kBase * 1.15f : std::hypot(sam.vx, sam.vy) > kBase * 1.6f;
            drawSammy(sam.x, sam.y, sam.facing, spin, fast, sam.boost > 0, sam.rotor, 255, sam.ducking);
            // aim line from Sammy's arm, and the shots
            if (!sam.won && !sam.dead) {
                int b = aimNow(); float vy = (float)(b - kAimLevel), vx = (kShotSpeed - std::fabs(vy)) * sam.facing, l = std::hypot(vx, vy);
                float ax = sam.x + sam.facing * 6.0f, ay = sam.y - (sam.ducking ? 14.0f : 23.0f);
                Col c = C_SEL; c.a = 90; g.dashed(sx(ax + vx / l * 10), sy(ay + vy / l * 10), sx(ax + vx / l * 34), sy(ay + vy / l * 34), 1.5f, c, 4, 4);
            }
            for (auto& sh : sam.shots) { float l = std::hypot(sh.vx, sh.vy); g.line(sx(sh.x - sh.vx / l * 7), sy(sh.y - sh.vy / l * 7), sx(sh.x), sy(sh.y), 3 * fs_, C_SEL); g.circle(sx(sh.x), sy(sh.y), 2.2f * fs_, C_YELLOW); }
        }
        g.clip(nullptr);
        g.frame(fr.x - 1, fr.y - 1, fr.w + 2, fr.h + 2, playing ? C_YELLOW : C_LINE);
        if (playing) drawPlayHud(fr);
    }
    void drawPlayHud(const SDL_FRect& fr) {
        // speed and gas along the top of the playfield
        float y = fr.y + 8, x = fr.x + 10;
        g.roundRect(x - 4, y - 4, 510, 30, 6, rgb(0x0a0c11, 200));
        float v = sam.mode == Sammy::GROUND ? sam.sp : std::fabs(sam.vx);
        char b[64]; snprintf(b, sizeof b, "Speed %.1fx", v / kBase);
        g.text(b, x + 4, y + 2, 14, v > kBase * 1.05f ? C_CYAN : C_TEXT, true);
        g.rect(x + 104, y + 8, 80, 6, C_LINE); g.rect(x + 104, y + 8, std::min(80.0f, 80 * v / (kBase * P.maxMult)), 6, v > kBase * 1.05f ? C_CYAN : C_YELLOW);
        g.text("Gas", x + 200, y + 2, 14, C_TEXT, true);
        g.rect(x + 232, y + 8, 110, 6, C_LINE); g.rect(x + 232, y + 8, 110.0f * sam.gas / kGasMax, 6, sam.rotor ? C_ORANGE : rgb(0x6fcf7a));
        { int ab = aimNow(); snprintf(b, sizeof b, "Aim %+d", kAimLevel - ab); g.text(b, x + 370, y + 2, 14, C_TEXT, true);
          for (int i = 0; i < kMaxShots; i++) g.circle(x + 440 + i * 12, y + 11, 4, i < kMaxShots - (int)sam.shots.size() ? C_YELLOW : C_LINE); }
        snprintf(b, sizeof b, "%.2f s", playFrames / 60.0); g.text(b, fr.x + fr.w - 10 - g.textWidth(b, 14, true), y + 2, 14, C_TEXT, true);
        if (sam.won || sam.dead) {
            g.rect(fr.x, fr.y + fr.h / 2 - 50, fr.w, 100, rgb(0x0a0c11, 210));
            const char* t = sam.won ? "GOAL!" : "Fell off";
            g.text(t, fr.x + fr.w / 2 - g.textWidth(t, 40, true) / 2, fr.y + fr.h / 2 - 40, 40, sam.won ? C_GOAL : C_RED, true);
            const char* s2 = sam.won ? "R to play again   Esc to edit" : "Back to the start...";
            g.text(s2, fr.x + fr.w / 2 - g.textWidth(s2, 15) / 2, fr.y + fr.h / 2 + 12, 15, C_TEXT);
        }
    }
    bool button(float x, float y, float w, float h, int id, const std::string& label, bool on = false, const char* keyHint = nullptr, Col swatch = {0, 0, 0, 0}) {
        bool hov = mx >= x && my >= y && mx < x + w && my < y + h;
        g.roundRect(x, y, w, h, 6, on ? rgb(0x2c3242) : hov ? rgb(0x232733) : C_PANEL);
        if (on) g.frame(x, y, w, h, C_YELLOW);
        float tx = x + 10;
        if (swatch.a) { g.roundRect(x + 9, y + h / 2 - 5, 10, 10, 2, swatch); tx = x + 26; }
        g.text(label, tx, y + h / 2 - 8.5f, 14, on ? C_YELLOW : C_TEXT, on);
        if (keyHint) { float kw = g.textWidth(keyHint, 12, true) + 10; g.roundRect(x + w - kw - 6, y + h / 2 - 9, kw, 18, 4, C_LINE); g.text(keyHint, x + w - kw - 1, y + h / 2 - 7.5f, 12, C_MUTED, true); }
        buttons.push_back({{x, y, w, h}, id});
        return hov;
    }
    void drawPanel() {
        buttons.clear();
        g.rect(panelX, 0, W - panelX, H, rgb(0x161920)); g.rect(panelX, 0, 1, H, C_LINE);
        float x = panelX + 14, w = W - panelX - 28, y = 14;
        // play button
        button(x, y, w, 40, B_PLAY, playing ? "Stop  (Esc)" : "Play level  (P)", playing);
        y += 52;
        if (playing) {
            g.text("Controls", x, y, 13, C_MUTED, true); y += 22;
            const char* rows[][2] = {{"A / D", "roll left / right"}, {"Space", "jump"}, {"S", "duck"}, {"W", "up (climb with the rotor)"}, {"Q", "rotor on/off (needs gas)"},
                                     {"Mouse height", "aim (like Sammy)"}, {"Click", "fire (5 shots at once)"}, {"R", "restart"}, {"Esc", "back to editing"}};
            for (auto& r : rows) { g.text(r[0], x, y, 14, C_TEXT, true); g.text(r[1], x + 108, y, 14, C_MUTED); y += 22; }
            y += 10;
            if (sam.lastJump >= 0) { char b[64]; snprintf(b, sizeof b, "Last jump: %.0f px", sam.lastJump); g.text(b, x, y, 14, C_TEXT); y += 22; }
            g.text("Sammy's normal hop: 48 px", x, y, 13, C_MUTED); y += 22;
            return;
        }
        g.text("TOOLS", x, y, 11, C_MUTED, true); y += 18;
        Col sw[T_COUNT] = {{0, 0, 0, 0}, C_FLOOR, C_YELLOW, C_GOAL, C_CYAN, C_ORANGE, C_PAD, C_RED};
        for (int t = 0; t < T_COUNT; t++) { button(x, y, w, 30, B_TOOL0 + t, kToolName[t], tool == t, kToolKey[t], sw[t]); y += 34; }
        y += 6;
        float hw = (w - 8) / 2;
        button(x, y, hw, 28, B_UNDO, "Undo"); button(x + hw + 8, y, hw, 28, B_REDO, "Redo"); y += 34;
        button(x, y, hw, 28, B_SNAP, snap ? "Snap: on" : "Snap: off", false, "G"); button(x + hw + 8, y, hw, 28, B_SMOOTH, "Smooth", false, "M"); y += 42;
        g.text("LEVEL", x, y, 11, C_MUTED, true); y += 18;
        std::string fn = files.empty() ? "(no file)" : files[cur].filename().string();
        g.text(L.name, x, y, 16, C_TEXT, true); y += 22;
        std::string pos = files.empty() ? "" : "Level " + std::to_string(cur + 1) + " of " + std::to_string(files.size());
        g.text(pos + (dirty ? "  -  not saved" : ""), x, y, 13, dirty ? C_YELLOW : C_MUTED); y += 24;
        button(x, y, hw, 28, B_PREV, "< Prev", false, "["); button(x + hw + 8, y, hw, 28, B_NEXT, "Next >", false, "]"); y += 34;
        button(x, y, hw, 28, B_SAVE, "Save", false, "Cmd S"); button(x + hw + 8, y, hw, 28, B_NEW, "New", false, "Cmd N"); y += 34;
        button(x, y, hw, 28, B_RENAME, "Rename", false, "R"); button(x + hw + 8, y, hw, 28, B_HELP, "Help", help, "H"); y += 40;
        if (!lastResult.empty()) { g.text("LAST TEST", x, y, 11, C_MUTED, true); y += 18; g.text(lastResult, x, y, 13, C_TEXT); y += 20; }
        (void)fn;
    }
    void drawTop() {
        g.text("Quagmire 3", 16, 14, 20, C_YELLOW, true);
        float x = 16 + g.textWidth("Quagmire 3", 20, true) + 10;
        g.text(playing ? "Play test" : "Level editor", x, 17, 16, C_MUTED);
        std::string hint;
        if (renaming) hint = "";
        else if (playing) hint = "A D roll, Space jumps, S ducks, W up, Q rotor. Pointer height aims, click fires. R restarts, Esc edits.";
        else switch (tool) {
            case T_SELECT: hint = "Click to select, drag to move. Double-click a floor to add a bend point. Delete removes."; break;
            case T_FLOOR: hint = drafting ? "Click for corners, drag for curves. Enter, double-click or right-click to finish." : "Click to start a floor. Click for straight pieces, drag for curves."; break;
            case T_START: hint = "Click where Sammy starts. He drops onto the floor below."; break;
            case T_GOAL: hint = "Click a floor to make it (or stop it being) the goal."; break;
            case T_BOOST: hint = "Click to place a boost item: top speed for a few seconds."; break;
            case T_FUEL: hint = "Click to place a fuel can: +450 gas for the rotor (Q)."; break;
            case T_PAD: hint = padPending >= 0 ? "Now click where this pad leads. Esc cancels." : "Click a pad, then its partner. Rolling onto one sends Sammy to the other."; break;
            case T_ERASE: hint = "Click anything to remove it."; break;
            default: break;
        }
        float hx = fx + 2, hy = fy + kLevelH * fs_ + 6;
        if (SDL_GetTicks() - statusT < 4000 && !status.empty()) g.text(status, hx, hy, 13, C_YELLOW);
        else g.text(hint, hx, hy, 13, C_MUTED);
        if (inField(mx, my) && !playing) { Vec2 m = mouseWorld(tool != T_SELECT); char b[32]; snprintf(b, sizeof b, "%d, %d", (int)std::lround(m.x), (int)std::lround(m.y)); g.text(b, fx + kLevelW * fs_ - g.textWidth(b, 13), hy, 13, C_MUTED); }
        if (renaming) {
            float w = 420, h = 110, x0 = (W - w) / 2, y0 = H / 2 - h / 2;
            g.rect(0, 0, W, H, rgb(0, 140)); g.roundRect(x0, y0, w, h, 10, C_PANEL); g.frame(x0, y0, w, h, C_LINE);
            g.text("Level name", x0 + 16, y0 + 14, 13, C_MUTED, true);
            g.roundRect(x0 + 16, y0 + 36, w - 32, 32, 6, C_FIELD);
            float tw = g.text(nameEdit, x0 + 26, y0 + 43, 16, C_TEXT);
            if ((SDL_GetTicks() / 500) % 2) g.rect(x0 + 27 + tw, y0 + 42, 1.5f, 20, C_YELLOW);
            g.text("Enter to save, Esc to cancel", x0 + 16, y0 + 80, 13, C_MUTED);
        }
        if (help && !playing) drawHelp();
    }
    void drawHelp() {
        float w = 600, h = 455, x0 = fx + (kLevelW * fs_ - w) / 2, y0 = fy + 20;
        g.roundRect(x0, y0, w, h, 10, rgb(0x0a0c11, 235)); g.frame(x0, y0, w, h, C_LINE);
        float y = y0 + 16;
        g.text("Keys", x0 + 18, y, 18, C_YELLOW, true); y += 32;
        const char* rows[][2] = {
            {"V F S O B U T E", "tools: select, floor, start, goal, boost, fuel, pads, erase"},
            {"P", "play the level from Sammy's start"}, {"Shift P", "play from the mouse pointer"},
            {"Esc", "stop playing / cancel what you are doing"},
            {"Enter", "finish the floor you are drawing"}, {"M", "smooth the selected floor into a curve"},
            {"Arrows", "nudge the selection 1 px (Shift: 10 px)"}, {"Delete", "remove the selection"},
            {"G", "snap to a 10 px grid on/off"}, {"L", "show the last test's path on/off"},
            {"Cmd Z / Shift Cmd Z", "undo / redo"}, {"Cmd S", "save (also saved when you play or change level)"},
            {"Cmd N", "new level"}, {"[  ]", "previous / next level"}, {"R", "rename the level"},
            {"Playing", "A D roll, Space jump, S duck, W up, Q rotor, mouse aims and fires"}};
        for (auto& r : rows) { g.text(r[0], x0 + 18, y, 14, C_TEXT, true); g.text(r[1], x0 + 178, y, 14, C_MUTED); y += 23; }
        g.text("Levels are saved in Documents / Quagmire 3 / Levels", x0 + 18, y + 6, 13, C_MUTED);
    }
    void draw() {
        layout(); g.updateScale(win);
        g.clear(C_BG);
        drawField(); drawPanel(); drawTop();
        SDL_RenderPresent(ren);
    }

    // ---------- scripted runs (for testing): Q3_SCRIPT=file ----------
    SDL_Keycode keyByName(const std::string& n) { SDL_Keycode k = SDL_GetKeyFromName(n.c_str()); return k; }
    void runScript() {
        if (swait > 0) { swait--; return; }
        while (sline < script.size()) {
            std::istringstream ls(script[sline++]); std::string c; ls >> c;
            if (c.empty() || c[0] == '#') continue;
            auto toPt = [&](float x, float y) { layout(); mx = sx(x); my = sy(y); };
            if (c == "wait") { ls >> swait; return; }
            else if (c == "key" || c == "keydown" || c == "keyup") {
                std::string n; ls >> n; Uint16 mod = 0;
                while (n.find('+') != std::string::npos) { std::string m = n.substr(0, n.find('+')); n = n.substr(n.find('+') + 1); if (m == "cmd") mod |= KMOD_GUI; if (m == "shift") mod |= KMOD_SHIFT; }
                SDL_Keycode k = keyByName(n);
                if (c != "keyup") key(k, mod, true, false);
                if (c != "keydown") key(k, mod, false, false);
            } else if (c == "click" || c == "rclick" || c == "dclick") { float x, y; ls >> x >> y; toPt(x, y); mouseDown(c == "rclick" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT, c == "dclick"); mouseUp(); }
            else if (c == "press") { float x, y; ls >> x >> y; toPt(x, y); mouseDown(SDL_BUTTON_LEFT, false); }
            else if (c == "move") { float x, y; ls >> x >> y; toPt(x, y); mouseMove(); }
            else if (c == "release") { mouseUp(); }
            else if (c == "button") { int id; ls >> id; pressButton(id); }
            else if (c == "shot") {
                std::string f; ls >> f; draw();
                int pw, ph; SDL_GetRendererOutputSize(ren, &pw, &ph);
                SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, pw, ph, 32, SDL_PIXELFORMAT_ARGB8888);
                SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch); SDL_SaveBMP(s, f.c_str()); SDL_FreeSurface(s);
            } else if (c == "print") { std::string rest; std::getline(ls, rest); printf("%s | playing=%d won=%d dead=%d x=%.0f y=%.0f gas=%d floors=%zu items=%zu pads=%zu dirty=%d file=%s\n", rest.c_str(), playing, sam.won, sam.dead, sam.x, sam.y, sam.gas, L.floors.size(), L.items.size(), L.pads.size(), dirty, files.empty() ? "" : files[cur].filename().string().c_str()); fflush(stdout); }
            else if (c == "quit") { quit = true; return; }
        }
    }

    int run(int argc, char** argv) {
        for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--selftest") return selftest(i + 1 < argc ? argv[i + 1] : bundledLevels().string());
        if (const char* sc = std::getenv("Q3_SCRIPT")) { std::istringstream in(readFile(sc)); std::string l; while (std::getline(in, l)) script.push_back(l); }
        SDL_SetMainReady();
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
        win = SDL_CreateWindow("Quagmire 3", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 800, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
        if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }
        SDL_SetWindowMinimumSize(win, 900, 620);
        crossCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR); arrowCursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
        ren = SDL_CreateRenderer(win, -1, std::getenv("Q3_SCRIPT") ? SDL_RENDERER_SOFTWARE : (SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC));
        if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        if (!ren || !g.init(ren, win)) { fprintf(stderr, "renderer: %s\n", SDL_GetError()); return 1; }
        // folders: Documents/Quagmire 3/Levels, filled with the sample levels the first time
        home = homeDir(); levelDir = home / "Levels"; paramsPath = home / "physics.txt";
        std::error_code ec; fs::create_directories(levelDir, ec);
        scanFiles();
        if (files.empty()) { for (auto& e : fs::directory_iterator(bundledLevels(), ec)) if (e.path().extension() == ".q3l") fs::copy_file(e.path(), levelDir / e.path().filename(), ec); scanFiles(); }
        if (files.empty()) newLevel();
        loadParams();
        openLevel(0);
        for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); break; }

        Uint64 freq = SDL_GetPerformanceFrequency(), last = SDL_GetPerformanceCounter(); double acc = 0;
        const bool scripted = !script.empty();
        while (!quit) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                switch (e.type) {
                case SDL_QUIT: quit = true; break;
                case SDL_KEYDOWN: key(e.key.keysym.sym, e.key.keysym.mod, true, e.key.repeat != 0); break;
                case SDL_KEYUP: key(e.key.keysym.sym, e.key.keysym.mod, false, false); break;
                case SDL_TEXTINPUT: if (renaming && nameEdit.size() < 48) nameEdit += e.text.text; break;
                case SDL_MOUSEMOTION: mx = (float)e.motion.x; my = (float)e.motion.y; mouseMove(); break;
                case SDL_MOUSEBUTTONDOWN: {
                    mx = (float)e.button.x; my = (float)e.button.y;
                    Uint32 now = SDL_GetTicks(); bool dbl = e.button.clicks >= 2 || (now - lastClickT < 350 && std::hypot(mx - lastClickX, my - lastClickY) < 5);
                    lastClickT = now; lastClickX = mx; lastClickY = my;
                    if (!renaming) mouseDown(e.button.button, dbl);
                    break;
                }
                case SDL_MOUSEBUTTONUP: mouseUp(); break;
                case SDL_CONTROLLERDEVICEADDED: if (!pad) pad = SDL_GameControllerOpen(e.cdevice.which); break;
                case SDL_CONTROLLERBUTTONDOWN: padButton(e.cbutton.button, true); break;
                case SDL_CONTROLLERBUTTONUP: padButton(e.cbutton.button, false); break;
                case SDL_CONTROLLERAXISMOTION:
                    if (playing && e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) { held.left = e.caxis.value < -16000; held.right = e.caxis.value > 16000; }
                    if (playing && e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) { held.up = e.caxis.value < -20000; held.down = e.caxis.value > 20000; }
                    if (playing && e.caxis.axis == SDL_CONTROLLER_AXIS_RIGHTY) padStickY = e.caxis.value / 32767.0f;
                    if (playing && e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT && e.caxis.value > 16000 && !trigHeld) { fireQ = true; } if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) trigHeld = e.caxis.value > 16000;
                    break;
                default: break;
                }
            }
            if (std::fabs(padStickY) > 0.25f && playing) { if (!padAiming) { padAim = (float)aimNow(); padAiming = true; } padAim = std::max(1.0f, std::min((float)kAimBands, padAim + padStickY * 0.25f)); }
            if (scripted) { runScript(); if (playing) stepPlay(); if (quit) break; continue; }   // one game step per script frame, no drawing
            Uint64 now = SDL_GetPerformanceCounter(); acc += (double)(now - last) / freq; last = now;
            if (acc > 0.25) acc = 0.25;
            while (acc >= 1.0 / 60) { acc -= 1.0 / 60; if (playing) stepPlay(); }
            draw();
            SDL_Delay(1);                                                   // a little rest each frame (the screen refresh paces drawing)
        }
        autosave();
        if (pad) SDL_GameControllerClose(pad);
        SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
        return 0;
    }
};

int main(int argc, char** argv) {
    static App app;
    return app.run(argc, argv);
}
