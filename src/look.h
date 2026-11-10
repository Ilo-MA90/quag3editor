// Quagmire 3 - drawing the game with Sammy's own art, at Sammy's own 640 x 480 resolution.
// The picture is drawn into a 640 x 480 texture and then scaled up with sharp pixels.
#pragma once
#include <SDL.h>
#include "world.h"

struct Look {
    enum Sheet { ROBOT, ITEMS, MISC, PAD, HUD };          // the first five sheets; the rest are found by name
    SDL_Renderer* r = nullptr;
    SDL_Texture* tex[48] = {};
    int tw[48] = {}, th[48] = {};
    int sheet(const char* name) const;                     // index of a sheet by name, or -1
    SDL_Texture* screen = nullptr;              // the 640 x 480 picture
    bool init(SDL_Renderer* ren);
    void begin();                               // draw into the 640 x 480 picture
    void end();                                 // back to the window
    void background(int n);
    void floor(const Floor& f);
    void startDome(const Level& L);
    void goalDomes(const Level& L);
    void pad(const Pad& p);
    void item(const Item& it, Uint8 alpha = 255);
    void sammy(const Sammy& s, Uint8 alpha = 255);
    void sammyStanding(float x, float y, Uint8 alpha);
    void rocks(const Sammy& s);
    void enemy(const Enemy& e, const std::vector<Plat>& plats, Uint8 alpha = 255);   // as placed (editor): its first tick
    void foeBack(const Foe& f, Uint8 alpha = 255);          // what it leaves in the background
    void foe(const Foe& f, Uint8 alpha = 255);              // while playing
    void drops(const Sammy& s);                             // items dropped by enemies
    int foeSheet(int type) const;
    void piece(int sheet, const QR& src, const QR& dst, Uint8 alpha = 255);
    void enemyIcon(int type, float x, float y, float w, float h);   // palette picture, in window points (render target: window)
    void hud(const Sammy* s);                   // the status bar (s may be null in the editor)
    static float floorTop(const Level& L, float x, float y, float reach);   // floor surface under (x, y), or y
private:
    void blit(int sheet, int sx, int sy, int w, int h, float dx, float dy, bool flip = false, Uint8 alpha = 255);
};
