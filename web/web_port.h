// =====================================================================
//  web_port.h  -  only used by the WEB build (Emscripten).
//  The desktop build never includes this file.
//
//  Emscripten's GLUT has no bitmap fonts and no glRasterPos, so this file
//  adds them back, using the original freeglut font data. Text therefore
//  looks the same in the browser as in the Windows .exe.
//  It also provides sound (Web Audio) and a high score that is saved in
//  the browser's localStorage instead of highscore.txt.
// =====================================================================
#pragma once
#include <emscripten.h>
#include <GL/gl.h>
#include <GL/glut.h>

#include "fg_font_data.inc"

#include <vector>
#include <cmath>

// ---------------------------------------------------------------------
//  Immediate-mode helper
//  Emscripten's glBegin/glEnd emulation only works when glColor is given
//  for EVERY vertex, and WebGL ignores glLineWidth > 1. The game sets one
//  colour for many vertices and uses thick outlines, so the calls are
//  collected here and replayed in a way WebGL understands:
//   - every vertex gets the current colour
//   - thick lines are drawn as thin rectangles (two triangles)
// ---------------------------------------------------------------------
struct WebVtx { float x, y, r, g, b, a; };
static std::vector<WebVtx> webVerts;
static GLenum webMode = 0;
static bool   webInBegin = false;
static float  webCol[4] = { 1, 1, 1, 1 };
static float  webLineW = 1.0f;

static void webColor4f(float r, float g, float b, float a) {
    webCol[0] = r; webCol[1] = g; webCol[2] = b; webCol[3] = a;
    if (!webInBegin) glColor4f(r, g, b, a);
}

static void webBegin(GLenum mode) {
    webMode = mode;
    webInBegin = true;
    webVerts.clear();
}

static void webVertex2f(float x, float y) {
    webVerts.push_back({ x, y, webCol[0], webCol[1], webCol[2], webCol[3] });
}

static void webLineWidth(float w) { webLineW = w; }

static void webThickLines() {
    // Move the points to window pixels, so the width is in pixels like glLineWidth
    float m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);
    std::vector<WebVtx> v = webVerts;
    for (auto& p : v) {
        float x = p.x, y = p.y;
        p.x = m[0] * x + m[4] * y + m[12];
        p.y = m[1] * x + m[5] * y + m[13];
    }
    std::vector<std::pair<int, int>> seg;
    int n = static_cast<int>(v.size());
    if (webMode == GL_LINES) {
        for (int i = 0; i + 1 < n; i += 2) seg.push_back({ i, i + 1 });
    } else {
        for (int i = 0; i + 1 < n; i++) seg.push_back({ i, i + 1 });
        if (webMode == GL_LINE_LOOP && n > 2) seg.push_back({ n - 1, 0 });
    }
    float hw = webLineW * 0.5f;

    glPushMatrix();
    glLoadIdentity();
    glBegin(GL_TRIANGLES);
    for (auto& sg : seg) {
        const WebVtx& a = v[sg.first];
        const WebVtx& b = v[sg.second];
        float dx = b.x - a.x, dy = b.y - a.y;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len < 1e-4f) continue;
        // extend each end by half the width so the corners join nicely
        float ux = dx / len * hw, uy = dy / len * hw;
        float nx = -uy, ny = ux;
        float ax = a.x - ux, ay = a.y - uy, bx = b.x + ux, by = b.y + uy;
        float q[4][2] = { { ax + nx, ay + ny }, { bx + nx, by + ny }, { bx - nx, by - ny }, { ax - nx, ay - ny } };
        const WebVtx* c[4] = { &a, &b, &b, &a };
        int idx[6] = { 0, 1, 2, 0, 2, 3 };
        for (int k : idx) {
            glColor4f(c[k]->r, c[k]->g, c[k]->b, c[k]->a);
            glVertex2f(q[k][0], q[k][1]);
        }
    }
    glEnd();
    glPopMatrix();
}

static void webEnd() {
    webInBegin = false;
    bool isLine = (webMode == GL_LINES || webMode == GL_LINE_LOOP || webMode == GL_LINE_STRIP);
    if (!webVerts.empty()) {
        if (isLine && webLineW > 1.01f) {
            webThickLines();
        } else {
            glBegin(webMode);
            for (const auto& p : webVerts) {
                glColor4f(p.r, p.g, p.b, p.a);
                glVertex2f(p.x, p.y);
            }
            glEnd();
        }
    }
    glColor4f(webCol[0], webCol[1], webCol[2], webCol[3]);
}

static float webRasterX = 0.0f, webRasterY = 0.0f;

// Emscripten's glut.h refers to the fonts through these variables;
// their addresses are used as the font IDs (GLUT_BITMAP_HELVETICA_18 ...).
extern "C" {
void* glutStrokeRoman; void* glutStrokeMonoRoman;
void* glutBitmap9By15; void* glutBitmap8By13;
void* glutBitmapTimesRoman10; void* glutBitmapTimesRoman24;
void* glutBitmapHelvetica10; void* glutBitmapHelvetica12; void* glutBitmapHelvetica18;
}

static const SFG_Font* webFont(void* id) {
    if (id == GLUT_BITMAP_TIMES_ROMAN_24) return &fgFontTimesRoman24;
    if (id == GLUT_BITMAP_HELVETICA_12)   return &fgFontHelvetica12;
    if (id == GLUT_BITMAP_TIMES_ROMAN_10) return &fgFontTimesRoman10;
    if (id == GLUT_BITMAP_HELVETICA_10)   return &fgFontHelvetica10;
    if (id == GLUT_BITMAP_9_BY_15)        return &fgFontFixed9x15;
    if (id == GLUT_BITMAP_8_BY_13)        return &fgFontFixed8x13;
    return &fgFontHelvetica18;
}

extern "C" void glRasterPos2f(GLfloat x, GLfloat y) {
    webRasterX = x;
    webRasterY = y;
}

extern "C" int glutBitmapWidth(void* font, int character) {
    if (character < 1 || character > 255) return 0;
    return webFont(font)->Characters[character][0];
}

// Draws the glyph pixel by pixel as small quads (same result as glBitmap).
// It uses the current glColor, which the game sets right before drawing text.
extern "C" void glutBitmapCharacter(void* fontId, int character) {
    if (character < 1 || character > 255) return;
    const SFG_Font* font = webFont(fontId);
    const GLubyte* face = font->Characters[character];
    int w = face[0];
    int bytesPerRow = (w + 7) / 8;
    float ox = webRasterX - font->xorig;
    float oy = webRasterY - font->yorig;

    webBegin(GL_QUADS);
    for (int row = 0; row < font->Height; row++) {
        const GLubyte* bits = face + 1 + row * bytesPerRow;
        for (int col = 0; col < w; col++) {
            if (bits[col >> 3] & (0x80 >> (col & 7))) {
                float px = ox + col, py = oy + row;
                webVertex2f(px, py);         webVertex2f(px + 1, py);
                webVertex2f(px + 1, py + 1); webVertex2f(px, py + 1);
            }
        }
    }
    webEnd();
    webRasterX += w;
}

// ---- Sound: play the generated WAV bytes through Web Audio ----
static void webPlayWav(const char* data, int size) {
    EM_ASM({
        if (!window.AudioContext && !window.webkitAudioContext) return;
        var ctx = Module.audioCtx || (Module.audioCtx = new (window.AudioContext || window.webkitAudioContext)());
        if (ctx.state === 'suspended') ctx.resume();
        Module.sndCache = Module.sndCache || {};
        var play = function (buf) {
            if (Module.sndNow) { try { Module.sndNow.stop(); } catch (e) {} }   // like PlaySound: one sound at a time
            var src = ctx.createBufferSource();
            src.buffer = buf;
            src.connect(ctx.destination);
            src.start();
            Module.sndNow = src;
        };
        var cached = Module.sndCache[$0];
        if (cached) { play(cached); return; }
        var bytes = HEAPU8.slice($0, $0 + $1).buffer;
        ctx.decodeAudioData(bytes, function (buf) { Module.sndCache[$0] = buf; play(buf); }, function () {});
    }, data, size);
}

static void webStopSound() {
    EM_ASM({ if (Module.sndNow) { try { Module.sndNow.stop(); } catch (e) {} Module.sndNow = null; } });
}

// ---- High score in localStorage ----
static int webLoadHighScore() {
    return EM_ASM_INT({
        try { return parseInt(localStorage.getItem('abrakaDabraHighScore') || '0', 10) || 0; } catch (e) { return 0; }
    });
}

static void webSaveHighScore(int value) {
    EM_ASM({ try { localStorage.setItem('abrakaDabraHighScore', String($0)); } catch (e) {} }, value);
}

// From here on, the game's own glBegin / glColor4f / glVertex2f / glEnd /
// glLineWidth calls go through the helper above.
#define glBegin     webBegin
#define glEnd       webEnd
#define glVertex2f  webVertex2f
#define glColor4f   webColor4f
#define glLineWidth webLineWidth
