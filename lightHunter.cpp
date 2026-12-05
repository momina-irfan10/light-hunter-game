#include <iostream>
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "myconsole.h"
#include "mygraphics.h"
using namespace std;

// ------------------------------------------------------------------ layout
const int MAP_COLS = 30, MAP_ROWS = 20;

const int FRAME_MS = 30;          // one frame lasts about 30 ms (~33 FPS)
const float FRAME_S = 0.030f;     // the same in seconds, used for timers

// ------------------------------------------------------------------ states
// (const int codes instead of an enum, like the Ludo example uses
//  const int PATH = 0, RED = 1, ... )
const int STATE_MENU = 0, STATE_PLAYING = 1, STATE_PAUSED = 2;
const int STATE_OVER = 3, STATE_WIN = 4;
const int TYPE_HUNTER = 0, TYPE_STALKER = 1;
const int ITEM_BATTERY = 0, ITEM_KEY = 1;

// ------------------------------------------------------------------- rules
const int PLAYER_HEALTH = 3;
const int MAX_MONSTERS = 8, MAX_ITEMS = 16;
const int MOVE_COOL = 5;          // frames between two player steps
const float AIM_STEP = 8.0f;      // degrees the beam turns per key press
const float FLASH_TILES = 7.3f;   // beam reach, in map squares
const float BEAM_HALF = 30.0f;    // half of the beam cone, in degrees
const float BEAM_COS = 0.8660254f;
const int BEAM_RAYS = 13;
const float PI = 3.14159265f;

const float BATTERY_MAX = 100.0f, BATTERY_DRAIN = 4.0f;
const float BATTERY_PICKUP = 30.0f, LOW_BATTERY = 20.0f;
const float HUNTER_TPS = 2.8f, STALKER_TPS = 2.0f;   // squares per second
const float CHALLENGE_SPEED = 1.35f, CHALLENGE_DRAIN = 8.0f;

// ------------------------------------------------------------------ colours
const COLORREF COL_BG = RGB(8, 10, 15);
const COLORREF COL_FLOOR = RGB(18, 22, 30);
const COLORREF COL_GRID = RGB(28, 34, 46);
const COLORREF COL_WALL = RGB(40, 48, 63);
const COLORREF COL_WALL_LINE = RGB(58, 70, 92);
const COLORREF COL_TEXT = RGB(230, 233, 239);
const COLORREF COL_MUTED = RGB(138, 147, 166);
const COLORREF COL_LIGHT = RGB(255, 226, 140);
const COLORREF COL_PLAYER = RGB(90, 200, 140);
const COLORREF COL_SKIN = RGB(214, 190, 160);
const COLORREF COL_HUNTER = RGB(180, 60, 64);
const COLORREF COL_STALKER = RGB(130, 45, 50);
const COLORREF COL_FROZEN = RGB(90, 160, 205);
const COLORREF COL_EYE_FROZEN = RGB(170, 240, 255);
const COLORREF COL_EYE_AWAKE = RGB(255, 110, 100);
const COLORREF COL_EYE_SLEEP = RGB(140, 70, 70);
const COLORREF COL_BATTERY = RGB(235, 200, 70);
const COLORREF COL_KEY = RGB(240, 196, 80);
const COLORREF COL_EXIT_LOCKED = RGB(200, 80, 80);
const COLORREF COL_EXIT_OPEN = RGB(74, 222, 128);
const COLORREF COL_DANGER = RGB(224, 69, 69);
const COLORREF COL_PANEL = RGB(26, 31, 41);
const COLORREF COL_PANEL_LINE = RGB(70, 80, 100);
const COLORREF COL_HEART_EMPTY = RGB(90, 55, 60);

// ----------------------------------------------------- game state (globals)
int gState, gLevel, gMenuIndex;
bool gQuit, gChallenge, gHasKey, gLightOn, gLowWarned;
float gBattery, gLevelTime, gMsgTimer, gExitCool;
char gMessage[20];
float gAimAngle;                       // beam direction, in degrees
int gGrid[MAP_ROWS][MAP_COLS];         // the current map: 0 floor, 1 wall
int gExitC, gExitR;                    // exit door square

// window geometry (fixed once at start, when the window is maximized)
int gWinW, gWinH;                      // drawing area of the console window
int gCell;                             // size of one map square in pixels
int gMapX, gMapY;                      // where the map starts on screen
int gMapW, gMapH;                      // map size in pixels

// player
float pX, pY;                          // pixel position (centre of a square)
int pRow, pCol;                        // current square
int pHealth, pCool;                    // hearts, move cooldown in frames
float pInvuln;                         // seconds of invulnerability left

// monsters (parallel arrays)
float mX[MAX_MONSTERS], mY[MAX_MONSTERS];      // pixel position
float mTX[MAX_MONSTERS], mTY[MAX_MONSTERS];    // the square they walk to
int mType[MAX_MONSTERS];
float mRepath[MAX_MONSTERS];
bool mAwake[MAX_MONSTERS], mFrozen[MAX_MONSTERS];
int mCount;

// items (parallel arrays)
float iX[MAX_ITEMS], iY[MAX_ITEMS];
int iType[MAX_ITEMS];
bool iTaken[MAX_ITEMS];
int iCount;

// cached board: the static map is drawn once into a memory bitmap and then
// copied to the window with one BitBlt per frame instead of 600 myRect calls
HDC gBoardDC;
HBITMAP gBoardBmp, gBoardOld;
bool gBoardReady;

// incremental drawing state: the board is painted once and after that only
// the parts of the screen that change are repainted (the lab manual's
// "erase the old place, draw the new place" rule).  This is what keeps the
// picture steady instead of flashing black every frame.
bool gNeedFull;                 // redraw the whole play screen next frame
bool gUiDirty;                  // redraw the current menu screen
int gBeamX1, gBeamY1, gBeamX2, gBeamY2;   // beam box of the last drawn frame
float pDrawX, pDrawY;                     // where the player was last drawn
float mDrawX[MAX_MONSTERS], mDrawY[MAX_MONSTERS];
int gShownHealth, gShownKey, gShownTime;
bool gMsgShown;

// forward declaration
void drawText(int x, int y, int ht, const char* text, COLORREF fg, COLORREF bg);

// ---------------------------------------------------------- level data
// LEVEL1: 0 = floor, 1 = wall (30 columns x 20 rows)
const int LEVEL1_GRID[MAP_ROWS][MAP_COLS] = {
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},   // P at col 2, B at col 22
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 1},   // B at col 6
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},   // m at col 26
    {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1},   // M at col 16
    {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1},   // B at col 18
    {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 1},
    {1, 0, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},   // K at col 3, E at col 27
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
};

const int LEVEL1_START[2] = {2, 2};   // player start, col and row
const int LEVEL1_EXIT[2] = {27, 16};    // exit door
const int LEVEL1_KEY[2] = {3, 16};     // the key
const int LEVEL1_BATTERIES[3][2] = {{22, 2}, {6, 4}, {18, 9}};
const int LEVEL1_MONSTERS[2][3] = {{26, 5, 1}, {16, 8, 0}}; // col, row, type: 0 hunter, 1 stalker

// LEVEL2: 0 = floor, 1 = wall (30 columns x 20 rows)
const int LEVEL2_GRID[MAP_ROWS][MAP_COLS] = {
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1},   // P at col 1, M at col 17, M at col 23
    {1, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 1},   // m at col 15, K at col 27
    {1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1},   // B at col 25
    {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 1, 1, 1},
    {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 1, 1},
    {1, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1},   // B at col 25, E at col 27
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
};

const int LEVEL2_START[2] = {1, 1};   // player start, col and row
const int LEVEL2_EXIT[2] = {27, 17};    // exit door
const int LEVEL2_KEY[2] = {27, 3};     // the key
const int LEVEL2_BATTERIES[2][2] = {{25, 9}, {25, 17}};
const int LEVEL2_MONSTERS[3][3] = {{17, 1, 0}, {23, 1, 0}, {15, 3, 1}}; // col, row, type: 0 hunter, 1 stalker


// ------------------------------------------------------------------ helpers
int cellX(int c) { return gMapX + c * gCell; }
int cellY(int r) { return gMapY + r * gCell; }
int cellCX(int c) { return gMapX + c * gCell + gCell / 2; }
int cellCY(int r) { return gMapY + r * gCell + gCell / 2; }

bool wallAt(int c, int r) {
    if (c < 0 || c >= MAP_COLS || r < 0 || r >= MAP_ROWS) return true;
    return gGrid[r][c] == 1;
}

int colOf(float x) { return (int)floorf((x - gMapX) / gCell); }
int rowOf(float y) { return (int)floorf((y - gMapY) / gCell); }
bool wallAtPx(float x, float y) { return wallAt(colOf(x), rowOf(y)); }

float distP(float x1, float y1, float x2, float y2) {
    float dx = x1 - x2, dy = y1 - y2;
    return sqrtf(dx * dx + dy * dy);
}

float clampF(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// player and monster sizes in pixels, all derived from the square size
float playerRadius(void) { return 0.30f * gCell; }
float monsterRadius(int i) {
    return (mType[i] == TYPE_HUNTER ? 0.37f : 0.43f) * gCell;
}
float flashRange(void) { return FLASH_TILES * gCell; }
float pickupRange(void) { return 0.75f * gCell; }
float exitRange(void) { return 0.60f * gCell; }

// true when a circle would overlap a wall square or leave the map
bool circleHitsWall(float x, float y, float rad) {
    if (x - rad < gMapX || x + rad > gMapX + gMapW) return true;
    if (y - rad < gMapY || y + rad > gMapY + gMapH) return true;
    int c0 = colOf(x - rad), c1 = colOf(x + rad);
    int r0 = rowOf(y - rad), r1 = rowOf(y + rad);
    for (int r = r0; r <= r1; r++) {
        for (int c = c0; c <= c1; c++) {
            if (!wallAt(c, r)) continue;
            float left = (float)cellX(c);
            float top = (float)cellY(r);
            float nx = clampF(x, left, left + gCell);
            float ny = clampF(y, top, top + gCell);
            float dx = x - nx, dy = y - ny;
            if (dx * dx + dy * dy < rad * rad) return true;
        }
    }
    return false;
}

// walks the line in small steps and stops at the first wall
bool lineOfSight(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1, dy = y2 - y1;
    float dist = sqrtf(dx * dx + dy * dy);
    int steps = (int)(dist / 5.0f);
    if (steps < 1) steps = 1;
    for (int i = 1; i < steps; i++) {
        float t = (float)i / (float)steps;
        if (wallAtPx(x1 + dx * t, y1 + dy * t)) return false;
    }
    return true;
}

// true when the point is inside the visible light beam
bool inBeam(float x, float y) {
    if (!gLightOn || gBattery <= 0.0f) return false;
    float dx = x - pX, dy = y - pY;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < 1.0f || dist > flashRange()) return false;
    float rad = gAimAngle * PI / 180.0f;
    float dot = (dx / dist) * cosf(rad) + (dy / dist) * sinf(rad);
    if (dot < BEAM_COS) return false;
    return lineOfSight(pX, pY, x, y);
}

// ---------------------------------------------------- text and sound helpers
// myDrawText needs a char array and holds only 19 characters, so every text
// goes through this small wrapper (short strings only, like the examples).
void drawText(int x, int y, int ht, const char* text, COLORREF fg, COLORREF bg) {
    char b[24];
    int i;
    for (i = 0; i < 19 && text[i]; i++) b[i] = text[i];
    b[i] = 0;
    myDrawText(x, y, ht, b, fg, bg);
}

// same, but with the big Impact font (for titles)
void drawTextBig(int x, int y, int ht, const char* text, COLORREF fg, COLORREF bg) {
    char b[24];
    int i;
    for (i = 0; i < 19 && text[i]; i++) b[i] = text[i];
    b[i] = 0;
    myDrawTextWithFont(x, y, ht, b, fg, bg);
}

// simple retro sounds with the Windows speaker beep (the course libraries
// have no audio, so the game beeps instead - Beep takes a few ms only)
void tone(int freq, int ms) { Beep(freq, ms); }

void showMsg(const char* text) {
    int i;
    for (i = 0; i < 18 && text[i]; i++) gMessage[i] = text[i];
    gMessage[i] = 0;
    gMsgTimer = 2.6f;
}

// hide the blinking console text cursor so it does not flicker over the game
void hideCursor(void) {
    CONSOLE_CURSOR_INFO info;
    info.dwSize = 1;
    info.bVisible = FALSE;
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info);
}

// Windows 11 usually starts console programs inside Windows Terminal, whose
// hidden pseudo console never shows GDI drawings (the window just stays
// black).  When that happens, start a copy of the game inside a real console
// window with conhost.exe and quit this copy.
bool inClassicConsole(void) {
    HWND console = GetConsoleWindow();
    char cls[64] = "";
    if (console) GetClassNameA(console, cls, sizeof(cls));
    return (strcmp(cls, "ConsoleWindowClass") == 0);
}

bool relaunchInClassicConsole(void) {
    char exe[MAX_PATH] = "";
    if (GetModuleFileNameA(NULL, exe, MAX_PATH) == 0) return false;
    char sys[MAX_PATH] = "";
    GetEnvironmentVariableA("SystemRoot", sys, MAX_PATH);
    char cmd[MAX_PATH + 64];
    if (sys[0])
        snprintf(cmd, sizeof(cmd), "\"%s\\System32\\conhost.exe\" \"%s\"", sys, exe);
    else
        snprintf(cmd, sizeof(cmd), "conhost.exe \"%s\"", exe);
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi))
        return false;
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return true;
}

// maximize the window, then measure it and pick the square size so the
// whole board always fits, on any computer (like the Ludo example)
void setupWindow(void) {
    SetConsoleTitleA("Light Hunter - Console Graphics");
    ShowWindow(GetConsoleWindow(), SW_MAXIMIZE);
    Sleep(500);                        // give Windows time to resize
    RECT area;
    GetClientRect(GetConsoleWindow(), &area);
    gWinW = area.right;
    gWinH = area.bottom;
    gCell = (gWinH - 130) / MAP_ROWS;
    if (gCell > (gWinW - 40) / MAP_COLS) gCell = (gWinW - 40) / MAP_COLS;
    if (gCell < 16) gCell = 16;
    if (gCell > 34) gCell = 34;
    gMapW = MAP_COLS * gCell;
    gMapH = MAP_ROWS * gCell;
    gMapX = (gWinW - gMapW) / 2;
    gMapY = 64;
    hideCursor();
}

// The map never changes while you play, so it is painted ONCE into a memory
// bitmap using the same GDI calls mygraphics.cpp uses, and every frame just
// copies that bitmap onto the window with a single BitBlt.  Redrawing 600
// squares through myRect every frame is too slow for a smooth game.
void buildBoardCache(void) {
    if (gBoardReady) {
        SelectObject(gBoardDC, gBoardOld);
        DeleteObject(gBoardBmp);
        DeleteDC(gBoardDC);
        gBoardReady = false;
    }
    HWND console = GetConsoleWindow();
    HDC winDC = GetDC(console);
    gBoardDC = CreateCompatibleDC(winDC);
    gBoardBmp = CreateCompatibleBitmap(winDC, gMapW, gMapH);
    gBoardOld = (HBITMAP)SelectObject(gBoardDC, gBoardBmp);
    HPEN floorPen = CreatePen(PS_SOLID, 1, COL_GRID);
    HPEN wallPen = CreatePen(PS_SOLID, 1, COL_WALL_LINE);
    HBRUSH floorBrush = CreateSolidBrush(COL_FLOOR);
    HBRUSH wallBrush = CreateSolidBrush(COL_WALL);
    SelectObject(gBoardDC, floorPen);
    SelectObject(gBoardDC, floorBrush);
    for (int r = 0; r < MAP_ROWS; r++)
        for (int c = 0; c < MAP_COLS; c++)
            if (gGrid[r][c] == 0)
                Rectangle(gBoardDC, c * gCell, r * gCell,
                          (c + 1) * gCell, (r + 1) * gCell);
    SelectObject(gBoardDC, wallPen);
    SelectObject(gBoardDC, wallBrush);
    for (int r = 0; r < MAP_ROWS; r++)
        for (int c = 0; c < MAP_COLS; c++)
            if (gGrid[r][c] == 1)
                Rectangle(gBoardDC, c * gCell, r * gCell,
                          (c + 1) * gCell, (r + 1) * gCell);
    DeleteObject(floorPen);
    DeleteObject(wallPen);
    DeleteObject(floorBrush);
    DeleteObject(wallBrush);
    ReleaseDC(console, winDC);
    gBoardReady = true;
}

// copies the cached map to its place on the console window (one call)
void blitBoard(void) {
    if (!gBoardReady) return;
    HWND console = GetConsoleWindow();
    HDC winDC = GetDC(console);
    BitBlt(winDC, gMapX, gMapY, gMapW, gMapH, gBoardDC, 0, 0, SRCCOPY);
    ReleaseDC(console, winDC);
}

// repaints a rectangle of the map from the cached board picture - this is
// how an old monster or the old beam is erased without touching anything else
void blitFromCache(int x1, int y1, int x2, int y2) {
    if (!gBoardReady || x2 <= x1 || y2 <= y1) return;
    HWND console = GetConsoleWindow();
    HDC winDC = GetDC(console);
    BitBlt(winDC, x1, y1, x2 - x1, y2 - y1,
           gBoardDC, x1 - gMapX, y1 - gMapY, SRCCOPY);
    ReleaseDC(console, winDC);
}

void unionRect(int* ux1, int* uy1, int* ux2, int* uy2,
               int x1, int y1, int x2, int y2) {
    if (x1 < *ux1) *ux1 = x1;
    if (y1 < *uy1) *uy1 = y1;
    if (x2 > *ux2) *ux2 = x2;
    if (y2 > *uy2) *uy2 = y2;
}

void fillBg(int x1, int y1, int x2, int y2) {
    myRect(x1, y1, x2, y2, COL_BG, COL_BG);
}

// ------------------------------------------------------------- level set-up
// Each item of the level data: batteries {col,row}, monsters {col,row,type}.
void addItem(int col, int row, int type) {
    iX[iCount] = (float)cellCX(col);
    iY[iCount] = (float)cellCY(row);
    iType[iCount] = type;
    iTaken[iCount] = false;
    iCount++;
}

void addMonster(int col, int row, int type) {
    mX[mCount] = (float)cellCX(col);
    mY[mCount] = (float)cellCY(row);
    mTX[mCount] = mX[mCount];
    mTY[mCount] = mY[mCount];
    mType[mCount] = type;
    mRepath[mCount] = 0.0f;
    mAwake[mCount] = (type == TYPE_HUNTER);   // stalkers sleep until you are near
    mFrozen[mCount] = false;
    mCount++;
}

void loadLevel(int level) {
    mCount = 0;
    iCount = 0;
    int r, c;
    for (r = 0; r < MAP_ROWS; r++)
        for (c = 0; c < MAP_COLS; c++) {
            if (level == 1) gGrid[r][c] = LEVEL1_GRID[r][c];
            else            gGrid[r][c] = LEVEL2_GRID[r][c];
        }
    if (level == 1) {
        pRow = LEVEL1_START[1];  pCol = LEVEL1_START[0];
        gExitR = LEVEL1_EXIT[1]; gExitC = LEVEL1_EXIT[0];
        addItem(LEVEL1_KEY[0], LEVEL1_KEY[1], ITEM_KEY);
        for (int b = 0; b < 3; b++)
            addItem(LEVEL1_BATTERIES[b][0], LEVEL1_BATTERIES[b][1], ITEM_BATTERY);
        for (int m = 0; m < 2; m++)
            addMonster(LEVEL1_MONSTERS[m][0], LEVEL1_MONSTERS[m][1], LEVEL1_MONSTERS[m][2]);
    } else {
        pRow = LEVEL2_START[1];  pCol = LEVEL2_START[0];
        gExitR = LEVEL2_EXIT[1]; gExitC = LEVEL2_EXIT[0];
        addItem(LEVEL2_KEY[0], LEVEL2_KEY[1], ITEM_KEY);
        for (int b = 0; b < 2; b++)
            addItem(LEVEL2_BATTERIES[b][0], LEVEL2_BATTERIES[b][1], ITEM_BATTERY);
        for (int m = 0; m < 3; m++)
            addMonster(LEVEL2_MONSTERS[m][0], LEVEL2_MONSTERS[m][1], LEVEL2_MONSTERS[m][2]);
    }
    pX = (float)cellCX(pCol);
    pY = (float)cellCY(pRow);
    buildBoardCache();          // the new map is ready: cache its picture
}

void startGame(int level, bool challenge) {
    gState = STATE_PLAYING;
    gLevel = level;
    gChallenge = challenge;
    gQuit = false;
    gHasKey = false;
    gLightOn = true;
    gLowWarned = false;
    gBattery = BATTERY_MAX;
    gAimAngle = 0.0f;
    gLevelTime = 0.0f;
    gMsgTimer = 0.0f;
    gExitCool = 0.0f;
    gMessage[0] = 0;
    gMenuIndex = 0;
    pHealth = PLAYER_HEALTH;
    pCool = 0;
    pInvuln = 0.0f;
    loadLevel(level);
    gNeedFull = true;                   // a new level: rebuild the picture
    if (challenge)      showMsg("LIGHTS OUT MODE!");
    else if (level == 1) showMsg("FIND THE KEY!");
    else                showMsg("THE DARK DEEPENS");
}

// ---------------------------------------------------------------- monster AI
// Breadth-first search over the map squares: returns the NEXT square to
// walk to when walking from (sc,sr) towards (tc,tr).  Same idea as any
// maze solver on a 2D array.
bool nextStep(int sc, int sr, int tc, int tr, int* outC, int* outR) {
    if (sc == tc && sr == tr) return false;
    if (wallAt(sc, sr) || wallAt(tc, tr)) return false;
    int prev[MAP_ROWS * MAP_COLS];
    int queue[MAP_ROWS * MAP_COLS];
    int i;
    for (i = 0; i < MAP_ROWS * MAP_COLS; i++) prev[i] = -1;
    int start = sr * MAP_COLS + sc;
    int goal = tr * MAP_COLS + tc;
    int head = 0, tail = 0;
    prev[start] = start;
    queue[tail++] = start;
    const int dc[4] = {1, -1, 0, 0};
    const int dr[4] = {0, 0, 1, -1};
    while (head < tail && prev[goal] == -1) {
        int cur = queue[head++];
        int cx = cur % MAP_COLS, cy = cur / MAP_COLS;
        for (int k = 0; k < 4; k++) {
            int nx = cx + dc[k], ny = cy + dr[k];
            if (wallAt(nx, ny)) continue;
            int idx = ny * MAP_COLS + nx;
            if (prev[idx] != -1) continue;
            prev[idx] = cur;
            queue[tail++] = idx;
        }
    }
    if (prev[goal] == -1) return false;
    int cur = goal, guard = 0;
    while (cur != start && prev[cur] != start && guard++ < MAP_COLS * MAP_ROWS)
        cur = prev[cur];
    *outC = cur % MAP_COLS;
    *outR = cur / MAP_COLS;
    return true;
}

float monsterSpeed(int i) {
    float tps = (mType[i] == TYPE_HUNTER) ? HUNTER_TPS : STALKER_TPS;
    if (gChallenge) tps *= CHALLENGE_SPEED;
    return tps * gCell;                       // pixels per second
}

void updateMonsters(void) {
    if (pInvuln > 0.0f) {
        pInvuln -= FRAME_S;
        if (pInvuln < 0.0f) pInvuln = 0.0f;
    }
    float wake = 8.0f * gCell;               // stalkers wake within 8 squares
    for (int i = 0; i < mCount; i++) {
        mFrozen[i] = inBeam(mX[i], mY[i]);   // light freezes them solid
        if (mFrozen[i]) continue;
        if (!mAwake[i]) {
            if (distP(mX[i], mY[i], pX, pY) > wake) continue;
            mAwake[i] = true;
        }
        int mc = colOf(mX[i]), mr = rowOf(mY[i]);
        mRepath[i] -= FRAME_S;
        if (mRepath[i] <= 0.0f) {
            mRepath[i] = 0.35f;
            if (distP(mX[i], mY[i], mTX[i], mTY[i]) < 3.0f) {
                int nc, nr;
                if (mc == pCol && mr == pRow) {
                    mTX[i] = pX;  mTY[i] = pY;
                } else if (nextStep(mc, mr, pCol, pRow, &nc, &nr)) {
                    mTX[i] = (float)cellCX(nc);
                    mTY[i] = (float)cellCY(nr);
                } else {
                    mTX[i] = mX[i];  mTY[i] = mY[i];
                }
            }
        }
        float dx = mTX[i] - mX[i], dy = mTY[i] - mY[i];
        float d = sqrtf(dx * dx + dy * dy);
        if (d > 0.01f) {
            float step = monsterSpeed(i) * FRAME_S;
            if (step > d) step = d;
            float ox = mX[i], oy = mY[i];
            mX[i] += dx / d * step;
            if (circleHitsWall(mX[i], mY[i], monsterRadius(i))) mX[i] = ox;
            mY[i] += dy / d * step;
            if (circleHitsWall(mX[i], mY[i], monsterRadius(i))) {
                mY[i] = oy;
                mTX[i] = mX[i];  mTY[i] = mY[i];
                mRepath[i] = 0.0f;
            }
        }
        float touch = monsterRadius(i) + playerRadius();
        if (distP(mX[i], mY[i], pX, pY) < touch && pInvuln <= 0.0f) {
            pHealth--;
            pInvuln = 1.5f;
            tone(160, 100);
            if (pHealth <= 0) {
                gState = STATE_OVER;
                gMenuIndex = 0;
                tone(300, 120); tone(200, 150); tone(120, 220);
                return;
            }
        }
    }
}

// ------------------------------------------------------------------- player
void updatePlayer(int key) {
    if (key == 'F') {
        if (!gLightOn && gBattery <= 0.0f) {
            showMsg("BATTERY DEAD!");
            tone(220, 90);
        } else {
            gLightOn = !gLightOn;
            tone(700, 25);
        }
    }
    if (key == 'Q') {
        gAimAngle -= AIM_STEP;
        if (gAimAngle < 0.0f) gAimAngle += 360.0f;
    }
    if (key == 'E') {
        gAimAngle += AIM_STEP;
        if (gAimAngle >= 360.0f) gAimAngle -= 360.0f;
    }
    if (pCool > 0) { pCool--; return; }
    int nr = pRow, nc = pCol;
    if (key == UPKEY) nr--;
    else if (key == DOWNKEY) nr++;
    else if (key == LEFTKEY) nc--;
    else if (key == RIGHTKEY) nc++;
    else return;
    if (wallAt(nc, nr)) return;              // walls block, nothing else does
    pRow = nr;
    pCol = nc;
    pX = (float)cellCX(pCol);
    pY = (float)cellCY(pRow);
    pCool = MOVE_COOL;
}

void updateBattery(void) {
    if (!gLightOn) return;
    float drain = gChallenge ? CHALLENGE_DRAIN : BATTERY_DRAIN;
    gBattery -= drain * FRAME_S;
    if (gBattery <= 0.0f) {
        gBattery = 0.0f;
        gLightOn = false;
        gLowWarned = true;
        showMsg("BATTERY DEAD!");
        tone(220, 90);
    } else if (gBattery <= LOW_BATTERY && !gLowWarned) {
        gLowWarned = true;
        showMsg("LOW BATTERY");
    }
}

void updateItems(void) {
    for (int i = 0; i < iCount; i++) {
        if (iTaken[i]) continue;
        if (distP(iX[i], iY[i], pX, pY) > pickupRange()) continue;
        iTaken[i] = true;
        gNeedFull = true;                // the item disappears: rebuild the picture
        if (iType[i] == ITEM_BATTERY) {
            bool wasDead = (gBattery <= 0.0f);
            if (gBattery + BATTERY_PICKUP > BATTERY_MAX)
                gBattery = BATTERY_MAX;
            else gBattery += BATTERY_PICKUP;
            gLowWarned = false;
            if (wasDead) {
                gLightOn = true;
                showMsg("CHARGED! LIGHT ON");
            } else showMsg("BATTERY +30");
            tone(950, 50);
        } else {
            gHasKey = true;
            showMsg("KEY COLLECTED!");
            tone(1250, 70);
        }
    }
}

void updateExit(void) {
    float ex = (float)cellCX(gExitC), ey = (float)cellCY(gExitR);
    if (distP(pX, pY, ex, ey) > exitRange()) return;
    if (gHasKey) {
        gState = STATE_WIN;
        gMenuIndex = 0;
        tone(523, 80); tone(659, 80); tone(784, 140);
    } else if (gExitCool <= 0.0f) {
        gExitCool = 1.2f;
        showMsg("LOCKED! FIND KEY");
        tone(220, 90);
    }
}

void updatePlaying(int key) {
    if (key == 'P' || key == ESCKEY) {
        gState = STATE_PAUSED;
        gMenuIndex = 0;
        return;
    }
    gLevelTime += FRAME_S;
    if (gMsgTimer > 0.0f) gMsgTimer -= FRAME_S;
    if (gExitCool > 0.0f) gExitCool -= FRAME_S;
    updatePlayer(key);
    updateBattery();
    updateMonsters();
    if (gState != STATE_PLAYING) return;     // a monster may have won
    updateItems();
    updateExit();
}

// ------------------------------------------------------------------ drawing
void drawExit(void) {
    int x = cellX(gExitC), y = cellY(gExitR);
    COLORREF col = gHasKey ? COL_EXIT_OPEN : COL_EXIT_LOCKED;
    int m = gCell / 4;
    myRect(x + m, y + gCell / 8, x + gCell - m, y + gCell - gCell / 8,
           col, COL_PANEL);
    int k = gCell / 10;
    myEllipse(x + gCell / 2 - k, y + gCell / 2 - k,
              x + gCell / 2 + k, y + gCell / 2 + k, col, col);
    if (gCell >= 26) drawText(x + gCell / 2 - 17, y - 14, 12, "EXIT", col, COL_BG);
}

void drawKeyIcon(int cx, int cy, float s, COLORREF col, COLORREF bg) {
    int r = (int)(7.0f * s);
    int r2 = (int)(3.0f * s);
    myEllipse(cx - r, cy - r, cx + r, cy + r, col, col);
    myEllipse(cx - r2, cy - r2, cx + r2, cy + r2, col, bg);
    int w = (int)(10.0f * s), h = (int)(2.0f * s);
    if (h < 1) h = 1;
    myRect(cx + r, cy - h, cx + r + w, cy + h, col, col);
    myRect(cx + r + (int)(6 * s), cy + 1, cx + r + (int)(9 * s), cy + 1 + (int)(3 * s), col, col);
    myRect(cx + r + (int)(2 * s), cy + 1, cx + r + (int)(5 * s), cy + 1 + (int)(3 * s), col, col);
}

void drawItems(void) {
    for (int i = 0; i < iCount; i++) {
        if (iTaken[i]) continue;
        float bob = sinf(gLevelTime * 3.0f + i * 1.7f) * 2.0f * (gCell / 30.0f);
        int cx = (int)iX[i], cy = (int)(iY[i] + bob);
        if (iType[i] == ITEM_BATTERY) {
            int w = (int)(5.0f * gCell / 30.0f);
            int h = (int)(8.0f * gCell / 30.0f);
            myRect(cx - w, cy - h, cx + w, cy + h, COL_BATTERY, COL_BATTERY);
            myRect(cx - w / 2, cy - h - h / 3, cx + w / 2, cy - h, COL_BATTERY, COL_BATTERY);
            myLine(cx + w / 2, cy - h / 2, cx - w / 2, cy + h / 4, COL_BG);
            myLine(cx - w / 2, cy + h / 4, cx + w / 2, cy + h / 4, COL_BG);
            myLine(cx + w / 2, cy + h / 4, cx - w / 2, cy + h, COL_BG);
        } else {
            drawKeyIcon(cx, cy, gCell / 26.0f, COL_KEY, COL_FLOOR);
        }
    }
}

void drawBeam(void) {
    if (!gLightOn || gBattery <= 0.0f) {
        gBeamX1 = gBeamY1 = gBeamX2 = gBeamY2 = 0;   // nothing to erase later
        return;
    }
    float range = flashRange();
    if (gBattery <= LOW_BATTERY) {
        float flick = 0.5f + 0.5f * sinf(gLevelTime * 20.0f);
        range *= 0.85f + 0.15f * flick;      // the light flickers when low
    }
    int x1 = (int)pX, y1 = (int)pY, x2 = (int)pX, y2 = (int)pY;
    for (int i = 0; i < BEAM_RAYS; i++) {
        float ang = gAimAngle - BEAM_HALF
                  + 2.0f * BEAM_HALF * i / (float)(BEAM_RAYS - 1);
        float rad = ang * PI / 180.0f;
        float dx = cosf(rad), dy = sinf(rad);
        float ex = pX + dx * range, ey = pY + dy * range;
        for (float d = 4.0f; d < range; d += 4.0f) {
            float sx = pX + dx * d, sy = pY + dy * d;
            if (wallAtPx(sx, sy)) { ex = sx; ey = sy; break; }
        }
        myLine((int)pX, (int)pY, (int)ex, (int)ey, COL_LIGHT);
        if ((int)ex < x1) x1 = (int)ex;
        if ((int)ey < y1) y1 = (int)ey;
        if ((int)ex > x2) x2 = (int)ex;
        if ((int)ey > y2) y2 = (int)ey;
    }
    gBeamX1 = x1 - 4;  gBeamY1 = y1 - 4;
    gBeamX2 = x2 + 4;  gBeamY2 = y2 + 4;
}

void drawMonsters(void) {
    for (int i = 0; i < mCount; i++) {
        COLORREF body = mFrozen[i] ? COL_FROZEN
                      : (mType[i] == TYPE_HUNTER ? COL_HUNTER : COL_STALKER);
        COLORREF eye = mFrozen[i] ? COL_EYE_FROZEN
                     : (mAwake[i] ? COL_EYE_AWAKE : COL_EYE_SLEEP);
        int r = (int)monsterRadius(i);
        int x = (int)mX[i], y = (int)mY[i];
        myEllipse(x - r, y - r, x + r, y + r, body, body);
        // two eyes that look towards the player
        float dx = pX - mX[i], dy = pY - mY[i];
        float d = sqrtf(dx * dx + dy * dy);
        float ux = 0.0f, uy = 1.0f;
        if (d > 0.1f) { ux = dx / d; uy = dy / d; }
        float fwd = 4.0f * gCell / 30.0f, side = 4.0f * gCell / 30.0f;
        float er = 2.2f * gCell / 30.0f;
        if (er < 1.5f) er = 1.5f;
        int e1x = (int)(mX[i] + ux * fwd - uy * side);
        int e1y = (int)(mY[i] + uy * fwd + ux * side);
        int e2x = (int)(mX[i] + ux * fwd + uy * side);
        int e2y = (int)(mY[i] + uy * fwd - ux * side);
        myEllipse(e1x - (int)er, e1y - (int)er, e1x + (int)er, e1y + (int)er, eye, eye);
        myEllipse(e2x - (int)er, e2y - (int)er, e2x + (int)er, e2y + (int)er, eye, eye);
    }
}

void drawPlayer(void) {
    float rad = gAimAngle * PI / 180.0f;
    float ax = cosf(rad), ay = sinf(rad);
    float r = playerRadius();
    bool blink = (pInvuln > 0.0f) && (((int)(pInvuln * 8.0f)) % 2 == 0);
    if (!blink) {
        int pr = (int)r;
        myEllipse((int)pX - pr, (int)pY - pr, (int)pX + pr, (int)pY + pr,
                  COL_PLAYER, COL_PLAYER);
        int fr = (int)(r * 0.55f);
        int fx = (int)(pX + ax * r * 0.5f), fy = (int)(pY + ay * r * 0.5f);
        myEllipse(fx - fr, fy - fr, fx + fr, fy + fr, COL_SKIN, COL_SKIN);
        int lr = (int)(r * 0.33f);
        int lx = (int)(pX + ax * r * 1.25f), ly = (int)(pY + ay * r * 1.25f);
        COLORREF lc = (gLightOn && gBattery > 0.0f) ? COL_BATTERY : COL_MUTED;
        myEllipse(lx - lr, ly - lr, lx + lr, ly + lr, lc, lc);
    }
    // short aim guide in front of the player
    myLine((int)(pX + ax * (r + 2)), (int)(pY + ay * (r + 2)),
           (int)(pX + ax * (r + gCell * 0.6f)), (int)(pY + ay * (r + gCell * 0.6f)),
           COL_LIGHT);
}

// ---------------------------------------------------- HUD (drawn in pieces)
void drawHearts(void) {
    for (int i = 0; i < PLAYER_HEALTH; i++) {
        int hx = 122 + i * 26, hy = 40;
        if (i < pHealth) myEllipse(hx - 8, hy - 8, hx + 8, hy + 8, COL_DANGER, COL_DANGER);
        else myEllipse(hx - 8, hy - 8, hx + 8, hy + 8, COL_HEART_EMPTY, COL_BG);
    }
}

void drawBatteryBar(void) {
    myRect(214, 30, 362, 46, COL_MUTED, COL_BG);
    COLORREF barCol = gBattery > 50.0f ? COL_EXIT_OPEN
                    : (gBattery > LOW_BATTERY ? COL_BATTERY : COL_DANGER);
    int w = (int)(146.0f * gBattery / BATTERY_MAX);
    if (w > 0) myRect(216, 32, 216 + w, 44, barCol, barCol);
    char buf[24];
    snprintf(buf, sizeof(buf), "%d%%", (int)gBattery);
    drawText(368, 30, 14, buf, COL_TEXT, COL_BG);
}

void drawKeyStatus(void) {
    drawKeyIcon(442, 38, 1.0f, gHasKey ? COL_KEY : COL_MUTED, COL_BG);
    char buf[24];
    snprintf(buf, sizeof(buf), "KEY %s", gHasKey ? "YES" : "NO");
    drawText(460, 30, 14, buf, gHasKey ? COL_KEY : COL_MUTED, COL_BG);
}

void drawTimeText(void) {
    char buf[24];
    snprintf(buf, sizeof(buf), "TIME %d S", (int)gLevelTime);
    drawText(gWinW - 170, 30, 10, buf, COL_MUTED, COL_BG);
    gShownTime = (int)gLevelTime;
}

void drawMessage(void) {
    if (gMsgTimer > 0.0f) {
        int tw = (int)strlen(gMessage) * 9;
        drawText(gWinW / 2 - tw / 2, gMapY + gMapH + 8, 14, gMessage, COL_LIGHT, COL_BG);
    }
    gMsgShown = (gMsgTimer > 0.0f);
}

// the parts of the HUD that never change during one sector
void drawHUDStatic(void) {
    drawText(24, 10, 16, "LIGHT HUNTER", COL_TEXT, COL_BG);
    drawText(24, 30, 10, "SURVIVE IN DARK", COL_MUTED, COL_BG);
    drawText(112, 12, 10, "LIVES", COL_MUTED, COL_BG);
    drawText(214, 12, 10, "BATTERY", COL_MUTED, COL_BG);
    char buf[24];
    snprintf(buf, sizeof(buf), "SECTOR %d", gLevel);
    drawText(gWinW - 170, 10, 16, buf, COL_TEXT, COL_BG);
    if (gChallenge) drawText(gWinW - 170, 44, 10, "LIGHTS OUT!", COL_DANGER, COL_BG);
    drawText(20, gWinH - 26, 12, "ARROWS MOVE Q E AIM", COL_MUTED, COL_BG);
    int hw = (int)strlen("F LIGHT  P PAUSE") * 9;
    drawText(gWinW - 20 - hw, gWinH - 26, 12, "F LIGHT  P PAUSE", COL_MUTED, COL_BG);
}

// the whole HUD, used when the screen is rebuilt from scratch
void drawHUDAll(void) {
    drawHUDStatic();
    drawHearts();
    drawBatteryBar();
    drawKeyStatus();
    drawTimeText();
    drawMessage();
    gShownHealth = pHealth;
    gShownKey = (int)gHasKey;
}

// only the HUD pieces that actually changed since the last frame
void updateHUDIncremental(void) {
    fillBg(212, 28, 432, 48);          // battery bar + percentage area
    drawBatteryBar();
    if ((int)gLevelTime != gShownTime) {
        fillBg(gWinW - 172, 24, gWinW - 40, 42);
        drawTimeText();
    }
    if (pHealth != gShownHealth) {
        gShownHealth = pHealth;
        fillBg(112, 26, 212, 54);
        drawHearts();
    }
    if ((int)gHasKey != gShownKey) {
        gShownKey = (int)gHasKey;
        fillBg(434, 22, 540, 52);
        drawKeyStatus();
    }
    bool msg = (gMsgTimer > 0.0f);
    if (msg || gMsgShown) {
        fillBg(gMapX, gMapY + gMapH + 4, gMapX + gMapW, gMapY + gMapH + 26);
        if (msg) drawMessage();
        gMsgShown = msg;
    }
}

// ---------------------------------------------------- full and partial draws
// rebuilds the whole play screen: strips, board, exit, beam, items,
// monsters, player and the full HUD
void drawFullPlayScreen(void) {
    fillBg(0, 0, gWinW, gMapY);
    fillBg(0, gMapY + gMapH, gWinW, gWinH);
    fillBg(0, gMapY, gMapX, gMapY + gMapH);
    fillBg(gMapX + gMapW, gMapY, gWinW, gMapY + gMapH);
    blitBoard();
    drawExit();
    drawBeam();
    drawItems();
    drawMonsters();
    drawPlayer();
    drawHUDAll();
    pDrawX = pX;  pDrawY = pY;
    for (int i = 0; i < mCount; i++) {
        mDrawX[i] = mX[i];
        mDrawY[i] = mY[i];
    }
    gNeedFull = false;
}

// one frame of the game: erase the squares the moving things used last
// frame, then draw them again at their new places
void drawPlayingFrame(void) {
    if (gNeedFull) {
        drawFullPlayScreen();
        return;
    }
    int ux1 = 32000, uy1 = 32000, ux2 = -32000, uy2 = -32000;

    // the old beam box (from the last frame) and the player (old + new)
    if (gBeamX2 > gBeamX1)
        unionRect(&ux1, &uy1, &ux2, &uy2, gBeamX1, gBeamY1, gBeamX2, gBeamY2);
    int pr = (int)(playerRadius() + gCell * 0.6f) + 6;
    unionRect(&ux1, &uy1, &ux2, &uy2,
              (int)pX - pr, (int)pY - pr, (int)pX + pr, (int)pY + pr);
    if (pDrawX > 0.0f)
        unionRect(&ux1, &uy1, &ux2, &uy2,
                  (int)pDrawX - pr, (int)pDrawY - pr,
                  (int)pDrawX + pr, (int)pDrawY + pr);

    // monsters (old + new boxes)
    for (int i = 0; i < mCount; i++) {
        int mr = (int)monsterRadius(i) + 5;
        unionRect(&ux1, &uy1, &ux2, &uy2,
                  (int)mX[i] - mr, (int)mY[i] - mr,
                  (int)mX[i] + mr, (int)mY[i] + mr);
        unionRect(&ux1, &uy1, &ux2, &uy2,
                  (int)mDrawX[i] - mr, (int)mDrawY[i] - mr,
                  (int)mDrawX[i] + mr, (int)mDrawY[i] + mr);
    }

    // items bob up and down inside their own square
    for (int i = 0; i < iCount; i++) {
        if (iTaken[i]) continue;
        int c = colOf(iX[i]), r = rowOf(iY[i]);
        unionRect(&ux1, &uy1, &ux2, &uy2,
                  cellX(c), cellY(r), cellX(c) + gCell, cellY(r) + gCell);
    }

    // restore that area from the cached board, then draw the moving layers
    if (ux2 > ux1) {
        if (ux1 < gMapX) ux1 = gMapX;
        if (uy1 < gMapY) uy1 = gMapY;
        if (ux2 > gMapX + gMapW) ux2 = gMapX + gMapW;
        if (uy2 > gMapY + gMapH) uy2 = gMapY + gMapH;
        blitFromCache(ux1, uy1, ux2, uy2);
    }
    drawExit();
    drawBeam();
    drawItems();
    drawMonsters();
    drawPlayer();

    pDrawX = pX;  pDrawY = pY;
    for (int i = 0; i < mCount; i++) {
        mDrawX[i] = mX[i];
        mDrawY[i] = mY[i];
    }
    updateHUDIncremental();
}

// -------------------------------------------------------------------- menus
void drawButton(int x, int y, int w, int h, const char* label, bool selected) {
    COLORREF line = selected ? COL_LIGHT : COL_PANEL_LINE;
    COLORREF fill = selected ? COL_PANEL : COL_BG;
    COLORREF tcol = selected ? COL_TEXT : COL_MUTED;
    myRect(x, y, x + w, y + h, line, fill);
    int tw = (int)strlen(label) * 9;
    drawText(x + (w - tw) / 2, y + h / 2 - 9, 18, label, tcol, fill);
}

// shared menu navigation: up/down move, Enter or Space confirm.
// returns the chosen option number, or -1 while nothing was chosen
int updateOptions(int count, int key) {
    if (gMenuIndex >= count) gMenuIndex = 0;
    if (key == UPKEY) {
        gMenuIndex = (gMenuIndex + count - 1) % count;
        tone(500, 15);
    }
    if (key == DOWNKEY) {
        gMenuIndex = (gMenuIndex + 1) % count;
        tone(500, 15);
    }
    if (key == 13 || key == 32) {            // Enter or Space
        tone(620, 25);
        return gMenuIndex;
    }
    return -1;
}

void drawMenu(void) {
    myRect(0, 0, gWinW, gWinH, COL_BG, COL_BG);
    int cx = gWinW / 2;
    drawTextBig(cx - 170, 100, 56, "LIGHT HUNTER", COL_TEXT, COL_BG);
    int sw = (int)strlen("SURVIVE IN THE DARK") * 9;
    drawText(cx - sw / 2, 180, 16, "SURVIVE IN THE DARK", COL_LIGHT, COL_BG);
    int x = cx - 190, y0 = 280;
    drawButton(x, y0, 380, 46, "START SECTOR 1", gMenuIndex == 0);
    drawButton(x, y0 + 58, 380, 46, "LIGHTS OUT MODE", gMenuIndex == 1);
    drawButton(x, y0 + 116, 380, 46, "QUIT", gMenuIndex == 2);
    const char* desc;
    if (gMenuIndex == 0)      desc = "FIND KEY AND ESCAPE";
    else if (gMenuIndex == 1) desc = "DOUBLE DRAIN SPEED";
    else                      desc = "LEAVE THE DARKNESS";
    int dw = (int)strlen(desc) * 8;
    drawText(cx - dw / 2, y0 + 174, 14, desc, COL_MUTED, COL_BG);
    dw = (int)strlen("ARROWS AND ENTER") * 8;
    drawText(cx - dw / 2, 520, 12, "ARROWS AND ENTER", COL_MUTED, COL_BG);
    dw = (int)strlen("ESC QUITS THE GAME") * 8;
    drawText(cx - dw / 2, 540, 10, "ESC QUITS THE GAME", COL_MUTED, COL_BG);
}

void updateMenu(int key) {
    if (key == ESCKEY) { gQuit = true; return; }
    int c = updateOptions(3, key);
    if (c == 0) startGame(1, false);
    else if (c == 1) startGame(1, true);
    else if (c == 2) gQuit = true;
}

// draws the centred panel used by the pause / game over / victory screens
void drawPanel(const char* title, COLORREF accent) {
    int cx = gWinW / 2;
    myRect(cx - 280, 170, cx + 280, 570, accent, COL_PANEL);
    int tw = (int)strlen(title) * 21;
    drawTextBig(cx - tw / 2, 200, 40, title, accent, COL_PANEL);
}

void drawPause(void) {
    drawPanel("PAUSED", COL_LIGHT);
    int cx = gWinW / 2;
    int sw = (int)strlen("THE DARKNESS WAITS") * 8;
    drawText(cx - sw / 2, 256, 13, "THE DARKNESS WAITS", COL_MUTED, COL_PANEL);
    int x = cx - 190;
    drawButton(x, 290, 380, 46, "RESUME", gMenuIndex == 0);
    drawButton(x, 348, 380, 46, "RESTART SECTOR", gMenuIndex == 1);
    drawButton(x, 406, 380, 46, "MAIN MENU", gMenuIndex == 2);
    sw = (int)strlen("P OR ESC RESUME") * 8;
    drawText(cx - sw / 2, 470, 11, "P OR ESC RESUME", COL_MUTED, COL_PANEL);
}

void updatePaused(int key) {
    if (key == 'P' || key == ESCKEY) { gState = STATE_PLAYING; return; }
    int c = updateOptions(3, key);
    if (c == 0) gState = STATE_PLAYING;
    else if (c == 1) startGame(gLevel, gChallenge);
    else if (c == 2) { gState = STATE_MENU; gMenuIndex = 0; }
}

void drawOver(void) {
    drawPanel("YOU WERE CAUGHT", COL_DANGER);
    int cx = gWinW / 2;
    char buf[24];
    snprintf(buf, sizeof(buf), "SECTOR %d  TIME %ds", gLevel, (int)gLevelTime);
    int sw = (int)strlen(buf) * 8;
    drawText(cx - sw / 2, 256, 13, buf, COL_MUTED, COL_PANEL);
    int x = cx - 190;
    drawButton(x, 320, 380, 46, "RETRY SECTOR", gMenuIndex == 0);
    drawButton(x, 378, 380, 46, "MAIN MENU", gMenuIndex == 1);
}

void updateOver(int key) {
    if (key == ESCKEY) { gState = STATE_MENU; gMenuIndex = 0; return; }
    int c = updateOptions(2, key);
    if (c == 0) startGame(gLevel, gChallenge);
    else if (c == 1) { gState = STATE_MENU; gMenuIndex = 0; }
}

void drawWin(void) {
    drawPanel("YOU ESCAPED!", COL_EXIT_OPEN);
    int cx = gWinW / 2;
    char buf[24];
    snprintf(buf, sizeof(buf), "SECTOR %d CLEARED", gLevel);
    int sw = (int)strlen(buf) * 8;
    drawText(cx - sw / 2, 256, 13, buf, COL_MUTED, COL_PANEL);
    int x = cx - 190;
    drawButton(x, 320, 380, 46, gLevel == 1 ? "NEXT SECTOR" : "PLAY AGAIN", gMenuIndex == 0);
    drawButton(x, 378, 380, 46, "MAIN MENU", gMenuIndex == 1);
}

void updateWin(int key) {
    if (key == ESCKEY) { gState = STATE_MENU; gMenuIndex = 0; return; }
    int c = updateOptions(2, key);
    if (c == 0) startGame(gLevel == 1 ? 2 : 1, gChallenge);
    else if (c == 1) { gState = STATE_MENU; gMenuIndex = 0; }
}

// draws whatever screen belongs to the current state
void drawCurrentScreen(void) {
    if (gState == STATE_MENU) {
        drawMenu();
        return;
    }
    if (gState == STATE_PLAYING) {
        drawPlayingFrame();
        return;
    }
    drawFullPlayScreen();               // the world behind the panel
    if (gState == STATE_PAUSED) drawPause();
    else if (gState == STATE_OVER) drawOver();
    else drawWin();
}

// The console window can repaint itself (after minimizing, for example)
// and erase everything.  Two corner pixels tell us when that happened.
bool screenLooksRight(void) {
    HWND console = GetConsoleWindow();
    HDC winDC = GetDC(console);
    COLORREF corner = GetPixel(winDC, 5, 5);
    bool ok = (corner == COL_BG);
    if (ok && gState != STATE_MENU) {
        COLORREF wall = GetPixel(winDC, gMapX + gCell / 2, gMapY + gCell / 2);
        ok = (wall == COL_WALL);
    }
    ReleaseDC(console, winDC);
    return ok;
}

// -------------------------------------------------------------- entry point
#ifndef LIGHT_HUNTER_LOGIC_TEST
int main() {
    // Windows Terminal hides our drawings: move into a classic console first
    if (!inClassicConsole()) {
        if (relaunchInClassicConsole()) return 0;
    }
    setupWindow();
    gState = STATE_MENU;
    gMenuIndex = 0;
    gQuit = false;
    gUiDirty = true;                    // draw the first menu

    while (!gQuit) {
        DWORD t0 = GetTickCount();

        // 1. INPUT: which key was pressed? (0 means none)
        // (wait 0 ms: the frame timer below already controls the speed,
        //  so the game never wastes 20 ms per frame waiting for a key)
        int key = CheckKeyPressed(0);

        // 2. UPDATE: change variables, never wait for the player here
        int stateBefore = gState;
        int menuBefore = gMenuIndex;
        if (gState == STATE_MENU)         updateMenu(key);
        else if (gState == STATE_PLAYING) updatePlaying(key);
        else if (gState == STATE_PAUSED)  updatePaused(key);
        else if (gState == STATE_OVER)    updateOver(key);
        else                              updateWin(key);
        bool changed = (gState != stateBefore) || (gMenuIndex != menuBefore);

        // 3. DRAW: only what changed.  The board is never cleared, so the
        //    picture stays steady instead of flashing every frame.
        if (gState == STATE_PLAYING) {
            if (changed) gNeedFull = true;
            if (!screenLooksRight()) gNeedFull = true;
            drawPlayingFrame();
        } else if (changed || gUiDirty || !screenLooksRight()) {
            drawCurrentScreen();
            gUiDirty = false;
        }

        // 4. WAIT: keep every frame at about the same length
        DWORD spent = GetTickCount() - t0;
        if (spent < FRAME_MS) Sleep(FRAME_MS - spent);
    }
    return 0;
}
#endif // LIGHT_HUNTER_LOGIC_TEST
