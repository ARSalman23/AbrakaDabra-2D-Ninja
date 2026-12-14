// =====================================================================
//  ABRAKA DABRA: 2D NINJA  (Computer Graphics & Image Processing)
//  OpenGL + freeglut
//
//  v2 improvements:
//   - Real delta-time game loop (same speed on every PC)
//   - Arrow keys + A/D movement
//   - Power-ups: Heart (+1 life) and Star (3s slow-motion)
//   - Boss hexagon: needs 2 hits, each with a different shape
//   - Smooth shape MORPH animation (polar vertex interpolation)
//   - Motion trail (alpha blended ghost copies)
//   - Gradient sky + parallax background layers
//   - Capture "pop" rings, level-up / hit screen flash
//   - Pause menu (Resume / Restart / Main Menu / Exit), NEW HIGH SCORE
//   - Procedurally generated sound effects (no .wav files needed)
// =====================================================================
#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <string>
#include <cstdlib>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <algorithm>

#ifdef _WIN32
#include <mmsystem.h>
#endif

#ifdef __EMSCRIPTEN__
#include "web/web_port.h"   // browser version only (fonts, sound, high score)
#endif

int windowWidth  = 800;
int windowHeight = 650;
const float PI = 3.14159265358979323846f;

enum GameState { STATE_MENU, STATE_PLAYING, STATE_PAUSED, STATE_GAME_OVER };
GameState currentState = STATE_MENU;

enum ShapeType { SHAPE_TRIANGLE = 0, SHAPE_SQUARE = 1, SHAPE_CIRCLE = 2, SHAPE_COUNT = 3, SHAPE_HEXAGON = 4 };

struct Color {
    float r, g, b, a;
    Color(float r=1.0f, float g=1.0f, float b=1.0f, float a=1.0f) : r(r), g(g), b(b), a(a) {}
};

const Color COL_TRIANGLE(0.0f, 0.60f, 0.85f);
const Color COL_SQUARE(0.85f, 0.15f, 0.50f);
const Color COL_CIRCLE(0.88f, 0.60f, 0.05f);
const Color COL_BOSS(0.45f, 0.20f, 0.75f);
const Color COL_DARK_TEXT(0.12f, 0.16f, 0.22f);
const Color COL_MUTED_TEXT(0.40f, 0.45f, 0.55f);
const Color COL_GREEN(0.10f, 0.65f, 0.35f);
const Color COL_RED(0.85f, 0.20f, 0.20f);
const Color COL_HEART(0.90f, 0.20f, 0.35f);
const Color COL_SLOW(0.45f, 0.30f, 0.85f);

Color shapeColor(int shape) {
    if (shape == SHAPE_TRIANGLE) return COL_TRIANGLE;
    if (shape == SHAPE_SQUARE)   return COL_SQUARE;
    if (shape == SHAPE_CIRCLE)   return COL_CIRCLE;
    return COL_BOSS;
}

Color lerpColor(const Color& a, const Color& b, float t) {
    return Color(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t);
}

struct Button {
    float x1, y1, x2, y2;
    std::string text;
    Color col;
    bool isHovered;
};

bool isInside(const Button& b, float x, float y) {
    return x >= b.x1 && x <= b.x2 && y >= b.y1 && y <= b.y2;
}

Button btnStart     = { 0, 0, 0, 0, "[ENTER] PLAY MISSION", Color(0.05f, 0.70f, 0.45f), false };
Button btnExit      = { 0, 0, 0, 0, "EXIT GAME (ESC)",      Color(0.85f, 0.20f, 0.25f), false };
Button btnMenuRet   = { 0, 0, 0, 0, "[ENTER] MAIN MENU",    Color(0.05f, 0.70f, 0.45f), false };
Button btnExitOver  = { 0, 0, 0, 0, "EXIT GAME (ESC)",      Color(0.85f, 0.20f, 0.25f), false };
Button btnResume    = { 0, 0, 0, 0, "[P] RESUME",           Color(0.05f, 0.70f, 0.45f), false };
Button btnRestart   = { 0, 0, 0, 0, "[R] RESTART",          Color(0.00f, 0.60f, 0.85f), false };
Button btnPauseMenu = { 0, 0, 0, 0, "[Q] MAIN MENU",        Color(0.88f, 0.60f, 0.05f), false };
Button btnPauseExit = { 0, 0, 0, 0, "EXIT GAME (ESC)",      Color(0.85f, 0.20f, 0.25f), false };

// ---------------- Player ---------------- //
float playerX = 400.0f;
float playerY = 85.0f;
const float playerRadius = 24.0f;
int currentShape = SHAPE_TRIANGLE;
float playerRotation = 0.0f;
float playerPop = 1.0f;          // scale bump when catching something

// Morph animation (polar interpolation between two shapes)
const int MORPH_N = 72;
float morphFrom[MORPH_N];
float morphT = 1.0f;             // 0 = start of morph, 1 = finished
Color morphFromCol = COL_TRIANGLE;

// Motion trail
struct TrailPoint { float x, y, rot; };
std::vector<TrailPoint> trail;
const size_t TRAIL_LEN = 10;

struct Notice {
    float x, y;
    std::string text;
    Color col;
    float alpha;
};
std::vector<Notice> notices;

struct Spark {
    float x, y, vx, vy, size, life;
    Color col;
};
std::vector<Spark> sparks;

// Expanding ring + scaled ghost shape on capture
struct Pop {
    float x, y, rot, size, t;    // t: 0 -> 1
    int shape;
    Color col;
};
std::vector<Pop> pops;

struct Enemy {
    float x, y, speed, rot, rotSpeed, size;
    int shape;
    bool active;
    bool boss;
    int hp;
    int need[2];                 // boss: shape needed for hit 1 and hit 2
};
std::vector<Enemy> enemies;

enum PowerType { POWER_HEART = 0, POWER_SLOW = 1 };
struct PowerUp {
    float x, y, speed, phase;
    int type;
    bool active;
};
std::vector<PowerUp> powerUps;

// Parallax background
struct AmbientDust {
    float x, y, speed, size;
    int layer;                   // 0 = far, 1 = mid, 2 = near
};
std::vector<AmbientDust> dusts;
float gridScroll = 0.0f;

// ---------------- Game Metrics ---------------- //
int score = 0, highScore = 0, lives = 3, level = 1, combo = 0;
const int MAX_LIVES = 5;
float timeRemaining = 30.0f;
float screenShake = 0.0f;
float spawnTimer = 0.0f;         // counted in 60fps-frames
float spawnInterval = 65.0f;
float powerTimer = 0.0f;         // seconds until next power-up
float slowMoTimer = 0.0f;        // seconds of slow-motion left
float dropSpeed = 3.6f;
float animClock = 0.0f;
bool keys[256] = { false };
bool arrowLeft = false, arrowRight = false;
int lastTick = 0;

// Screen flash
float flashAlpha = 0.0f;
Color flashCol = COL_GREEN;

// High score tracking
int oldHighScore = 0;
bool newRecord = false;
bool recordAnnounced = false;

// ---------------- Sound (generated in memory, no .wav files) ---------------- //
bool soundOn = true;
std::vector<char> sndCatch, sndHit, sndPower, sndLevel, sndBoss, sndOver, sndSwitch;

struct ToneStep { float freq, dur; };

std::vector<char> makeWav(const std::vector<ToneStep>& steps, float volume, bool square) {
    const int rate = 22050;
    std::vector<int16_t> pcm;
    for (const auto& st : steps) {
        int n = static_cast<int>(st.dur * rate);
        for (int i = 0; i < n; i++) {
            float t = static_cast<float>(i) / rate;
            float env = 1.0f - static_cast<float>(i) / n;          // fade out each note
            float ph = std::sin(2.0f * PI * st.freq * t);
            float v = square ? (ph >= 0 ? 0.5f : -0.5f) : ph;
            pcm.push_back(static_cast<int16_t>(v * env * volume * 32767.0f));
        }
    }
    uint32_t dataSize = static_cast<uint32_t>(pcm.size() * 2);
    std::vector<char> wav(44 + dataSize);
    auto put32 = [&](size_t off, uint32_t v) { for (int i = 0; i < 4; i++) wav[off + i] = (char)((v >> (8 * i)) & 0xFF); };
    auto put16 = [&](size_t off, uint16_t v) { wav[off] = (char)(v & 0xFF); wav[off + 1] = (char)(v >> 8); };
    std::copy_n("RIFF", 4, wav.begin());
    put32(4, 36 + dataSize);
    std::copy_n("WAVEfmt ", 8, wav.begin() + 8);
    put32(16, 16); put16(20, 1); put16(22, 1);                 // PCM, mono
    put32(24, rate); put32(28, rate * 2); put16(32, 2); put16(34, 16);
    std::copy_n("data", 4, wav.begin() + 36);
    put32(40, dataSize);
    for (size_t i = 0; i < pcm.size(); i++) put16(44 + i * 2, (uint16_t)pcm[i]);
    return wav;
}

void initSounds() {
    sndCatch  = makeWav({ {660, 0.05f}, {990, 0.07f} }, 0.35f, false);
    sndHit    = makeWav({ {140, 0.12f}, {90, 0.15f} }, 0.45f, true);
    sndPower  = makeWav({ {523, 0.06f}, {659, 0.06f}, {784, 0.06f}, {1046, 0.10f} }, 0.35f, false);
    sndLevel  = makeWav({ {392, 0.08f}, {523, 0.08f}, {659, 0.08f}, {784, 0.16f} }, 0.35f, true);
    sndBoss   = makeWav({ {220, 0.06f}, {330, 0.06f}, {440, 0.10f} }, 0.40f, true);
    sndOver   = makeWav({ {392, 0.15f}, {330, 0.15f}, {262, 0.15f}, {196, 0.30f} }, 0.40f, false);
    sndSwitch = makeWav({ {1200, 0.025f} }, 0.18f, false);
}

void playSound(const std::vector<char>& s) {
#ifdef _WIN32
    if (soundOn && !s.empty())
        PlaySoundA(s.data(), NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
#elif defined(__EMSCRIPTEN__)
    if (soundOn && !s.empty())
        webPlayWav(s.data(), static_cast<int>(s.size()));
#else
    (void)s;
#endif
}

// ---------------- High Score Persistence ---------------- //
void loadHighScore() {
#ifdef __EMSCRIPTEN__
    highScore = webLoadHighScore();   // browser: saved in localStorage
    return;
#endif
    std::ifstream inFile("highscore.txt");
    if (inFile.is_open()) {
        inFile >> highScore;
        inFile.close();
    }
}

void saveHighScore() {
#ifdef __EMSCRIPTEN__
    webSaveHighScore(highScore);
    return;
#endif
    std::ofstream outFile("highscore.txt");
    if (outFile.is_open()) {
        outFile << highScore;
        outFile.close();
    }
}

// ---------------- Accurate Text Width & Centering ---------------- //
int getTextWidth(const std::string& str, void* font) {
    int w = 0;
    for (char c : str) {
        w += glutBitmapWidth(font, c);
    }
    return w;
}

void drawTextRaw(float x, float y, const std::string& str, Color c, void* font = GLUT_BITMAP_HELVETICA_18) {
    glColor4f(c.r, c.g, c.b, c.a);
    glRasterPos2f(x, y);
    for (char ch : str) {
        glutBitmapCharacter(font, ch);
    }
}

void drawCenteredText(float cx, float y, const std::string& str, Color c, void* font = GLUT_BITMAP_HELVETICA_18) {
    int w = getTextWidth(str, font);
    drawTextRaw(cx - (w / 2.0f), y, str, c, font);
}

void drawRect(float x1, float y1, float x2, float y2, Color c) {
    glColor4f(c.r, c.g, c.b, c.a);
    glBegin(GL_QUADS);
    glVertex2f(x1, y1); glVertex2f(x2, y1); glVertex2f(x2, y2); glVertex2f(x1, y2);
    glEnd();
}

void drawRectOutline(float x1, float y1, float x2, float y2, Color c, float w) {
    glLineWidth(w);
    glColor4f(c.r, c.g, c.b, c.a);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x1, y1); glVertex2f(x2, y1); glVertex2f(x2, y2); glVertex2f(x1, y2);
    glEnd();
}

void drawModernButton(const Button& btn) {
    float bgAlpha = btn.isHovered ? 0.25f : 0.10f;
    float borderW = btn.isHovered ? 2.5f : 1.8f;

    drawRect(btn.x1, btn.y1, btn.x2, btn.y2, Color(btn.col.r, btn.col.g, btn.col.b, bgAlpha));
    drawRectOutline(btn.x1, btn.y1, btn.x2, btn.y2, Color(btn.col.r, btn.col.g, btn.col.b, 0.90f), borderW);

    float midX = (btn.x1 + btn.x2) / 2.0f;
    float midY = btn.y1 + ((btn.y2 - btn.y1) / 2.0f) - 6.0f;
    drawCenteredText(midX, midY, btn.text, COL_DARK_TEXT, GLUT_BITMAP_HELVETICA_18);
}

// ---------------- 2D Shapes ---------------- //
// Distance from the centre to the shape's edge in direction theta (radians).
// Every shape becomes a polar function r(theta), which lets us MORPH between
// any two shapes by simply interpolating r for each angle.
float shapeRadius(int shape, float theta, float r) {
    int sides; float apothem, firstNormal;
    if (shape == SHAPE_CIRCLE) return r;
    if (shape == SHAPE_TRIANGLE) { sides = 3; apothem = r * 1.15f * 0.5f; firstNormal = 30.0f; }
    else if (shape == SHAPE_SQUARE) { sides = 4; apothem = r * 0.80f; firstNormal = 0.0f; }
    else { sides = 6; apothem = r * 0.866f; firstNormal = 0.0f; }   // hexagon

    float step = 2.0f * PI / sides;
    float a = theta - firstNormal * PI / 180.0f;
    a = std::fmod(a, step);
    if (a < 0) a += step;
    if (a > step / 2.0f) a -= step;                 // angle to the nearest edge normal
    return apothem / std::cos(a);
}

void fillRadii(int shape, float r, float* out) {
    for (int i = 0; i < MORPH_N; i++) out[i] = shapeRadius(shape, i * 2.0f * PI / MORPH_N, r);
}

// Draw a shape from its polar radius table (filled fan + outline)
void drawPolarShape(const float* radii, float x, float y, float angle, float scale, Color col, float outlineAlpha = 0.95f) {
    glPushMatrix();
    glTranslatef(x, y, 0.0f);
    glRotatef(angle, 0.0f, 0.0f, 1.0f);
    glScalef(scale, scale, 1.0f);

    glColor4f(col.r, col.g, col.b, 0.90f * col.a);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(0, 0);
    for (int i = 0; i <= MORPH_N; i++) {
        int j = i % MORPH_N;
        float th = j * 2.0f * PI / MORPH_N;
        glVertex2f(std::cos(th) * radii[j], std::sin(th) * radii[j]);
    }
    glEnd();

    if (outlineAlpha > 0.0f) {
        glLineWidth(2.2f);
        glColor4f(0.15f, 0.18f, 0.25f, outlineAlpha * col.a);
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < MORPH_N; i++) {
            float th = i * 2.0f * PI / MORPH_N;
            glVertex2f(std::cos(th) * radii[i], std::sin(th) * radii[i]);
        }
        glEnd();
    }
    glPopMatrix();
}

void drawPure2DShape(int shape, float x, float y, float r, float angle, Color col, float scale = 1.0f) {
    float radii[MORPH_N];
    fillRadii(shape, r, radii);
    drawPolarShape(radii, x, y, angle, scale, col);
}

float smoothStep(float t) { return t * t * (3.0f - 2.0f * t); }

// Current (possibly mid-morph) player outline
void currentPlayerRadii(float* out) {
    float target[MORPH_N];
    fillRadii(currentShape, playerRadius, target);
    float t = smoothStep(morphT);
    for (int i = 0; i < MORPH_N; i++) out[i] = morphFrom[i] + (target[i] - morphFrom[i]) * t;
}

Color currentPlayerColor() {
    return lerpColor(morphFromCol, shapeColor(currentShape), smoothStep(morphT));
}

void switchShape(int s) {
    if (s == currentShape) return;
    currentPlayerRadii(morphFrom);                  // start from what is on screen right now
    morphFromCol = currentPlayerColor();
    currentShape = s;
    morphT = 0.0f;
    playSound(sndSwitch);
}

void drawCircle(float x, float y, float r, Color c, bool filled, int seg = 40) {
    glColor4f(c.r, c.g, c.b, c.a);
    if (filled) {
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(x, y);
        for (int i = 0; i <= seg; i++) {
            float a = i * 2.0f * PI / seg;
            glVertex2f(x + std::cos(a) * r, y + std::sin(a) * r);
        }
    } else {
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < seg; i++) {
            float a = i * 2.0f * PI / seg;
            glVertex2f(x + std::cos(a) * r, y + std::sin(a) * r);
        }
    }
    glEnd();
}

void drawHeart(float x, float y, float s, Color c) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(s, s, 1);
    drawCircle(-0.5f, 0.25f, 0.55f, c, true, 24);
    drawCircle(0.5f, 0.25f, 0.55f, c, true, 24);
    glColor4f(c.r, c.g, c.b, c.a);
    glBegin(GL_TRIANGLES);
    glVertex2f(-1.02f, 0.05f); glVertex2f(1.02f, 0.05f); glVertex2f(0.0f, -1.1f);
    glEnd();
    glPopMatrix();
}

void drawStar(float x, float y, float r, float rot, Color c) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glRotatef(rot, 0, 0, 1);
    glColor4f(c.r, c.g, c.b, c.a);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(0, 0);
    for (int i = 0; i <= 10; i++) {
        float a = (90.0f + i * 36.0f) * PI / 180.0f;
        float rr = (i % 2 == 0) ? r : r * 0.45f;
        glVertex2f(std::cos(a) * rr, std::sin(a) * rr);
    }
    glEnd();
    glPopMatrix();
}

void drawShapeCard(float cx, float cy, int shape, const std::string& keyStr, const std::string& nameStr, Color col) {
    float w = 180.0f, h = 130.0f;
    float x1 = cx - w/2.0f, y1 = cy - h/2.0f;
    float x2 = cx + w/2.0f, y2 = cy + h/2.0f;

    drawRect(x1, y1, x2, y2, Color(col.r, col.g, col.b, 0.08f));
    drawRectOutline(x1, y1, x2, y2, Color(col.r, col.g, col.b, 0.65f), 1.8f);

    float rot = (shape == SHAPE_CIRCLE) ? 0.0f : animClock * 45.0f;
    drawPure2DShape(shape, cx, cy + 22.0f, 22.0f, rot, col);

    float badgeW = 32.0f, badgeH = 18.0f;
    float bx1 = cx - badgeW/2.0f, by1 = cy - 25.0f;
    float bx2 = cx + badgeW/2.0f, by2 = by1 + badgeH;

    drawRect(bx1, by1, bx2, by2, Color(0.92f, 0.94f, 0.97f, 1.0f));
    drawRectOutline(bx1, by1, bx2, by2, Color(0.20f, 0.25f, 0.35f, 0.70f), 1.4f);

    drawCenteredText(cx, by1 + 4.0f, keyStr, COL_DARK_TEXT, GLUT_BITMAP_HELVETICA_12);
    drawCenteredText(cx, cy - 48.0f, nameStr, col, GLUT_BITMAP_HELVETICA_12);
}

void triggerSparks(float x, float y, Color col, int count = 25) {
    for (int i = 0; i < count; i++) {
        float angle = (rand() % 360) * PI / 180.0f;
        float spd = ((rand() % 65) + 20) / 10.0f;
        Spark s;
        s.x = x; s.y = y;
        s.vx = std::cos(angle) * spd;
        s.vy = std::sin(angle) * spd;
        s.size = (rand() % 3) + 2.0f;
        s.life = 1.0f;
        s.col = col;
        sparks.push_back(s);
    }
}

void addNotice(float x, float y, const std::string& txt, Color col) {
    notices.push_back({ x, y, txt, col, 1.0f });
}

void addPop(float x, float y, int shape, float rot, float size, Color col) {
    pops.push_back({ x, y, rot, size, 0.0f, shape, col });
}

void flash(Color c, float a) {
    flashCol = c;
    flashAlpha = std::max(flashAlpha, a);
}

void clearWorld() {
    enemies.clear(); powerUps.clear(); sparks.clear(); notices.clear(); pops.clear(); trail.clear();
    slowMoTimer = 0.0f;
    flashAlpha = 0.0f;
}

void resetSession() {
    score = 0;
    lives = 3;
    level = 1;
    combo = 0;
    timeRemaining = 30.0f;
    playerX = windowWidth / 2.0f;
    currentShape = SHAPE_TRIANGLE;
    fillRadii(currentShape, playerRadius, morphFrom);
    morphFromCol = COL_TRIANGLE;
    morphT = 1.0f;
    playerPop = 1.0f;
    dropSpeed = 3.6f;
    spawnInterval = 65.0f;
    spawnTimer = 0.0f;
    powerTimer = 8.0f + rand() % 5;
    oldHighScore = highScore;
    newRecord = false;
    recordAnnounced = false;
    clearWorld();
    currentState = STATE_PLAYING;
}

void goToMenu() {
    clearWorld();
    currentState = STATE_MENU;
}

// Exit button / Esc. A web page cannot close itself, so the browser
// version goes back to the main menu instead.
void quitGame() {
#ifdef __EMSCRIPTEN__
    if (currentState != STATE_MENU) goToMenu();
#else
    exit(0);
#endif
}

void endGame() {
    currentState = STATE_GAME_OVER;
    newRecord = score > oldHighScore;
    if (score > highScore) {
        highScore = score;
        saveHighScore();
    }
    playSound(sndOver);
}

// ---------------- Background: gradient + parallax ---------------- //
void renderBackground() {
    // Vertical gradient (colour is interpolated between the vertices)
    float tint = 0.03f * std::sin(animClock * 0.5f);
    glBegin(GL_QUADS);
    glColor4f(0.99f, 0.99f, 1.0f, 1.0f);
    glVertex2f(0, 0);
    glVertex2f((float)windowWidth, 0);
    glColor4f(0.86f + tint, 0.91f, 0.98f - tint, 1.0f);
    glVertex2f((float)windowWidth, (float)windowHeight);
    glVertex2f(0, (float)windowHeight);
    glEnd();

    // Far layer: slowly scrolling grid
    glLineWidth(1.0f);
    glColor4f(0.80f, 0.85f, 0.93f, 0.55f);
    glBegin(GL_LINES);
    for (int x = 60; x < windowWidth; x += 110) {
        glVertex2f((float)x, 0);
        glVertex2f((float)x, (float)windowHeight);
    }
    float off = std::fmod(gridScroll, 110.0f);
    for (float y = (float)windowHeight - off; y > -110.0f; y -= 110.0f) {
        glVertex2f(0, y);
        glVertex2f((float)windowWidth, y);
    }
    glEnd();

    // Dust: 3 parallax layers (near = bigger, faster, more opaque)
    for (int layer = 0; layer < 3; layer++) {
        glPointSize(1.5f + layer * 1.5f);           // glPointSize must be OUTSIDE glBegin/glEnd
        glBegin(GL_POINTS);
        glColor4f(0.55f, 0.62f, 0.78f, 0.25f + layer * 0.2f);
        for (const auto& d : dusts) {
            if (d.layer == layer) glVertex2f(d.x, d.y);
        }
        glEnd();
    }
}

// ---------------- Display Routine ---------------- //
void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();

    float centerX = windowWidth / 2.0f;
    float centerY = windowHeight / 2.0f;

    // Dynamically position centered buttons
    btnStart.x1 = centerX - 150.0f; btnStart.x2 = centerX + 150.0f; btnStart.y1 = 215.0f; btnStart.y2 = 265.0f;
    btnExit.x1  = centerX - 150.0f; btnExit.x2  = centerX + 150.0f; btnExit.y1  = 60.0f;  btnExit.y2  = 110.0f;
    btnMenuRet.x1  = centerX - 150.0f; btnMenuRet.x2  = centerX + 150.0f; btnMenuRet.y1  = 160.0f; btnMenuRet.y2  = 210.0f;
    btnExitOver.x1 = centerX - 150.0f; btnExitOver.x2 = centerX + 150.0f; btnExitOver.y1 = 85.0f;  btnExitOver.y2 = 135.0f;
    Button* pauseBtns[4] = { &btnResume, &btnRestart, &btnPauseMenu, &btnPauseExit };
    for (int i = 0; i < 4; i++) {
        pauseBtns[i]->x1 = centerX - 140.0f;
        pauseBtns[i]->x2 = centerX + 140.0f;
        pauseBtns[i]->y1 = centerY + 40.0f - i * 60.0f;
        pauseBtns[i]->y2 = pauseBtns[i]->y1 + 45.0f;
    }

    renderBackground();

    glPushMatrix();
    if (screenShake > 0.1f) {
        float ox = ((rand() % 100) - 50) / 50.0f * screenShake;
        float oy = ((rand() % 100) - 50) / 50.0f * screenShake;
        glTranslatef(ox, oy, 0.0f);
    }

    if (currentState == STATE_MENU) {
        // 1. Top Header Box
        drawRect(centerX - 250.0f, 535.0f, centerX + 250.0f, 615.0f, Color(0.95f, 0.98f, 1.0f, 0.90f));
        drawRectOutline(centerX - 250.0f, 535.0f, centerX + 250.0f, 615.0f, Color(0.0f, 0.65f, 0.85f, 0.85f), 2.0f);

        drawCenteredText(centerX, 580.0f, "ABRAKA DABRA: 2D NINJA", COL_TRIANGLE, GLUT_BITMAP_TIMES_ROMAN_24);
        drawCenteredText(centerX, 550.0f, "Geometric Cyber Arcade", COL_MUTED_TEXT, GLUT_BITMAP_HELVETICA_12);

        // 2. Shape Cards
        drawShapeCard(centerX - 215.0f, 435.0f, SHAPE_TRIANGLE, "1", "CYAN TRIANGLE", COL_TRIANGLE);
        drawShapeCard(centerX,          435.0f, SHAPE_SQUARE,   "2", "PINK SQUARE",   COL_SQUARE);
        drawShapeCard(centerX + 215.0f, 435.0f, SHAPE_CIRCLE,   "3", "GOLD CIRCLE",   COL_CIRCLE);

        // 3. Controls Badge
        drawRect(centerX - 190.0f, 300.0f, centerX + 190.0f, 350.0f, Color(0.92f, 0.94f, 0.98f, 0.95f));
        drawRectOutline(centerX - 190.0f, 300.0f, centerX + 190.0f, 350.0f, Color(0.65f, 0.72f, 0.82f, 0.80f), 1.4f);
        drawCenteredText(centerX, 332.0f, "MOVE: [A/D] or [ARROWS]    SHAPE: [1/2/3]", COL_DARK_TEXT, GLUT_BITMAP_HELVETICA_12);
        drawCenteredText(centerX, 312.0f, std::string("[P] PAUSE    [M] SOUND ") + (soundOn ? "ON" : "OFF"), COL_MUTED_TEXT, GLUT_BITMAP_HELVETICA_12);

        // 4. Action Buttons
        drawModernButton(btnStart);
        drawCenteredText(centerX, 190.0f, "Heart = +1 Life    Star = Slow Motion    Hexagon Boss = 2 hits", COL_GREEN, GLUT_BITMAP_HELVETICA_12);
        drawCenteredText(centerX, 145.0f, "RECORD: " + std::to_string(highScore) + " PTS", COL_CIRCLE, GLUT_BITMAP_HELVETICA_18);
        drawModernButton(btnExit);
    }
    else if (currentState == STATE_PLAYING || currentState == STATE_PAUSED) {
        // Slow-motion tint
        if (slowMoTimer > 0.0f) {
            drawRect(0, 0, (float)windowWidth, (float)windowHeight, Color(COL_SLOW.r, COL_SLOW.g, COL_SLOW.b, 0.07f));
        }

        float radii[MORPH_N];
        currentPlayerRadii(radii);
        Color pCol = currentPlayerColor();

        // Motion trail (older = smaller and more transparent)
        for (int i = (int)trail.size() - 1; i >= 1; i--) {
            float k = 1.0f - static_cast<float>(i) / TRAIL_LEN;
            Color tc = pCol; tc.a = 0.30f * k;
            drawPolarShape(radii, trail[i].x, trail[i].y, trail[i].rot, 0.55f + 0.45f * k, tc, 0.0f);
        }

        drawPolarShape(radii, playerX, playerY, playerRotation, playerPop, pCol);

        // Enemies
        for (const auto& e : enemies) {
            if (!e.active) continue;
            if (e.boss) {
                float pulse = 1.0f + 0.06f * std::sin(animClock * 8.0f);
                drawCircle(e.x, e.y, e.size * 1.35f * pulse, Color(COL_BOSS.r, COL_BOSS.g, COL_BOSS.b, 0.15f), true);
                glLineWidth(2.0f);
                drawCircle(e.x, e.y, e.size * 1.35f * pulse, Color(COL_BOSS.r, COL_BOSS.g, COL_BOSS.b, 0.6f), false);
                drawPure2DShape(SHAPE_HEXAGON, e.x, e.y, e.size, e.rot, COL_BOSS);
                int needShape = e.need[2 - e.hp];
                drawPure2DShape(needShape, e.x, e.y, e.size * 0.45f, -e.rot, shapeColor(needShape));
                drawCenteredText(e.x, e.y + e.size + 14.0f, "BOSS x" + std::to_string(e.hp), COL_BOSS, GLUT_BITMAP_HELVETICA_12);
            } else {
                drawPure2DShape(e.shape, e.x, e.y, e.size, e.rot, shapeColor(e.shape));
            }
        }

        // Power-ups
        for (const auto& p : powerUps) {
            if (!p.active) continue;
            float s = 1.0f + 0.12f * std::sin(animClock * 10.0f + p.phase);
            Color pc = (p.type == POWER_HEART) ? COL_HEART : COL_SLOW;
            drawCircle(p.x, p.y, 22.0f * s, Color(1.0f, 1.0f, 1.0f, 0.75f), true);
            glLineWidth(1.5f);
            drawCircle(p.x, p.y, 22.0f * s, Color(pc.r, pc.g, pc.b, 0.8f), false);
            if (p.type == POWER_HEART) drawHeart(p.x, p.y + 2.0f, 13.0f * s, pc);
            else                       drawStar(p.x, p.y, 17.0f * s, animClock * 60.0f, pc);
        }

        // Capture pops: expanding ring + growing, fading ghost shape
        for (const auto& p : pops) {
            float a = 1.0f - p.t;
            glLineWidth(3.0f * a + 0.5f);
            drawCircle(p.x, p.y, p.size * (1.0f + p.t * 2.2f), Color(p.col.r, p.col.g, p.col.b, a), false);
            Color gc = p.col; gc.a = a * 0.8f;
            float radii2[MORPH_N];
            fillRadii(p.shape, p.size, radii2);
            drawPolarShape(radii2, p.x, p.y, p.rot, 1.0f + p.t * 0.8f, gc, a);
        }

        // Sparks
        glBegin(GL_QUADS);
        for (const auto& s : sparks) {
            glColor4f(s.col.r, s.col.g, s.col.b, s.life);
            glVertex2f(s.x - s.size, s.y - s.size);
            glVertex2f(s.x + s.size, s.y - s.size);
            glVertex2f(s.x + s.size, s.y + s.size);
            glVertex2f(s.x - s.size, s.y + s.size);
        }
        glEnd();

        for (const auto& n : notices) {
            Color c = n.col;
            c.a = std::max(0.0f, n.alpha);
            drawCenteredText(n.x, n.y, n.text, c, GLUT_BITMAP_HELVETICA_18);
        }

        // Top Modern HUD
        drawRect(0, windowHeight - 60.0f, (float)windowWidth, (float)windowHeight, Color(0.92f, 0.94f, 0.98f, 0.95f));
        glLineWidth(2.0f);
        glColor4f(0.75f, 0.80f, 0.90f, 1.0f);
        glBegin(GL_LINES);
        glVertex2f(0, windowHeight - 60.0f);
        glVertex2f((float)windowWidth, windowHeight - 60.0f);
        glEnd();

        drawTextRaw(30, windowHeight - 34.0f, "SCORE: " + std::to_string(score), COL_DARK_TEXT);
        drawTextRaw(30, windowHeight - 52.0f, "BEST: " + std::to_string(std::max(highScore, score)), COL_MUTED_TEXT, GLUT_BITMAP_HELVETICA_12);
        drawTextRaw(180, windowHeight - 38.0f, "STAGE " + std::to_string(level), COL_GREEN);

        int secs = static_cast<int>(std::ceil(timeRemaining));
        Color timerCol = (timeRemaining > 8.0f) ? Color(0.85f, 0.55f, 0.0f) : Color(0.85f, 0.15f, 0.20f);
        drawCenteredText(centerX, windowHeight - 38.0f, "TIME: " + std::to_string(secs) + "s", timerCol);

        float barWidth = 140.0f;
        float progress = std::max(0.0f, std::min(1.0f, timeRemaining / 30.0f));
        drawRect(centerX - 70, windowHeight - 52.0f, centerX - 70 + barWidth, windowHeight - 47.0f, Color(0.82f, 0.85f, 0.90f, 0.90f));
        drawRect(centerX - 70, windowHeight - 52.0f, centerX - 70 + barWidth * progress, windowHeight - 47.0f, Color(timerCol.r, timerCol.g, timerCol.b, 0.95f));

        // Lives as heart icons
        drawTextRaw(windowWidth - 190.0f, windowHeight - 38.0f, "HP", COL_HEART);
        for (int i = 0; i < MAX_LIVES; i++) {
            Color hc = (i < lives) ? COL_HEART : Color(0.75f, 0.78f, 0.85f, 0.6f);
            drawHeart(windowWidth - 145.0f + i * 26.0f, windowHeight - 31.0f, 8.0f, hc);
        }

        if (slowMoTimer > 0.0f) {
            drawCenteredText(centerX, windowHeight - 85.0f, "SLOW MOTION " + std::to_string((int)std::ceil(slowMoTimer)) + "s", COL_SLOW);
        }

        if (combo > 1) {
            drawCenteredText(playerX, playerY + 45, "x" + std::to_string(combo) + " COMBO", COL_CIRCLE);
        }

        if (currentState == STATE_PAUSED) {
            drawRect(0, 0, (float)windowWidth, (float)windowHeight, Color(0.10f, 0.12f, 0.18f, 0.45f));
            drawRect(centerX - 180.0f, centerY - 165.0f, centerX + 180.0f, centerY + 165.0f, Color(0.96f, 0.97f, 1.0f, 0.97f));
            drawRectOutline(centerX - 180.0f, centerY - 165.0f, centerX + 180.0f, centerY + 165.0f, Color(0.88f, 0.60f, 0.05f, 0.9f), 2.0f);
            drawCenteredText(centerX, centerY + 120.0f, "PAUSED", COL_CIRCLE, GLUT_BITMAP_TIMES_ROMAN_24);
            drawModernButton(btnResume);
            drawModernButton(btnRestart);
            drawModernButton(btnPauseMenu);
            drawModernButton(btnPauseExit);
        }
    }
    else if (currentState == STATE_GAME_OVER) {
        float cardW = 460.0f, cardH = 240.0f;
        float cardX1 = centerX - cardW/2.0f;
        float cardX2 = centerX + cardW/2.0f;
        float cardY1 = 230.0f;
        float cardY2 = cardY1 + cardH;

        drawRect(cardX1, cardY1, cardX2, cardY2, Color(0.95f, 0.97f, 1.0f, 0.95f));
        drawRectOutline(cardX1, cardY1, cardX2, cardY2, newRecord ? Color(0.10f, 0.65f, 0.35f, 0.9f) : Color(0.85f, 0.25f, 0.30f, 0.85f), 2.0f);

        drawCenteredText(centerX, cardY2 - 40.0f, "GAME OVER", COL_RED, GLUT_BITMAP_TIMES_ROMAN_24);
        drawCenteredText(centerX, cardY2 - 68.0f, "Mission Summary  -  Stage " + std::to_string(level), COL_MUTED_TEXT, GLUT_BITMAP_HELVETICA_12);

        glLineWidth(1.0f);
        glColor4f(0.80f, 0.85f, 0.90f, 1.0f);
        glBegin(GL_LINES);
        glVertex2f(cardX1 + 35.0f, cardY2 - 85.0f);
        glVertex2f(cardX2 - 35.0f, cardY2 - 85.0f);
        glEnd();

        drawCenteredText(centerX, cardY2 - 125.0f, "FINAL SCORE: " + std::to_string(score) + " PTS", COL_DARK_TEXT, GLUT_BITMAP_HELVETICA_18);

        if (newRecord) {
            float pulse = 0.6f + 0.4f * std::sin(animClock * 8.0f);
            drawCenteredText(centerX, cardY2 - 168.0f, "* NEW HIGH SCORE! *", Color(0.10f, 0.65f, 0.35f, pulse), GLUT_BITMAP_TIMES_ROMAN_24);
            drawStar(centerX - 150.0f, cardY2 - 160.0f, 12.0f, animClock * 90.0f, COL_CIRCLE);
            drawStar(centerX + 150.0f, cardY2 - 160.0f, 12.0f, -animClock * 90.0f, COL_CIRCLE);
        } else {
            drawCenteredText(centerX, cardY2 - 165.0f, "BEST RECORD: " + std::to_string(highScore) + " PTS", COL_CIRCLE, GLUT_BITMAP_HELVETICA_18);
        }

        drawCenteredText(centerX, cardY1 + 20.0f, "Press [ENTER] to return to menu", COL_MUTED_TEXT, GLUT_BITMAP_HELVETICA_12);

        drawModernButton(btnMenuRet);
        drawModernButton(btnExitOver);
    }
    glPopMatrix();

    // Full-screen flash (level up = green, hit = red, boss = purple)
    if (flashAlpha > 0.01f) {
        drawRect(0, 0, (float)windowWidth, (float)windowHeight, Color(flashCol.r, flashCol.g, flashCol.b, flashAlpha));
    }

    glutSwapBuffers();
}

// ---------------- Reshape Handler for Dynamic Scaling ---------------- //
void reshape(int w, int h) {
    if (h == 0) h = 1;
    windowWidth = w;
    windowHeight = h;

    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, w, 0, h);
    glMatrixMode(GL_MODELVIEW);
}

// ---------------- Game Logic ---------------- //
void spawnEnemy() {
    Enemy e;
    e.x = 40.0f + static_cast<float>(rand() % std::max(1, windowWidth - 80));
    e.y = windowHeight + 30.0f;
    e.rot = 0.0f;
    e.rotSpeed = ((rand() % 100) - 50) / 14.0f;
    e.active = true;
    e.boss = false;
    e.hp = 1;
    e.need[0] = e.need[1] = 0;

    bool bossAlive = false;
    for (const auto& o : enemies) if (o.active && o.boss) bossAlive = true;

    if (level >= 2 && !bossAlive && rand() % 7 == 0) {
        e.boss = true;
        e.hp = 2;
        e.size = 34.0f;
        e.speed = dropSpeed * 0.55f;
        e.shape = SHAPE_HEXAGON;
        e.need[0] = rand() % SHAPE_COUNT;
        e.need[1] = (e.need[0] + 1 + rand() % 2) % SHAPE_COUNT;   // always a different shape
        e.x = std::max(60.0f, std::min(windowWidth - 60.0f, e.x));
    } else {
        e.size = 22.0f;
        e.speed = dropSpeed + (rand() % 140) / 100.0f;
        e.shape = rand() % SHAPE_COUNT;
    }
    enemies.push_back(e);
}

void spawnPowerUp() {
    PowerUp p;
    p.x = 50.0f + static_cast<float>(rand() % std::max(1, windowWidth - 100));
    p.y = windowHeight + 30.0f;
    p.speed = 2.6f;
    p.phase = (rand() % 628) / 100.0f;
    // Hearts are more likely when the player is low on lives
    p.type = (lives < 3) ? (rand() % 3 ? POWER_HEART : POWER_SLOW) : (rand() % 3 ? POWER_SLOW : POWER_HEART);
    p.active = true;
    powerUps.push_back(p);
}

void takeHit(float x, float y) {
    lives--;
    combo = 0;
    screenShake = 15.0f;
    timeRemaining = std::max(0.0f, timeRemaining - 5.0f);
    triggerSparks(x, y, COL_RED, 35);
    addNotice(playerX, playerY + 30, "HIT! (-5s)", COL_RED);
    flash(COL_RED, 0.25f);
    playSound(sndHit);
}

void checkLevelUp() {
    int targetLvl = (score / 120) + 1;
    if (targetLvl > level) {
        level = targetLvl;
        dropSpeed += 0.35f;
        spawnInterval = std::max(20.0f, spawnInterval - 5.0f);
        addNotice(windowWidth / 2.0f, windowHeight / 2.0f, "LEVEL UP!", COL_GREEN);
        flash(COL_GREEN, 0.30f);
        playSound(sndLevel);
    }
    if (!recordAnnounced && oldHighScore > 0 && score > oldHighScore) {
        recordAnnounced = true;
        addNotice(windowWidth / 2.0f, windowHeight / 2.0f - 40.0f, "NEW HIGH SCORE!", COL_CIRCLE);
    }
}

void update(int val) {
    // ---- Real delta time: the game runs at the same speed on every PC ----
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - lastTick) / 1000.0f;
    lastTick = now;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.05f) dt = 0.05f;              // avoid huge jumps (window drag etc.)
    float k = dt * 60.0f;                     // 1.0 at 60 FPS

    animClock += 0.02f * k;

    // Visual decays
    screenShake *= std::pow(0.88f, k);
    flashAlpha  *= std::pow(0.90f, k);
    if (flashAlpha < 0.01f) flashAlpha = 0.0f;

    if (currentState != STATE_PAUSED) {
        for (auto& d : dusts) {
            d.y -= d.speed * k;
            if (d.y < 0) {
                d.y = (float)windowHeight;
                d.x = static_cast<float>(rand() % std::max(1, windowWidth));
            }
        }
        gridScroll += 0.3f * k;

        for (auto& s : sparks) {
            s.x += s.vx * k; s.y += s.vy * k;
            s.life -= 0.035f * k;
        }
        sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark& s) { return s.life <= 0.0f; }), sparks.end());

        for (auto& n : notices) {
            n.y += 1.2f * k;
            n.alpha -= 0.025f * k;
        }
        notices.erase(std::remove_if(notices.begin(), notices.end(), [](const Notice& n) { return n.alpha <= 0.0f; }), notices.end());

        for (auto& p : pops) p.t += dt * 2.5f;
        pops.erase(std::remove_if(pops.begin(), pops.end(), [](const Pop& p) { return p.t >= 1.0f; }), pops.end());
    }

    if (currentState == STATE_PLAYING) {
        float worldK = (slowMoTimer > 0.0f) ? k * 0.4f : k;     // slow-motion slows only the falling objects
        if (slowMoTimer > 0.0f) slowMoTimer = std::max(0.0f, slowMoTimer - dt);

        timeRemaining -= dt;
        if (timeRemaining <= 0.0f) {
            timeRemaining = 0.0f;
            endGame();
        }

        // Morph + pop animation
        morphT = std::min(1.0f, morphT + dt / 0.18f);
        playerPop += (1.0f - playerPop) * std::min(1.0f, 0.2f * k);

        playerRotation += 4.0f * k;
        if (playerRotation >= 360.0f) playerRotation -= 360.0f;

        float moveSpeed = 8.0f * k;
        if (keys['a'] || keys['A'] || arrowLeft) {
            playerX = std::max(playerRadius + 15.0f, playerX - moveSpeed);
        }
        if (keys['d'] || keys['D'] || arrowRight) {
            playerX = std::min(windowWidth - playerRadius - 15.0f, playerX + moveSpeed);
        }

        // Trail (newest first)
        trail.insert(trail.begin(), { playerX, playerY, playerRotation });
        if (trail.size() > TRAIL_LEN) trail.pop_back();

        // Spawning
        spawnTimer += worldK;
        if (spawnTimer >= spawnInterval) {
            spawnEnemy();
            spawnTimer = 0.0f;
        }
        powerTimer -= dt;
        if (powerTimer <= 0.0f) {
            spawnPowerUp();
            powerTimer = 9.0f + rand() % 6;
        }

        // Enemies
        for (auto& e : enemies) {
            if (!e.active || currentState != STATE_PLAYING) continue;

            e.y -= e.speed * worldK;
            e.rot += e.rotSpeed * worldK;

            float dx = e.x - playerX;
            float dy = e.y - playerY;
            float dist = std::sqrt(dx * dx + dy * dy);

            if (dist < (playerRadius + e.size)) {
                if (e.boss) {
                    int needShape = e.need[2 - e.hp];
                    if (currentShape == needShape) {
                        e.hp--;
                        combo++;
                        triggerSparks(e.x, e.y, shapeColor(needShape), 30);
                        addPop(e.x, e.y, SHAPE_HEXAGON, e.rot, e.size, COL_BOSS);
                        playerPop = 1.35f;
                        if (e.hp <= 0) {
                            int pts = 50 * level;
                            score += pts;
                            timeRemaining = std::min(30.0f, timeRemaining + 5.0f);
                            triggerSparks(e.x, e.y, COL_BOSS, 60);
                            addNotice(e.x, e.y + 20, "BOSS DOWN! +" + std::to_string(pts) + " (+5s)", COL_BOSS);
                            flash(COL_BOSS, 0.25f);
                            screenShake = 8.0f;
                            e.active = false;
                            playSound(sndLevel);
                        } else {
                            e.y += 150.0f;                      // knock the boss back up
                            addNotice(e.x, e.y, "HIT! Switch shape!", COL_BOSS);
                            playSound(sndBoss);
                        }
                    } else {
                        takeHit(e.x, e.y);
                        e.active = false;
                    }
                } else {
                    if (e.shape == currentShape) {
                        combo++;
                        int pts = 10 * combo;
                        score += pts;
                        timeRemaining = std::min(30.0f, timeRemaining + 2.0f);

                        Color sc = shapeColor(e.shape);
                        triggerSparks(e.x, e.y, sc, 25);
                        addPop(e.x, e.y, e.shape, e.rot, e.size, sc);
                        addNotice(e.x, e.y + 15, "+" + std::to_string(pts) + " (+2s)", sc);
                        playerPop = 1.25f;
                        playSound(sndCatch);
                    } else {
                        takeHit(e.x, e.y);
                    }
                    e.active = false;
                }
                checkLevelUp();
            }

            if (e.active && e.y < -40.0f) {
                e.active = false;
                combo = 0;
            }
        }
        enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return !e.active; }), enemies.end());

        // Power-ups
        for (auto& p : powerUps) {
            if (!p.active) continue;
            p.y -= p.speed * worldK;
            p.x += std::sin(animClock * 3.0f + p.phase) * 0.8f * worldK;   // gentle sway
            float dx = p.x - playerX, dy = p.y - playerY;
            if (std::sqrt(dx * dx + dy * dy) < playerRadius + 20.0f) {
                p.active = false;
                Color pc = (p.type == POWER_HEART) ? COL_HEART : COL_SLOW;
                if (p.type == POWER_HEART) {
                    if (lives < MAX_LIVES) {
                        lives++;
                        addNotice(p.x, p.y + 20, "+1 LIFE", pc);
                    } else {
                        score += 25;
                        addNotice(p.x, p.y + 20, "+25 (FULL HP)", pc);
                        checkLevelUp();
                    }
                } else {
                    slowMoTimer = 3.0f;
                    addNotice(p.x, p.y + 20, "SLOW MOTION!", pc);
                    flash(pc, 0.20f);
                }
                triggerSparks(p.x, p.y, pc, 30);
                addPop(p.x, p.y, SHAPE_CIRCLE, 0.0f, 20.0f, pc);
                playerPop = 1.3f;
                playSound(sndPower);
            }
            if (p.y < -40.0f) p.active = false;
        }
        powerUps.erase(std::remove_if(powerUps.begin(), powerUps.end(), [](const PowerUp& p) { return !p.active; }), powerUps.end());

        if (lives <= 0 && currentState == STATE_PLAYING) {
            endGame();
        }
    }

    glutPostRedisplay();
    glutTimerFunc(16, update, 0);
}

// ---------------- Input Handlers ---------------- //
void handleKeyDown(unsigned char key, int x, int y) {
    keys[key] = true;
    if (key == 27) quitGame();

    if (key == 'm' || key == 'M') {
        soundOn = !soundOn;
#ifdef _WIN32
        if (!soundOn) PlaySoundA(NULL, NULL, 0);
#elif defined(__EMSCRIPTEN__)
        if (!soundOn) webStopSound();
#endif
        if (currentState == STATE_PLAYING)
            addNotice(windowWidth / 2.0f, windowHeight / 2.0f, soundOn ? "SOUND ON" : "SOUND OFF", COL_MUTED_TEXT);
        return;
    }

    if (currentState == STATE_MENU && key == 13) {
        resetSession();
    }
    else if (currentState == STATE_PLAYING) {
        if (key == '1') switchShape(SHAPE_TRIANGLE);
        if (key == '2') switchShape(SHAPE_SQUARE);
        if (key == '3') switchShape(SHAPE_CIRCLE);
        if (key == 'p' || key == 'P') currentState = STATE_PAUSED;
    }
    else if (currentState == STATE_PAUSED) {
        if (key == 'p' || key == 'P' || key == 13) currentState = STATE_PLAYING;
        else if (key == 'r' || key == 'R') resetSession();
        else if (key == 'q' || key == 'Q') goToMenu();
    }
    else if (currentState == STATE_GAME_OVER) {
        if (key == 13 || key == 'r' || key == 'R') {
            goToMenu();
        }
    }
}

void handleKeyUp(unsigned char key, int x, int y) {
    keys[key] = false;
}

void handleSpecialDown(int key, int x, int y) {
    if (key == GLUT_KEY_LEFT)  arrowLeft = true;
    if (key == GLUT_KEY_RIGHT) arrowRight = true;
}

void handleSpecialUp(int key, int x, int y) {
    if (key == GLUT_KEY_LEFT)  arrowLeft = false;
    if (key == GLUT_KEY_RIGHT) arrowRight = false;
}

void handlePassiveMotion(int x, int y) {
    float glX = static_cast<float>(x);
    float glY = static_cast<float>(windowHeight - y);

    if (currentState == STATE_MENU) {
        btnStart.isHovered = isInside(btnStart, glX, glY);
        btnExit.isHovered  = isInside(btnExit, glX, glY);
    }
    else if (currentState == STATE_GAME_OVER) {
        btnMenuRet.isHovered  = isInside(btnMenuRet, glX, glY);
        btnExitOver.isHovered = isInside(btnExitOver, glX, glY);
    }
    else if (currentState == STATE_PAUSED) {
        btnResume.isHovered    = isInside(btnResume, glX, glY);
        btnRestart.isHovered   = isInside(btnRestart, glX, glY);
        btnPauseMenu.isHovered = isInside(btnPauseMenu, glX, glY);
        btnPauseExit.isHovered = isInside(btnPauseExit, glX, glY);
    }
}

void handleMouse(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
        float glY = static_cast<float>(windowHeight - y);
        float glX = static_cast<float>(x);

        if (currentState == STATE_MENU) {
            if (isInside(btnStart, glX, glY)) resetSession();
            else if (isInside(btnExit, glX, glY)) quitGame();
        }
        else if (currentState == STATE_GAME_OVER) {
            if (isInside(btnMenuRet, glX, glY)) goToMenu();
            else if (isInside(btnExitOver, glX, glY)) quitGame();
        }
        else if (currentState == STATE_PAUSED) {
            if (isInside(btnResume, glX, glY)) currentState = STATE_PLAYING;
            else if (isInside(btnRestart, glX, glY)) resetSession();
            else if (isInside(btnPauseMenu, glX, glY)) goToMenu();
            else if (isInside(btnPauseExit, glX, glY)) quitGame();
        }
    }
}

// ---------------- Init ---------------- //
void initGL() {
    glClearColor(0.97f, 0.98f, 0.99f, 1.0f);
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_POINT_SMOOTH);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, windowWidth, 0, windowHeight);
    glMatrixMode(GL_MODELVIEW);

    srand(static_cast<unsigned>(time(nullptr)));
    loadHighScore();
    initSounds();
    fillRadii(currentShape, playerRadius, morphFrom);

    for (int i = 0; i < 60; i++) {
        int layer = i % 3;
        dusts.push_back({
            static_cast<float>(rand() % windowWidth),
            static_cast<float>(rand() % windowHeight),
            0.4f + layer * 0.9f + (rand() % 10) / 20.0f,
            1.5f + layer * 1.5f,
            layer
        });
    }
    lastTick = glutGet(GLUT_ELAPSED_TIME);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(windowWidth, windowHeight);
    glutInitWindowPosition(200, 70);
    glutCreateWindow("Abraka Dabra: 2D Geometric Ninja");

    initGL();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(handleKeyDown);
    glutKeyboardUpFunc(handleKeyUp);
    glutSpecialFunc(handleSpecialDown);
    glutSpecialUpFunc(handleSpecialUp);
    glutPassiveMotionFunc(handlePassiveMotion);
    glutMouseFunc(handleMouse);
    glutTimerFunc(16, update, 0);

    glutMainLoop();
    return 0;
}
