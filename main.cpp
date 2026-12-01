// ============================================================
//  Harbor & Airport  -  animated FreeGLUT scene
//  Ship + ocean waves, lighthouse, island airport, airplane
//  (takeoff / landing loop), day-night cycle, sun, moon, stars,
//  clouds, seagulls, smoke, wake.
//
//  Linux  : sudo apt install freeglut3-dev
//           g++ harbor_airport.cpp -o harbor -lglut -lGLU -lGL
//  Windows: link freeglut, opengl32, glu32 (Code::Blocks / VS)
//  macOS  : g++ harbor_airport.cpp -framework GLUT -framework OpenGL
//
//  Keys: SPACE pause | + / - day-night speed | ESC quit
// ============================================================
#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif
#include <cmath>
#include <cstdlib>
#include <vector>
using namespace std;

const int   W = 900, H = 600;
const float PI = 3.14159265f;
const float RUNWAY_Y = 316.0f;
const float GROUND_Y = RUNWAY_Y + 17.5f;   // plane center when on the runway

float T = 6.0f;          // scene time
float speedMul = 1.0f;   // day-night speed
bool  paused = false;
float day = 1.0f;        // 1 = full day, 0 = night
float K = 1.0f;          // brightness multiplier
float shipX = -200, shipY = 205;

// ---------------- particles (smoke / contrail) ----------------
struct Particle { float x, y, vx, vy, life, size, shade, fade; };
vector<Particle> parts;
void emit(float x, float y, float vx, float vy, float size, float shade, float fade) {
    Particle p = { x, y, vx, vy, 1.0f, size, shade, fade };
    parts.push_back(p);
}

struct Cloud { float x, y, s; } clouds[6];
struct Bird  { float x, y, sp, ph; } birds[5];
float starX[90], starY[90];

// ---------------- airplane state ----------------
int   pState = 0;   // 0 wait, 1 takeoff roll, 2 climb, 3 approach, 4 landing roll
float pX = 730, pY = GROUND_Y, pAng = 0, pSpeed = 0;
int   pTimer = 150;

// ---------------- helpers ----------------
float mix(float a, float b, float t) { return a + (b - a) * t; }
float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
void col(float r, float g, float b, float a = 1) { glColor4f(r, g, b, a); }
void lit(float r, float g, float b, float a = 1) { glColor4f(r * K, g * K, b * K, a); }
void winCol() { col(mix(1.0f, 0.30f, day), mix(0.85f, 0.55f, day), mix(0.30f, 0.80f, day)); }

void disk(float x, float y, float rx, float ry, int n = 24) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);
    for (int i = 0; i <= n; i++) {
        float a = 2 * PI * i / n;
        glVertex2f(x + rx * cosf(a), y + ry * sinf(a));
    }
    glEnd();
}
void rect(float x1, float y1, float x2, float y2) {
    glBegin(GL_QUADS);
    glVertex2f(x1, y1); glVertex2f(x2, y1); glVertex2f(x2, y2); glVertex2f(x1, y2);
    glEnd();
}
void tri(float x1, float y1, float x2, float y2, float x3, float y3) {
    glBegin(GL_TRIANGLES);
    glVertex2f(x1, y1); glVertex2f(x2, y2); glVertex2f(x3, y3);
    glEnd();
}

// ---------------- sky ----------------
void drawSky() {
    float a = T * 0.12f;
    float dusk = clamp01(1 - fabsf(day - 0.5f) * 2);

    glBegin(GL_QUADS);
    col(mix(0.08f, 0.78f, day) + 0.35f * dusk, mix(0.08f, 0.88f, day) - 0.05f * dusk,
        mix(0.18f, 1.00f, day) - 0.25f * dusk);
    glVertex2f(0, 270); glVertex2f(W, 270);
    col(mix(0.01f, 0.18f, day) + 0.10f * dusk, mix(0.02f, 0.48f, day), mix(0.08f, 0.88f, day));
    glVertex2f(W, H); glVertex2f(0, H);
    glEnd();

    // stars
    if (day < 0.6f) {
        float al = (0.6f - day) / 0.6f;
        glPointSize(2);
        glBegin(GL_POINTS);
        for (int i = 0; i < 90; i++) {
            col(1, 1, 1, al * (0.6f + 0.4f * sinf(T * 3 + i)));
            glVertex2f(starX[i], starY[i]);
        }
        glEnd();
    }

    // sun
    float sx = 450 + 380 * cosf(a), sy = 300 + 280 * sinf(a);
    if (sy > 230) {
        float h = clamp01((sy - 300) / 150);
        col(1, 0.6f + 0.35f * h, 0.2f + 0.3f * h, 0.12f); disk(sx, sy, 80, 80, 40);
        col(1, 0.6f + 0.35f * h, 0.2f + 0.3f * h, 0.22f); disk(sx, sy, 56, 56, 40);
        col(1, 0.7f + 0.3f * h, 0.3f + 0.5f * h, 1);      disk(sx, sy, 30, 30, 40);
    }
    // moon
    float mx = 450 - 380 * cosf(a), my = 300 - 280 * sinf(a);
    if (my > 230) {
        col(0.9f, 0.92f, 1, 0.15f); disk(mx, my, 50, 50, 40);
        col(0.93f, 0.95f, 1, 1);    disk(mx, my, 24, 24, 40);
        col(0.75f, 0.78f, 0.88f, 1);
        disk(mx - 7, my + 6, 5, 5, 12); disk(mx + 8, my - 5, 4, 4, 12);
    }
}

void drawClouds() {
    for (int i = 0; i < 6; i++) {
        Cloud& c = clouds[i];
        float s = c.s;
        lit(1, 1, 1, 0.9f);
        disk(c.x, c.y, 40 * s, 18 * s);
        disk(c.x + 30 * s, c.y + 10 * s, 30 * s, 20 * s);
        disk(c.x - 30 * s, c.y + 4 * s, 28 * s, 15 * s);
        disk(c.x + 60 * s, c.y, 28 * s, 14 * s);
    }
}

void drawBirds() {
    if (day < 0.4f) return;
    glLineWidth(2);
    for (int i = 0; i < 5; i++) {
        Bird& b = birds[i];
        float f = 6 * sinf(T * 8 + b.ph);
        col(0.15f, 0.15f, 0.2f, day);
        glBegin(GL_LINE_STRIP);
        glVertex2f(b.x - 12, b.y + f); glVertex2f(b.x, b.y); glVertex2f(b.x + 12, b.y + f);
        glEnd();
    }
}

// ---------------- ocean ----------------
float waveY(float base, float amp, float freq, float spd, float x) {
    return base + amp * sinf(x * freq + T * spd) + amp * 0.5f * sinf(x * freq * 2.3f - T * spd * 1.3f);
}
void wave(float base, float amp, float freq, float spd, float r, float g, float b) {
    lit(r, g, b);
    glBegin(GL_TRIANGLE_STRIP);
    for (int x = 0; x <= W; x += 10) {
        glVertex2f(x, waveY(base, amp, freq, spd, x));
        glVertex2f(x, 0);
    }
    glEnd();
    glLineWidth(2);                      // foam on the crest
    col(1, 1, 1, 0.25f * (0.4f + 0.6f * day));
    glBegin(GL_LINE_STRIP);
    for (int x = 0; x <= W; x += 10) glVertex2f(x, waveY(base, amp, freq, spd, x));
    glEnd();
}

void drawGlitter() {   // sun / moon reflection on water
    float a = T * 0.12f;
    float sx = 450 + 380 * cosf(a), sy = 300 + 280 * sinf(a);
    float mx = 450 - 380 * cosf(a), my = 300 - 280 * sinf(a);
    float gx, r, g, b;
    if (sy > 295)      { gx = sx; r = 1; g = 0.9f; b = 0.6f; }
    else if (my > 295) { gx = mx; r = 0.9f; g = 0.95f; b = 1; }
    else return;
    for (int i = 0; i < 16; i++) {
        float y = 282 - i * 5.5f;
        float w = (14 - i * 0.6f) + 5 * sinf(T * 5 + i * 1.7f);
        if (w < 2) w = 2;
        col(r, g, b, 0.55f * (1 - i / 16.0f));
        rect(gx - w, y, gx + w, y + 1.6f);
    }
}

// ---------------- lighthouse + airport island ----------------
void stripe(float y1, float y2) {
    float l1 = 106 + 7 * (y1 - 302) / 60, l2 = 106 + 7 * (y2 - 302) / 60;
    glBegin(GL_QUADS);
    glVertex2f(l1, y1); glVertex2f(240 - l1, y1); glVertex2f(240 - l2, y2); glVertex2f(l2, y2);
    glEnd();
}

void drawIslands() {
    // ---- lighthouse rock ----
    lit(0.35f, 0.32f, 0.28f);
    glBegin(GL_POLYGON);
    glVertex2f(20, 270); glVertex2f(70, 300); glVertex2f(100, 306);
    glVertex2f(150, 304); glVertex2f(190, 285); glVertex2f(215, 270);
    glEnd();
    lit(0.95f, 0.95f, 0.95f);
    glBegin(GL_POLYGON);
    glVertex2f(106, 302); glVertex2f(134, 302); glVertex2f(127, 362); glVertex2f(113, 362);
    glEnd();
    lit(0.85f, 0.15f, 0.15f); stripe(318, 330); stripe(344, 356);
    col(mix(1.0f, 0.5f, day), mix(0.9f, 0.7f, day), mix(0.4f, 0.3f, day));
    rect(112, 362, 128, 374);
    col(1, 0.9f, 0.4f, 0.25f * (1 - day)); disk(120, 368, 34, 34, 24);
    lit(0.2f, 0.2f, 0.25f); tri(110, 374, 130, 374, 120, 388);
    if (day < 0.6f) {   // rotating-looking beam
        float al = 0.3f * (0.6f - day) / 0.6f;
        float dx = cosf(T * 0.8f);
        col(1, 0.95f, 0.6f, al);
        tri(120, 368, 120 + 480 * dx, 368 + 45, 120 + 480 * dx, 368 - 45);
    }

    // ---- airport island ----
    lit(0.28f, 0.50f, 0.25f);
    glBegin(GL_POLYGON);
    glVertex2f(520, 270); glVertex2f(545, 300); glVertex2f(575, 309);
    glVertex2f(900, 309); glVertex2f(900, 270);
    glEnd();
    lit(0.22f, 0.22f, 0.25f); rect(565, 309, 900, 316);                    // runway
    lit(0.95f, 0.95f, 0.95f);
    for (int x = 580; x < 890; x += 34) rect(x, 311.5f, x + 16, 313.5f);    // markings
    for (int x = 575; x < 900; x += 30) {                                   // runway lights
        float bl = 0.5f + 0.5f * sinf(T * 4 - x * 0.05f);
        col(1, 0.8f, 0.3f, (1 - day) * bl);
        disk(x, 318, 2.5f, 2.5f, 8);
    }
    // control tower
    lit(0.80f, 0.80f, 0.82f); rect(610, 316, 624, 352);
    winCol(); rect(602, 352, 632, 366);
    lit(0.30f, 0.30f, 0.35f); rect(599, 366, 635, 370);
    lit(0.4f, 0.4f, 0.4f); rect(616, 370, 618, 380);
    if (sinf(T * 5) > 0) {
        col(1, 0.1f, 0.1f, 1);    disk(617, 382, 3.5f, 3.5f, 10);
        col(1, 0.1f, 0.1f, 0.3f); disk(617, 382, 9, 9, 14);
    }
    // terminal
    lit(0.75f, 0.77f, 0.82f); rect(760, 316, 880, 340);
    lit(0.35f, 0.40f, 0.50f); rect(755, 340, 885, 346);
    winCol();
    for (int i = 0; i < 7; i++) rect(768 + i * 16, 322, 778 + i * 16, 332);
}

// ---------------- airplane ----------------
void drawPlane() {
    bool gear = (pState == 0 || pState == 1 || pState == 4 ||
                 (pState == 3 && pX > 380) || (pState == 2 && pY < GROUND_Y + 60));
    glPushMatrix();
    glTranslatef(pX, pY, 0);
    glRotatef(pAng, 0, 0, 1);

    lit(0.85f, 0.2f, 0.2f);                                   // tail fin
    glBegin(GL_POLYGON);
    glVertex2f(-42, 4); glVertex2f(-52, 26); glVertex2f(-40, 26); glVertex2f(-28, 5);
    glEnd();
    lit(0.7f, 0.72f, 0.8f);                                   // tail wing
    glBegin(GL_POLYGON);
    glVertex2f(-40, 2); glVertex2f(-30, 2); glVertex2f(-40, -8); glVertex2f(-48, -8);
    glEnd();
    lit(0.96f, 0.96f, 0.98f); disk(0, 0, 44, 9, 28);          // fuselage
    lit(0.2f, 0.4f, 0.9f);    rect(-36, -1.5f, 34, 0.5f);     // stripe
    lit(0.15f, 0.25f, 0.45f); disk(34, 3, 5, 3, 8);           // cockpit
    winCol();
    for (int i = 0; i < 10; i++) disk(-28 + i * 5.2f, 3, 1.4f, 1.4f, 6);
    lit(0.7f, 0.72f, 0.8f);                                   // wing
    glBegin(GL_POLYGON);
    glVertex2f(-6, -1); glVertex2f(12, -1); glVertex2f(-10, -23); glVertex2f(-24, -23);
    glEnd();
    lit(0.5f, 0.5f, 0.55f); disk(-2, -12, 9, 4, 12);          // engine
    if (gear) {
        lit(0.15f, 0.15f, 0.15f);
        rect(27, -13, 29, -8);   disk(28, -14, 3, 3, 8);
        rect(-9, -13, -7, -8);   disk(-8, -14, 3.5f, 3.5f, 8);
    }
    if (sinf(T * 6) > 0.4f) { col(1, 0.1f, 0.1f, 1); disk(0, 9, 2, 2, 8); }   // strobe
    glPopMatrix();
}

// ---------------- ship ----------------
void drawShip() {
    glPushMatrix();
    glTranslatef(shipX, shipY, 0);
    glRotatef(2.2f * sinf(T * 1.5f), 0, 0, 1);

    lit(0.15f, 0.15f, 0.25f);                                  // hull
    glBegin(GL_POLYGON);
    glVertex2f(-85, 15); glVertex2f(100, 15); glVertex2f(72, -18); glVertex2f(-66, -18);
    glEnd();
    lit(0.75f, 0.10f, 0.10f);                                  // red stripe
    glBegin(GL_POLYGON);
    glVertex2f(-66, -18); glVertex2f(72, -18); glVertex2f(80.5f, -8); glVertex2f(-71.8f, -8);
    glEnd();
    winCol();
    for (int i = 0; i < 10; i++) disk(-60 + i * 15, 4, 2.5f, 2.5f, 10);   // portholes
    lit(0.95f, 0.95f, 0.95f); rect(-85, 15, 100, 18);          // rail

    lit(0.95f, 0.95f, 0.95f); rect(-50, 18, 40, 40);           // cabin
    rect(-35, 40, 20, 58);                                     // bridge
    winCol(); rect(-30, 45, 15, 52);
    lit(0.85f, 0.15f, 0.10f); rect(0, 58, 16, 78);             // funnel
    lit(0.1f, 0.1f, 0.1f);    rect(0, 74, 16, 78);
    lit(0.3f, 0.3f, 0.3f);    rect(-19, 58, -17, 100);         // mast
    lit(1.0f, 0.8f, 0.1f);                                     // flag
    glBegin(GL_TRIANGLES);
    glVertex2f(-17, 100); glVertex2f(3, 97 + 3 * sinf(T * 6)); glVertex2f(-17, 91);
    glEnd();
    lit(0.85f, 0.2f, 0.15f); rect(46, 18, 66, 30);             // containers
    lit(0.15f, 0.4f, 0.8f);  rect(68, 18, 88, 30);
    lit(0.2f, 0.65f, 0.3f);  rect(46, 30, 66, 42);
    lit(0.9f, 0.7f, 0.1f);   rect(68, 30, 88, 42);
    col(1, 0.2f, 0.2f, 1 - day); disk(-18, 100, 3, 3, 8);     // night nav light
    col(1, 0.3f, 0.3f, 0.3f * (1 - day)); disk(-18, 100, 12, 12, 14);
    glPopMatrix();
}

void drawWake() {
    for (int i = 0; i < 10; i++) {
        float fx = shipX - 70 - i * 16, fy = 195 + 2 * sinf(T * 3 + i);
        col(1, 1, 1, 0.6f * (1 - i / 10.0f) * (0.4f + 0.6f * day));
        disk(fx, fy, 10 + i * 0.6f, 2.5f, 12);
    }
    col(1, 1, 1, 0.7f * (0.4f + 0.6f * day));
    disk(shipX + 92, 193, 8, 3, 12);
}

void drawParticles() {
    for (size_t i = 0; i < parts.size(); i++) {
        Particle& p = parts[i];
        lit(p.shade, p.shade, p.shade, p.life * 0.5f);
        disk(p.x, p.y, p.size, p.size, 12);
    }
}

// ---------------- update ----------------
void updatePlane() {
    switch (pState) {
    case 0:
        pY = GROUND_Y; pAng = 0;
        if (--pTimer <= 0) { pState = 1; pSpeed = 0; }
        break;
    case 1:
        pSpeed += 0.12f; pX += pSpeed;
        if (pX > 800) pAng = fminf(12, (pX - 800) * 0.4f);
        if (pX > 830) pState = 2;
        break;
    case 2:
        pX += 5.5f; pY += 1.7f; pAng = 12;
        { static int f = 0; if (++f % 2 == 0) emit(pX - 48, pY, -0.1f, 0, 3, 1.0f, 0.012f); }
        if (pX > W + 120) { pState = 3; pX = -120; pY = 470; pAng = -6; }
        break;
    case 3:
        pX += 4;
        pY = 470 + (GROUND_Y - 470) * ((pX + 120) / 700.0f);
        pAng = (pX > 520) ? 3 : -6;
        if (pX >= 580) { pState = 4; pSpeed = 4; pAng = 0; pY = GROUND_Y; }
        break;
    case 4:
        pX += pSpeed; pSpeed *= 0.975f;
        if (pSpeed < 0.15f) { pState = 0; pTimer = 240; }
        break;
    }
}

void update() {
    T += 0.016f * speedMul;
    day = clamp01(0.5f + 1.3f * sinf(T * 0.12f));
    K = mix(0.28f, 1.0f, day);

    shipX += 0.55f;
    if (shipX > W + 200) shipX = -250;
    shipY = 205 + 4 * sinf(T * 2);

    static int fr = 0;
    if (++fr % 4 == 0) {
        float r1 = (rand() % 100) / 100.0f, r2 = (rand() % 100) / 100.0f;
        emit(shipX + 8, shipY + 82, -0.35f + 0.1f * r1, 0.5f + 0.3f * r2, 4, 0.35f, 0.006f);
    }
    for (size_t i = 0; i < parts.size();) {
        Particle& p = parts[i];
        p.x += p.vx; p.y += p.vy; p.size += 0.05f; p.life -= p.fade;
        if (p.life <= 0) { parts[i] = parts.back(); parts.pop_back(); }
        else i++;
    }
    for (int i = 0; i < 6; i++) { clouds[i].x -= 0.2f * clouds[i].s; if (clouds[i].x < -150) clouds[i].x = W + 150; }
    for (int i = 0; i < 5; i++) {
        birds[i].x += birds[i].sp; birds[i].y += 0.3f * sinf(T + birds[i].ph);
        if (birds[i].x > W + 30) birds[i].x = -30;
    }
    updatePlane();
}

// ---------------- GLUT callbacks ----------------
void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    drawSky();
    drawClouds();
    drawBirds();

    wave(288, 2.5f, 0.020f, 1.0f, 0.12f, 0.45f, 0.72f);
    drawIslands();
    drawPlane();
    wave(255, 4, 0.016f, 1.3f, 0.10f, 0.40f, 0.66f);
    drawGlitter();
    wave(225, 5, 0.014f, 1.6f, 0.08f, 0.34f, 0.60f);
    drawShip();
    wave(195, 6, 0.012f, 1.9f, 0.06f, 0.28f, 0.52f);
    drawWake();
    wave(160, 8, 0.010f, 2.2f, 0.04f, 0.22f, 0.44f);
    drawParticles();

    glutSwapBuffers();
}

void timer(int) {
    if (!paused) update();
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

void keys(unsigned char k, int, int) {
    if (k == 27) exit(0);
    if (k == ' ') paused = !paused;
    if (k == '+' || k == '=') speedMul = fminf(8.0f, speedMul * 1.5f);
    if (k == '-') speedMul = fmaxf(0.2f, speedMul / 1.5f);
}

void reshape(int w, int h) {
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glOrtho(0, W, 0, H, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}

void init() {
    srand(7);
    for (int i = 0; i < 90; i++) { starX[i] = rand() % W; starY[i] = 300 + rand() % (H - 300); }
    for (int i = 0; i < 6; i++) { clouds[i].x = rand() % W; clouds[i].y = 400 + rand() % 160; clouds[i].s = 0.7f + (rand() % 60) / 100.0f; }
    for (int i = 0; i < 5; i++) { birds[i].x = rand() % W; birds[i].y = 380 + rand() % 150; birds[i].sp = 0.8f + (rand() % 100) / 100.0f; birds[i].ph = i * 1.3f; }
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    update();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(W, H);
    glutCreateWindow("Harbor & Airport - FreeGLUT");
    init();
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keys);
    glutTimerFunc(16, timer, 0);
    glutMainLoop();
    return 0;
}
