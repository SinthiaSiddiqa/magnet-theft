#include <GL/freeglut.h>
#include <cmath>
#include <vector>
#include <string>
#include <sstream>

using namespace std;


const int WINDOW_W = 1000;
const int WINDOW_H = 700;
const float PLAYER_RADIUS = 14.0f;
const float PLAYER_SPEED = 3.0f;
const float MAGNET_RANGE = 130.0f;
const float KEY_SPEED = 2.0f;
const float BOX_SPEED = 1.2f;
const float PI = 3.14159265359f;

bool keysDown[256] = {false};
bool specialKeys[256] = {false};

float magnetPulse = 1.0f;
float magnetPulseDir = 0.015f;
float sawAngle = 0.0f;
float globalTimeSec = 0.0f;

int currentLevel = 0;
bool showMenu = true;
bool gameWon = false;
bool gameOver = false;

struct Vec2 {
    float x, y;
};

struct Wall {
    float x, y, w, h;
};

struct Player {
    float x, y;
    float r;
    bool magnetOn;
    int hp;
    int portalCooldown;
};

struct KeyObj {
    float x, y;
    float size;
    bool collected;
    bool movable;
};

struct Coin {
    float x, y;
    float r;
    bool taken;
};

struct BoxObj {
    float x, y;
    float size;
    bool active;
};

struct Door {
    float x, y, w, h;
    bool open;
};

struct Trap {
    float x, y;
    float radius;
    bool rotatingSaw;
    bool movable;
    float dx, dy;
};

struct SwitchPad {
    float x, y, w, h;
    bool active;
};

struct Portal {
    float x, y;
    float radius;
    int targetIndex;
};

struct Level {
    vector<Wall> walls;
    vector<KeyObj> keys;
    vector<Coin> coins;
    vector<BoxObj> boxes;
    vector<Trap> traps;
    vector<SwitchPad> switches;
    vector<Portal> portals;
    Door door;
    Vec2 playerStart;
    string name;
    bool requireSwitch;
};

vector<Level> levels;
Player player;
int score = 0;


float clampf(float v, float mn, float mx) {
    if (v < mn) return mn;
    if (v > mx) return mx;
    return v;
}

float dist2(float x1, float y1, float x2, float y2) {
    float dx = x1 - x2;
    float dy = y1 - y2;
    return sqrtf(dx * dx + dy * dy);
}

bool circleRectCollision(float cx, float cy, float r, const Wall& w) {
    float nearestX = clampf(cx, w.x, w.x + w.w);
    float nearestY = clampf(cy, w.y, w.y + w.h);
    float dx = cx - nearestX;
    float dy = cy - nearestY;
    return (dx * dx + dy * dy) <= r * r;
}

bool pointInRect(float px, float py, float x, float y, float w, float h) {
    return px >= x && px <= x + w && py >= y && py <= y + h;
}

bool rectRect(float x1, float y1, float w1, float h1, float x2, float y2, float w2, float h2) {
    return !(x1 + w1 < x2 || x2 + w2 < x1 || y1 + h1 < y2 || y2 + h2 < y1);
}

bool canPlaceCircle(float x, float y, float r) {
    for (auto& w : levels[currentLevel].walls) {
        if (circleRectCollision(x, y, r, w)) return false;
    }
    return true;
}

void drawPixel(int x, int y) {
    glVertex2i(x, y);
}

void plotCirclePoints(int xc, int yc, int x, int y) {
    drawPixel(xc + x, yc + y);
    drawPixel(xc - x, yc + y);
    drawPixel(xc + x, yc - y);
    drawPixel(xc - x, yc - y);
    drawPixel(xc + y, yc + x);
    drawPixel(xc - y, yc + x);
    drawPixel(xc + y, yc - x);
    drawPixel(xc - y, yc - x);
}

void midpointCircle(int xc, int yc, int r) {
    int x = 0;
    int y = r;
    int d = 1 - r;

    glBegin(GL_POINTS);
    while (x <= y) {
        plotCirclePoints(xc, yc, x, y);
        if (d < 0) d += 2 * x + 3;
        else {
            d += 2 * (x - y) + 5;
            y--;
        }
        x++;
    }
    glEnd();
}

void bresenhamLine(int x1, int y1, int x2, int y2) {
    int dx = abs(x2 - x1);
    int dy = abs(y2 - y1);
    int sx = (x1 < x2) ? 1 : -1;
    int sy = (y1 < y2) ? 1 : -1;
    int err = dx - dy;

    glBegin(GL_POINTS);
    while (true) {
        drawPixel(x1, y1);
        if (x1 == x2 && y1 == y2) break;
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x1 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y1 += sy;
        }
    }
    glEnd();
}


void drawFilledRect(float x, float y, float w, float h) {
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void drawText(float x, float y, const string& text, void* font = GLUT_BITMAP_HELVETICA_18) {
    glRasterPos2f(x, y);
    for (char c : text) glutBitmapCharacter(font, c);
}

void drawBall(float cx, float cy, float r) {
    glColor3f(0.15f, 0.55f, 1.0f);
    for (int rr = (int)r; rr >= 1; --rr) midpointCircle((int)cx, (int)cy, rr);

    glColor3f(1.0f, 1.0f, 1.0f);
    midpointCircle((int)(cx - r / 3), (int)(cy + r / 3), (int)(r / 5));
}

void drawKeyShape(float x, float y, float s) {
    glColor3f(1.0f, 0.85f, 0.1f);
    for (int rr = (int)(s * 0.28f); rr >= 1; --rr) midpointCircle((int)x, (int)y, rr);

    glBegin(GL_QUADS);
    glVertex2f(x, y - s * 0.08f);
    glVertex2f(x + s * 0.75f, y - s * 0.08f);
    glVertex2f(x + s * 0.75f, y + s * 0.08f);
    glVertex2f(x, y + s * 0.08f);
    glEnd();

    glBegin(GL_QUADS);
    glVertex2f(x + s * 0.55f, y - s * 0.08f);
    glVertex2f(x + s * 0.62f, y - s * 0.08f);
    glVertex2f(x + s * 0.62f, y - s * 0.28f);
    glVertex2f(x + s * 0.55f, y - s * 0.28f);

    glVertex2f(x + s * 0.68f, y - s * 0.08f);
    glVertex2f(x + s * 0.75f, y - s * 0.08f);
    glVertex2f(x + s * 0.75f, y - s * 0.22f);
    glVertex2f(x + s * 0.68f, y - s * 0.22f);
    glEnd();
}

void drawCoin(float x, float y, float r) {
    glColor3f(1.0f, 0.82f, 0.05f);
    for (int rr = (int)r; rr >= 1; --rr) midpointCircle((int)x, (int)y, rr);
    glColor3f(1.0f, 0.95f, 0.6f);
    midpointCircle((int)x, (int)y, (int)(r * 0.6f));
}

void drawBox(float x, float y, float s) {
    glColor3f(0.55f, 0.58f, 0.65f);
    drawFilledRect(x - s / 2, y - s / 2, s, s);
    glColor3f(0.2f, 0.2f, 0.2f);
    bresenhamLine((int)(x - s / 2), (int)(y - s / 2), (int)(x + s / 2), (int)(y + s / 2));
    bresenhamLine((int)(x - s / 2), (int)(y + s / 2), (int)(x + s / 2), (int)(y - s / 2));
}

void drawSaw(float x, float y, float r, float angle) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glRotatef(angle, 0, 0, 1);

    glColor3f(0.82f, 0.84f, 0.88f);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 12; i++) {
        float a1 = (2 * PI / 12) * i;
        float a2 = (2 * PI / 12) * (i + 1);
        float mid = (a1 + a2) / 2.0f;
        glVertex2f(cos(a1) * r * 0.78f, sin(a1) * r * 0.78f);
        glVertex2f(cos(a2) * r * 0.78f, sin(a2) * r * 0.78f);
        glVertex2f(cos(mid) * r * 1.18f, sin(mid) * r * 1.18f);
    }
    glEnd();

    glColor3f(0.65f, 0.67f, 0.72f);
    for (int rr = (int)(r * 0.72f); rr >= 1; --rr) midpointCircle(0, 0, rr);
    glColor3f(0.15f, 0.15f, 0.15f);
    for (int rr = (int)(r * 0.2f); rr >= 1; --rr) midpointCircle(0, 0, rr);

    glPopMatrix();
}

void drawDoor(const Door& d) {
    if (d.open) glColor3f(0.1f, 0.75f, 0.2f);
    else glColor3f(0.4f, 0.22f, 0.1f);
    drawFilledRect(d.x, d.y, d.w, d.h);

    glColor3f(0.9f, 0.9f, 0.2f);
    if (!d.open) {
        for (int rr = 5; rr >= 1; --rr)
            midpointCircle((int)(d.x + d.w - 10), (int)(d.y + d.h / 2), rr);
    }
}

void drawSwitch(const SwitchPad& sw) {
    if (sw.active) glColor3f(0.2f, 1.0f, 0.3f);
    else glColor3f(0.9f, 0.2f, 0.2f);
    drawFilledRect(sw.x, sw.y, sw.w, sw.h);
}

void drawMagnetRing(float x, float y, float r) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(magnetPulse, magnetPulse, 1.0f);
    glColor3f(0.85f, 0.9f, 1.0f);
    midpointCircle(0, 0, (int)r);
    midpointCircle(0, 0, (int)(r * 0.68f));
    glPopMatrix();
}

void drawPortal(float x, float y, float r, bool entryPortal) {
    if (entryPortal) glColor3f(0.4f, 0.95f, 1.0f);
    else glColor3f(0.85f, 0.3f, 1.0f);

    for (int rr = (int)r; rr >= 1; --rr) midpointCircle((int)x, (int)y, rr);

    glColor3f(0.05f, 0.05f, 0.1f);
    for (int rr = (int)(r * 0.55f); rr >= 1; --rr) midpointCircle((int)x, (int)y, rr);

    glColor3f(1.0f, 1.0f, 1.0f);
    midpointCircle((int)x, (int)y, (int)(r * 0.8f));
}

Level makeLevel1() {
    Level l;
    l.name = "Level 1 - First Pull";
    l.playerStart = {90, 100};
    l.requireSwitch = false;
    l.door = {900, 80, 50, 110, false};

    l.walls = {
        {0, 0, 1000, 20}, {0, 680, 1000, 20}, {0, 0, 20, 700}, {980, 0, 20, 700},
        {220, 0, 20, 420}, {220, 520, 20, 180},
        {480, 180, 20, 520}, {720, 0, 20, 410}
    };

    l.keys.push_back({170, 600, 36, false, true});
    l.coins.push_back({135, 300, 10, false});
    l.coins.push_back({540, 90, 10, false});
    l.traps.push_back({600, 510, 22, true, true, 0, 0});
    return l;
}

Level makeLevel2() {
    Level l;
    l.name = "Level 2 - Switch Box";
    l.playerStart = {80, 590};
    l.requireSwitch = true;
    l.door = {905, 540, 45, 110, false};

    l.walls = {
        {0, 0, 1000, 20}, {0, 680, 1000, 20}, {0, 0, 20, 700}, {980, 0, 20, 700},
        {180, 150, 650, 20}, {180, 150, 20, 420}, {810, 150, 20, 420},
        {350, 300, 300, 20}, {500, 450, 250, 20}
    };

    l.keys.push_back({120, 120, 34, false, true});
    l.boxes.push_back({430, 100, 36, true});
    l.switches.push_back({885, 120, 45, 25, false});
    l.traps.push_back({640, 380, 24, true, true, 0, 0});
    l.traps.push_back({300, 600, 20, false, false, 0, 0});
    return l;
}

Level makeLevel3() {
    Level l;
    l.name = "Level 3 - Risky Magnet";
    l.playerStart = {75, 100};
    l.requireSwitch = false;
    l.door = {900, 560, 50, 90, false};

    l.walls = {
        {0, 0, 1000, 20}, {0, 680, 1000, 20}, {0, 0, 20, 700}, {980, 0, 20, 700},
        {180, 120, 20, 560}, {360, 0, 20, 500}, {560, 180, 20, 520}, {760, 0, 20, 500},
        {200, 480, 180, 20}, {580, 180, 180, 20}
    };


    l.keys.push_back({515, 205, 34, false, true});

    l.coins.push_back({120, 500, 10, false});
    l.coins.push_back({905, 180, 10, false});

    l.traps.push_back({540, 145, 18, false, true, 0, 0});
    l.traps.push_back({860, 330, 25, true, true, 0, 0});
    l.traps.push_back({300, 260, 20, false, false, 0, 0});


    l.portals.push_back({120, 220, 18, 1});
    l.portals.push_back({805, 330, 18, 0});

    return l;
}

void initLevels() {
    levels.clear();
    levels.push_back(makeLevel1());
    levels.push_back(makeLevel2());
    levels.push_back(makeLevel3());
}

void loadLevel(int idx) {
    if (idx >= (int)levels.size()) {
        gameWon = true;
        return;
    }

    currentLevel = idx;
    player.x = levels[idx].playerStart.x;
    player.y = levels[idx].playerStart.y;
    player.r = PLAYER_RADIUS;
    player.magnetOn = false;
    player.hp = 3;
    player.portalCooldown = 0;
    gameOver = false;
}

Level& L() {
    return levels[currentLevel];
}

bool allKeysCollected() {
    for (auto& k : L().keys) if (!k.collected) return false;
    return true;
}

bool allSwitchesActive() {
    if (!L().requireSwitch) return true;
    for (auto& s : L().switches) if (!s.active) return false;
    return true;
}

void tryMovePlayer(float dx, float dy) {
    float nx = player.x + dx;
    float ny = player.y + dy;

    bool blocked = false;
    for (auto& w : L().walls) {
        if (circleRectCollision(nx, ny, player.r, w)) {
            blocked = true;
            break;
        }
    }

    if (!blocked) {
        player.x = nx;
        player.y = ny;
    }
}

void updateMagnetObjects() {
    if (!player.magnetOn) return;

    for (auto& k : L().keys) {
        if (k.collected || !k.movable) continue;
        float d = dist2(player.x, player.y, k.x, k.y);
        if (d < MAGNET_RANGE && d > 1.0f) {
            float dx = player.x - k.x;
            float dy = player.y - k.y;
            k.x += (dx / d) * KEY_SPEED;
            k.y += (dy / d) * KEY_SPEED;
        }
    }

    for (auto& b : L().boxes) {
        if (!b.active) continue;
        float d = dist2(player.x, player.y, b.x, b.y);
        if (d < MAGNET_RANGE && d > 1.0f) {
            float dx = player.x - b.x;
            float dy = player.y - b.y;
            b.x += (dx / d) * BOX_SPEED;
            b.y += (dy / d) * BOX_SPEED;
        }
    }

    for (auto& t : L().traps) {
        if (!t.movable) continue;
        float d = dist2(player.x, player.y, t.x, t.y);
        if (d < MAGNET_RANGE && d > 1.0f) {
            float dx = player.x - t.x;
            float dy = player.y - t.y;
            t.x += (dx / d) * 1.8f;
            t.y += (dy / d) * 1.8f;
        }
    }
}

void updateSwitches() {
    for (auto& sw : L().switches) {
        sw.active = false;
        for (auto& b : L().boxes) {
            if (pointInRect(b.x, b.y, sw.x, sw.y, sw.w, sw.h)) sw.active = true;
        }
    }
}

void collectObjects() {
    for (auto& k : L().keys) {
        if (!k.collected && dist2(player.x, player.y, k.x, k.y) <= player.r + 20.0f) {
            k.collected = true;
            score += 50;
        }
    }

    for (auto& c : L().coins) {
        if (!c.taken && dist2(player.x, player.y, c.x, c.y) <= player.r + c.r + 2.0f) {
            c.taken = true;
            score += 10;
        }
    }
}

void updateDoor() {
    if (allKeysCollected() && allSwitchesActive()) {
        L().door.open = true;
    }
}

void updatePortals() {
    if (player.portalCooldown > 0) {
        player.portalCooldown--;
        return;
    }

    for (int i = 0; i < (int)L().portals.size(); i++) {
        Portal& p = L().portals[i];
        if (dist2(player.x, player.y, p.x, p.y) <= player.r + p.radius) {
            int target = p.targetIndex;
            if (target >= 0 && target < (int)L().portals.size()) {
                Portal& dest = L().portals[target];
                if (canPlaceCircle(dest.x, dest.y, player.r)) {
                    player.x = dest.x;
                    player.y = dest.y;
                    player.portalCooldown = 20;
                }
            }
            return;
        }
    }
}

void checkDoorReached() {
    if (!L().door.open) return;
    if (pointInRect(player.x, player.y, L().door.x, L().door.y, L().door.w, L().door.h)) {
        loadLevel(currentLevel + 1);
    }
}

void checkTrapDamage() {
    for (auto& t : L().traps) {
        if (dist2(player.x, player.y, t.x, t.y) <= player.r + t.radius * 0.8f) {
            player.hp--;
            player.x = L().playerStart.x;
            player.y = L().playerStart.y;
            player.magnetOn = false;
            player.portalCooldown = 0;
            if (player.hp <= 0) gameOver = true;
            return;
        }
    }
}

void updateMovement() {
    float dx = 0, dy = 0;
    if (keysDown['w'] || keysDown['W']) dy += PLAYER_SPEED;
    if (keysDown['s'] || keysDown['S']) dy -= PLAYER_SPEED;
    if (keysDown['a'] || keysDown['A']) dx -= PLAYER_SPEED;
    if (keysDown['d'] || keysDown['D']) dx += PLAYER_SPEED;

    if (dx != 0) tryMovePlayer(dx, 0);
    if (dy != 0) tryMovePlayer(0, dy);
}

void update() {
    if (showMenu || gameWon || gameOver) return;

    globalTimeSec += 0.016f;
    sawAngle += 2.2f;
    if (sawAngle > 360.0f) sawAngle -= 360.0f;

    magnetPulse += magnetPulseDir;
    if (magnetPulse > 1.1f || magnetPulse < 0.9f) magnetPulseDir *= -1.0f;

    updateMovement();
    updateMagnetObjects();
    updateSwitches();
    updatePortals();
    collectObjects();
    updateDoor();
    checkTrapDamage();
    checkDoorReached();
}


void drawBackgroundGrid() {
    glColor3f(0.12f, 0.12f, 0.14f);
    for (int x = 0; x < WINDOW_W; x += 40) bresenhamLine(x, 0, x, WINDOW_H);
    for (int y = 0; y < WINDOW_H; y += 40) bresenhamLine(0, y, WINDOW_W, y);
}

void drawWalls() {
    glColor3f(0.35f, 0.38f, 0.45f);
    for (auto& w : L().walls) drawFilledRect(w.x, w.y, w.w, w.h);
}

void drawHUD() {
    glColor3f(1, 1, 1);
    drawText(25, 665, "Magnet Thief");
    drawText(25, 640, L().name);

    stringstream ss;
    ss << "Score: " << score;
    drawText(25, 615, ss.str());

    ss.str(""); ss.clear();
    ss << "HP: " << player.hp;
    drawText(25, 590, ss.str());

    drawText(25, 565, string("Magnet: ") + (player.magnetOn ? "ON" : "OFF") + "   [Space]");
    drawText(25, 540, "Move: WASD | Restart: R | Menu: M");

    if (!L().portals.empty()) drawText(25, 515, "Hint: Use portal to cross the blocked area");

    if (!allKeysCollected()) drawText(25, 490, "Objective: Collect all keys");
    else if (!allSwitchesActive()) drawText(25, 490, "Objective: Put box on switch");
    else drawText(25, 490, "Objective: Reach the exit door");
}

void drawLevelObjects() {
    for (int i = 0; i < (int)L().portals.size(); i++) {
        drawPortal(L().portals[i].x, L().portals[i].y, L().portals[i].radius, i == 0);
    }

    for (auto& s : L().switches) drawSwitch(s);
    for (auto& c : L().coins) if (!c.taken) drawCoin(c.x, c.y, c.r);
    for (auto& b : L().boxes) if (b.active) drawBox(b.x, b.y, b.size);
    for (auto& k : L().keys) if (!k.collected) drawKeyShape(k.x, k.y, k.size);

    for (auto& t : L().traps) {
        if (t.rotatingSaw) drawSaw(t.x, t.y, t.radius, sawAngle);
        else {
            glColor3f(0.95f, 0.18f, 0.18f);
            bresenhamLine((int)(t.x - t.radius), (int)(t.y - t.radius), (int)t.x, (int)(t.y + t.radius));
            bresenhamLine((int)t.x, (int)(t.y + t.radius), (int)(t.x + t.radius), (int)(t.y - t.radius));
            bresenhamLine((int)(t.x + t.radius), (int)(t.y - t.radius), (int)(t.x - t.radius), (int)(t.y - t.radius));
        }
    }

    drawDoor(L().door);
}

void displayMenu() {
    glColor3f(1.0f, 0.9f, 0.15f);
    drawText(365, 530, "MAGNET THIEF", GLUT_BITMAP_TIMES_ROMAN_24);

    glColor3f(1, 1, 1);
    drawText(260, 460, "A 2D puzzle game made with FreeGLUT + C++");
    drawText(250, 420, "Algorithms used: Midpoint Circle + Bresenham Line");
    drawText(270, 390, "Transformations used: Translate, Rotate, Scale");

    glColor3f(0.7f, 0.9f, 1.0f);
    drawText(300, 320, "Press ENTER to Start");
    drawText(300, 285, "Press ESC to Exit");

    glColor3f(0.95f, 0.75f, 0.2f);
    drawBall(500, 180, 30);
    glColor3f(1, 1, 1);
    drawMagnetRing(500, 180, 85);
}

void displayGameOver() {
    glColor3f(1.0f, 0.2f, 0.2f);
    drawText(425, 390, "GAME OVER", GLUT_BITMAP_TIMES_ROMAN_24);
    glColor3f(1, 1, 1);
    drawText(375, 340, "Press R to restart level");
    drawText(395, 310, "Press M for menu");
}

void displayWin() {
    glColor3f(0.2f, 1.0f, 0.25f);
    drawText(420, 390, "YOU WIN!", GLUT_BITMAP_TIMES_ROMAN_24);
    glColor3f(1, 1, 1);
    stringstream ss;
    ss << "Final Score: " << score;
    drawText(430, 350, ss.str());
    drawText(360, 315, "Press M to return to menu");
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT);

    drawBackgroundGrid();

    if (showMenu) {
        displayMenu();
    } else {
        drawWalls();
        drawLevelObjects();

        if (player.magnetOn) drawMagnetRing(player.x, player.y, MAGNET_RANGE);
        drawBall(player.x, player.y, player.r);
        drawHUD();

        if (gameOver) displayGameOver();
        if (gameWon) displayWin();
    }

    glutSwapBuffers();
}

void keyboard(unsigned char key, int, int) {
    keysDown[key] = true;

    if (showMenu) {
        if (key == 13) {
            showMenu = false;
            score = 0;
            gameWon = false;
            initLevels();
            loadLevel(0);
        }
        if (key == 27) exit(0);
        return;
    }

    if (key == ' ') {
        if (!gameOver && !gameWon) player.magnetOn = !player.magnetOn;
    }
    if (key == 'r' || key == 'R') {
        initLevels();
        loadLevel(currentLevel);
    }
    if (key == 'm' || key == 'M') {
        showMenu = true;
        gameOver = false;
        gameWon = false;
    }
    if (key == 27) exit(0);
}

void keyboardUp(unsigned char key, int, int) {
    keysDown[key] = false;
}

void timer(int) {
    update();
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

void reshape(int w, int h) {
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void initGL() {
    glClearColor(0.07f, 0.07f, 0.09f, 1.0f);
    glPointSize(2.0f);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutInitWindowPosition(120, 60);
    glutCreateWindow("Magnet Thief");

    initGL();
    initLevels();
    loadLevel(0);

    glutDisplayFunc(display);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutReshapeFunc(reshape);
    glutTimerFunc(16, timer, 0);

    glutMainLoop();
    return 0;
}
