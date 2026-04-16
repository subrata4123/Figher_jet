/*
 * ============================================================
 *  FIGHTER JET - OpenGL/GLUT Mini Project
 * ============================================================
 *  
 *  Description:
 *    A fighter jet simulation using OpenGL and GLUT.
 *    The jet can be moved, rotated, fire bullets, enable
 *    a protective shield, and destroy on-screen targets.
 *
 *  Controls:
 *    UP Arrow     - Increase throttle (move forward)
 *    RIGHT Arrow  - Rotate jet clockwise
 *    LEFT Arrow   - Rotate jet counter-clockwise
 *    Q / SPACE    - Fire bullets
 *    S            - Enable protective shield
 *    P            - Pause / Resume
 *    ESC          - Exit
 *
 *  Compile (Linux):
 *    gcc fighter_jet.c -o fighter_jet -lGL -lGLU -lglut -lm
 *
 *  Compile (Windows with MinGW):
 *    gcc fighter_jet.c -o fighter_jet.exe -lfreeglut -lopengl32 -lglu32 -lm
 *
 *  Compile (macOS):
 *    gcc fighter_jet.c -o fighter_jet -framework OpenGL -framework GLUT -lm
 *    (Note: macOS may show deprecation warnings for GLUT)
 *
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>

#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ======================== CONSTANTS ======================== */
#define WINDOW_W       1024
#define WINDOW_H       768
#define MAX_BULLETS    50
#define MAX_TARGETS    15
#define MAX_PARTICLES  200
#define MAX_STARS      100
#define MAX_EXHAUST    60
#define BULLET_SPEED   8.0f
#define ROTATION_SPEED 4.0f

/* ======================== STRUCTS ========================== */

typedef struct {
    float x, y;
    float angle;        /* degrees */
    float speed;
    float throttle;     /* 0.0 to 1.0 */
    int shieldActive;
    float shieldEnergy; /* 0 to 100 */
    int score;
    int destroyed;
} Jet;

typedef struct {
    float x, y;
    float vx, vy;
    int active;
    int life;
} Bullet;

typedef struct {
    float x, y;
    float size;
    float rotation;
    float rotSpeed;
    int type;       /* 0=asteroid, 1=diamond, 2=satellite */
    int active;
} Target;

typedef struct {
    float x, y;
    float vx, vy;
    float life;
    float r, g, b;
    float size;
    int active;
} Particle;

typedef struct {
    float x, y;
    float size;
    float brightness;
} Star;

typedef struct {
    float x, y;
    float vx, vy;
    float life;
    int active;
} Exhaust;

/* ===================== GLOBAL STATE ======================== */

Jet jet;
Bullet bullets[MAX_BULLETS];
Target targets[MAX_TARGETS];
Particle particles[MAX_PARTICLES];
Star stars[MAX_STARS];
Exhaust exhausts[MAX_EXHAUST];

int paused = 0;
int gameStarted = 0;
int bulletCooldown = 0;

/* Camera offset */
float camX = 0, camY = 0;

/* Key states */
int keyUp = 0, keyDown = 0, keyLeft = 0, keyRight = 0;
int keyFire = 0, keyShield = 0;

/* ==================== UTILITY FUNCTIONS ==================== */

float randFloat(float minVal, float maxVal) {
    return minVal + (float)rand() / (float)RAND_MAX * (maxVal - minVal);
}

float degToRad(float deg) {
    return deg * (float)M_PI / 180.0f;
}

/* ==================== INITIALIZATION ======================= */

void initJet() {
    jet.x = 0; jet.y = 0;
    jet.angle = 90.0f;  /* pointing up */
    jet.speed = 0;
    jet.throttle = 0;
    jet.shieldActive = 0;
    jet.shieldEnergy = 100.0f;
    jet.score = 0;
    jet.destroyed = 0;
}

void initBullets() {
    for (int i = 0; i < MAX_BULLETS; i++)
        bullets[i].active = 0;
}

void spawnTarget(int idx) {
    float ang = randFloat(0, 2.0f * (float)M_PI);
    float dist = randFloat(300, 500);
    targets[idx].x = jet.x + cosf(ang) * dist;
    targets[idx].y = jet.y + sinf(ang) * dist;
    targets[idx].size = randFloat(15, 30);
    targets[idx].rotation = randFloat(0, 360);
    targets[idx].rotSpeed = randFloat(-2.0f, 2.0f);
    targets[idx].type = rand() % 3;
    targets[idx].active = 1;
}

void initTargets() {
    for (int i = 0; i < MAX_TARGETS; i++)
        spawnTarget(i);
}

void initParticles() {
    for (int i = 0; i < MAX_PARTICLES; i++)
        particles[i].active = 0;
}

void initStars() {
    for (int i = 0; i < MAX_STARS; i++) {
        stars[i].x = randFloat(-800, 800);
        stars[i].y = randFloat(-600, 600);
        stars[i].size = randFloat(1.0f, 3.0f);
        stars[i].brightness = randFloat(0.2f, 0.7f);
    }
}

void initExhaust() {
    for (int i = 0; i < MAX_EXHAUST; i++)
        exhausts[i].active = 0;
}

void initGame() {
    srand((unsigned int)time(NULL));
    initJet();
    initBullets();
    initTargets();
    initParticles();
    initStars();
    initExhaust();
}

/* ==================== SPAWN FUNCTIONS ====================== */

void spawnExplosion(float x, float y, float size) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) {
            float ang = randFloat(0, 2.0f * (float)M_PI);
            float spd = randFloat(1.0f, 5.0f);
            particles[i].x = x;
            particles[i].y = y;
            particles[i].vx = cosf(ang) * spd;
            particles[i].vy = sinf(ang) * spd;
            particles[i].life = 1.0f;
            particles[i].size = size * randFloat(0.2f, 0.5f);
            if (rand() % 3 == 0) {
                particles[i].r = 1.0f; particles[i].g = 1.0f; particles[i].b = 0.0f;
            } else {
                particles[i].r = 1.0f; particles[i].g = 0.5f; particles[i].b = 0.0f;
            }
            particles[i].active = 1;
            /* spawn about 10 particles per explosion */
            static int count = 0;
            count++;
            if (count >= 10) { count = 0; return; }
        }
    }
}

void spawnExhaust() {
    if (jet.throttle < 0.1f) return;
    for (int i = 0; i < MAX_EXHAUST; i++) {
        if (!exhausts[i].active) {
            float rad = degToRad(jet.angle);
            exhausts[i].x = jet.x - cosf(rad) * 20 + randFloat(-3, 3);
            exhausts[i].y = jet.y - sinf(rad) * 20 + randFloat(-3, 3);
            exhausts[i].vx = -cosf(rad) * (1.0f + jet.throttle * 2.0f) + randFloat(-0.5f, 0.5f);
            exhausts[i].vy = -sinf(rad) * (1.0f + jet.throttle * 2.0f) + randFloat(-0.5f, 0.5f);
            exhausts[i].life = 1.0f;
            exhausts[i].active = 1;
            return;
        }
    }
}

void fireBullet() {
    if (bulletCooldown > 0) return;
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) {
            float rad = degToRad(jet.angle);
            bullets[i].x = jet.x + cosf(rad) * 28;
            bullets[i].y = jet.y + sinf(rad) * 28;
            bullets[i].vx = cosf(rad) * BULLET_SPEED + cosf(rad) * jet.speed;
            bullets[i].vy = sinf(rad) * BULLET_SPEED + sinf(rad) * jet.speed;
            bullets[i].active = 1;
            bullets[i].life = 80;
            bulletCooldown = 6;
            return;
        }
    }
}

/* ==================== UPDATE ================================ */

void update() {
    if (paused || !gameStarted) return;

    /* Throttle */
    if (keyUp) {
        jet.throttle += 0.02f;
        if (jet.throttle > 1.0f) jet.throttle = 1.0f;
    } else {
        jet.throttle -= 0.008f;
        if (jet.throttle < 0.0f) jet.throttle = 0.0f;
    }

    /* Rotation */
    if (keyLeft)  jet.angle += ROTATION_SPEED;
    if (keyRight) jet.angle -= ROTATION_SPEED;

    /* Movement */
    jet.speed = jet.throttle * 5.0f;
    float rad = degToRad(jet.angle);
    jet.x += cosf(rad) * jet.speed;
    jet.y += sinf(rad) * jet.speed;

    /* Shield */
    if (keyShield && jet.shieldEnergy > 0) {
        jet.shieldActive = 1;
        jet.shieldEnergy -= 0.5f;
        if (jet.shieldEnergy < 0) jet.shieldEnergy = 0;
    } else {
        jet.shieldActive = 0;
        jet.shieldEnergy += 0.15f;
        if (jet.shieldEnergy > 100.0f) jet.shieldEnergy = 100.0f;
    }

    /* Fire */
    if (keyFire) fireBullet();
    if (bulletCooldown > 0) bulletCooldown--;

    /* Update bullets */
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) continue;
        bullets[i].x += bullets[i].vx;
        bullets[i].y += bullets[i].vy;
        bullets[i].life--;
        if (bullets[i].life <= 0) bullets[i].active = 0;
    }

    /* Bullet-target collision */
    for (int b = 0; b < MAX_BULLETS; b++) {
        if (!bullets[b].active) continue;
        for (int t = 0; t < MAX_TARGETS; t++) {
            if (!targets[t].active) continue;
            float dx = bullets[b].x - targets[t].x;
            float dy = bullets[b].y - targets[t].y;
            float dist = sqrtf(dx*dx + dy*dy);
            if (dist < targets[t].size + 5) {
                bullets[b].active = 0;
                spawnExplosion(targets[t].x, targets[t].y, targets[t].size);
                targets[t].active = 0;
                jet.score += 100;
                jet.destroyed++;
                break;
            }
        }
    }

    /* Respawn targets */
    for (int i = 0; i < MAX_TARGETS; i++) {
        if (!targets[i].active) {
            /* small chance to respawn each frame */
            if (rand() % 60 == 0) spawnTarget(i);
        } else {
            targets[i].rotation += targets[i].rotSpeed;
        }
    }

    /* Update particles */
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) continue;
        particles[i].x += particles[i].vx;
        particles[i].y += particles[i].vy;
        particles[i].vx *= 0.97f;
        particles[i].vy *= 0.97f;
        particles[i].life -= 0.02f;
        if (particles[i].life <= 0) particles[i].active = 0;
    }

    /* Exhaust */
    spawnExhaust();
    for (int i = 0; i < MAX_EXHAUST; i++) {
        if (!exhausts[i].active) continue;
        exhausts[i].x += exhausts[i].vx;
        exhausts[i].y += exhausts[i].vy;
        exhausts[i].life -= 0.04f;
        if (exhausts[i].life <= 0) exhausts[i].active = 0;
    }

    /* Camera follow */
    camX += (jet.x - camX) * 0.08f;
    camY += (jet.y - camY) * 0.08f;
}

/* ==================== DRAWING =============================== */

void drawCircle(float cx, float cy, float r, int segments) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(cx, cy);
    for (int i = 0; i <= segments; i++) {
        float a = 2.0f * (float)M_PI * i / segments;
        glVertex2f(cx + cosf(a) * r, cy + sinf(a) * r);
    }
    glEnd();
}

void drawCircleOutline(float cx, float cy, float r, int segments) {
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < segments; i++) {
        float a = 2.0f * (float)M_PI * i / segments;
        glVertex2f(cx + cosf(a) * r, cy + sinf(a) * r);
    }
    glEnd();
}

void drawJet(float cx, float cy, float angle) {
    glPushMatrix();
    glTranslatef(cx, cy, 0);
    glRotatef(angle, 0, 0, 1);

    /* Exhaust glow */
    if (jet.throttle > 0.1f) {
        float intensity = jet.throttle;
        glColor4f(1.0f, 0.5f, 0.0f, 0.3f * intensity);
        drawCircle(-20, 0, 10 + intensity * 12, 16);
    }

    /* Wings */
    glColor4f(0.0f, 0.6f, 0.3f, 0.8f);
    glBegin(GL_TRIANGLES);
    /* left wing */
    glVertex2f(-5, -7);
    glVertex2f(-14, -22);
    glVertex2f(-18, -14);
    /* right wing */
    glVertex2f(-5, 7);
    glVertex2f(-14, 22);
    glVertex2f(-18, 14);
    glEnd();

    /* Body */
    glColor4f(0.0f, 0.3f, 0.15f, 0.9f);
    glBegin(GL_POLYGON);
    glVertex2f(28, 0);     /* nose */
    glVertex2f(12, -5);
    glVertex2f(-5, -7);
    glVertex2f(-18, -5);
    glVertex2f(-22, 0);
    glVertex2f(-18, 5);
    glVertex2f(-5, 7);
    glVertex2f(12, 5);
    glEnd();

    /* Body outline */
    glColor4f(0.0f, 1.0f, 0.5f, 1.0f);
    glLineWidth(1.5f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(28, 0);
    glVertex2f(12, -5);
    glVertex2f(-5, -7);
    glVertex2f(-18, -5);
    glVertex2f(-22, 0);
    glVertex2f(-18, 5);
    glVertex2f(-5, 7);
    glVertex2f(12, 5);
    glEnd();

    /* Wing outlines */
    glBegin(GL_LINE_LOOP);
    glVertex2f(-5, -7);
    glVertex2f(-14, -22);
    glVertex2f(-18, -14);
    glEnd();
    glBegin(GL_LINE_LOOP);
    glVertex2f(-5, 7);
    glVertex2f(-14, 22);
    glVertex2f(-18, 14);
    glEnd();

    /* Tail fins */
    glColor4f(0.0f, 0.5f, 0.25f, 0.8f);
    glBegin(GL_TRIANGLES);
    glVertex2f(-18, -5);
    glVertex2f(-26, -10);
    glVertex2f(-22, -3);

    glVertex2f(-18, 5);
    glVertex2f(-26, 10);
    glVertex2f(-22, 3);
    glEnd();

    glColor4f(0.0f, 1.0f, 0.5f, 1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(-18, -5);
    glVertex2f(-26, -10);
    glVertex2f(-22, -3);
    glEnd();
    glBegin(GL_LINE_LOOP);
    glVertex2f(-18, 5);
    glVertex2f(-26, 10);
    glVertex2f(-22, 3);
    glEnd();

    /* Cockpit */
    glColor4f(0.0f, 1.0f, 0.5f, 0.3f);
    drawCircle(10, 0, 5, 12);
    glColor4f(0.0f, 1.0f, 0.5f, 0.8f);
    drawCircleOutline(10, 0, 5, 12);

    /* Shield */
    if (jet.shieldActive) {
        glLineWidth(2.0f);
        glColor4f(0.0f, 0.5f, 1.0f, 0.5f);
        drawCircleOutline(0, 0, 36, 32);
        glColor4f(0.0f, 0.5f, 1.0f, 0.2f);
        drawCircleOutline(0, 0, 40, 32);
        glColor4f(0.0f, 0.3f, 0.8f, 0.08f);
        drawCircle(0, 0, 36, 32);
    }

    glPopMatrix();
}

void drawTarget(Target *t, float sx, float sy) {
    glPushMatrix();
    glTranslatef(sx, sy, 0);
    glRotatef(t->rotation, 0, 0, 1);

    float s = t->size;

    if (t->type == 0) {
        /* Asteroid */
        glColor4f(0.5f, 0.15f, 0.15f, 0.7f);
        glBegin(GL_POLYGON);
        for (int i = 0; i < 8; i++) {
            float a = (float)i / 8.0f * 2.0f * (float)M_PI;
            float r = s * (0.7f + ((i * 37) % 7) / 20.0f);
            glVertex2f(cosf(a)*r, sinf(a)*r);
        }
        glEnd();
        glColor4f(1.0f, 0.3f, 0.3f, 1.0f);
        glLineWidth(1.5f);
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < 8; i++) {
            float a = (float)i / 8.0f * 2.0f * (float)M_PI;
            float r = s * (0.7f + ((i * 37) % 7) / 20.0f);
            glVertex2f(cosf(a)*r, sinf(a)*r);
        }
        glEnd();
    } else if (t->type == 1) {
        /* Diamond */
        glColor4f(0.5f, 0.35f, 0.0f, 0.7f);
        glBegin(GL_QUADS);
        glVertex2f(0, -s);
        glVertex2f(s*0.6f, 0);
        glVertex2f(0, s);
        glVertex2f(-s*0.6f, 0);
        glEnd();
        glColor4f(1.0f, 0.7f, 0.0f, 1.0f);
        glLineWidth(1.5f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(0, -s);
        glVertex2f(s*0.6f, 0);
        glVertex2f(0, s);
        glVertex2f(-s*0.6f, 0);
        glEnd();
    } else {
        /* Satellite */
        glColor4f(0.35f, 0.0f, 0.35f, 0.7f);
        /* body */
        glBegin(GL_QUADS);
        glVertex2f(-s*0.3f, -s*0.3f);
        glVertex2f( s*0.3f, -s*0.3f);
        glVertex2f( s*0.3f,  s*0.3f);
        glVertex2f(-s*0.3f,  s*0.3f);
        glEnd();
        /* solar panels */
        glBegin(GL_QUADS);
        glVertex2f(-s*0.8f, -s*0.1f);
        glVertex2f(-s*0.3f, -s*0.1f);
        glVertex2f(-s*0.3f,  s*0.1f);
        glVertex2f(-s*0.8f,  s*0.1f);

        glVertex2f(s*0.3f, -s*0.1f);
        glVertex2f(s*0.8f, -s*0.1f);
        glVertex2f(s*0.8f,  s*0.1f);
        glVertex2f(s*0.3f,  s*0.1f);
        glEnd();

        glColor4f(1.0f, 0.0f, 1.0f, 1.0f);
        glLineWidth(1.5f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(-s*0.3f, -s*0.3f);
        glVertex2f( s*0.3f, -s*0.3f);
        glVertex2f( s*0.3f,  s*0.3f);
        glVertex2f(-s*0.3f,  s*0.3f);
        glEnd();
        glBegin(GL_LINE_LOOP);
        glVertex2f(-s*0.8f, -s*0.1f);
        glVertex2f(-s*0.3f, -s*0.1f);
        glVertex2f(-s*0.3f,  s*0.1f);
        glVertex2f(-s*0.8f,  s*0.1f);
        glEnd();
        glBegin(GL_LINE_LOOP);
        glVertex2f(s*0.3f, -s*0.1f);
        glVertex2f(s*0.8f, -s*0.1f);
        glVertex2f(s*0.8f,  s*0.1f);
        glVertex2f(s*0.3f,  s*0.1f);
        glEnd();
    }

    glPopMatrix();
}

void drawText(float x, float y, const char *str, void *font) {
    glRasterPos2f(x, y);
    for (int i = 0; str[i] != '\0'; i++)
        glutBitmapCharacter(font, str[i]);
}

void drawHUD() {
    /* Switch to screen coordinates */
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    char buf[64];

    /* Score */
    glColor4f(0.0f, 1.0f, 0.5f, 0.8f);
    drawText(20, WINDOW_H - 30, "SCORE", GLUT_BITMAP_HELVETICA_12);
    sprintf(buf, "%04d", jet.score);
    glColor4f(0.0f, 1.0f, 0.5f, 1.0f);
    drawText(20, WINDOW_H - 50, buf, GLUT_BITMAP_HELVETICA_18);

    /* Destroyed */
    glColor4f(0.0f, 1.0f, 0.5f, 0.8f);
    drawText(WINDOW_W - 120, WINDOW_H - 30, "DESTROYED", GLUT_BITMAP_HELVETICA_12);
    sprintf(buf, "%02d", jet.destroyed);
    glColor4f(0.0f, 1.0f, 0.5f, 1.0f);
    drawText(WINDOW_W - 80, WINDOW_H - 50, buf, GLUT_BITMAP_HELVETICA_18);

    /* Throttle bar */
    glColor4f(0.0f, 1.0f, 0.5f, 0.8f);
    drawText(WINDOW_W / 2 - 30, WINDOW_H - 30, "THROTTLE", GLUT_BITMAP_HELVETICA_12);

    float barX = WINDOW_W / 2 - 60;
    float barY = WINDOW_H - 55;
    float barW = 120;
    float barH = 8;

    /* bar background */
    glColor4f(0.0f, 1.0f, 0.5f, 0.15f);
    glBegin(GL_QUADS);
    glVertex2f(barX, barY);
    glVertex2f(barX + barW, barY);
    glVertex2f(barX + barW, barY + barH);
    glVertex2f(barX, barY + barH);
    glEnd();

    /* bar fill */
    glColor4f(0.0f, 1.0f, 0.5f, 0.8f);
    glBegin(GL_QUADS);
    glVertex2f(barX, barY);
    glVertex2f(barX + barW * jet.throttle, barY);
    glVertex2f(barX + barW * jet.throttle, barY + barH);
    glVertex2f(barX, barY + barH);
    glEnd();

    /* bar outline */
    glColor4f(0.0f, 1.0f, 0.5f, 0.4f);
    glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(barX, barY);
    glVertex2f(barX + barW, barY);
    glVertex2f(barX + barW, barY + barH);
    glVertex2f(barX, barY + barH);
    glEnd();

    /* Shield indicator */
    glColor4f(0.0f, 1.0f, 0.5f, 0.8f);
    drawText(WINDOW_W / 2 - 170, WINDOW_H - 30, "SHIELD", GLUT_BITMAP_HELVETICA_12);

    float shieldBarX = WINDOW_W / 2 - 180;
    float shieldBarY = WINDOW_H - 55;
    float shieldBarW = 80;
    float shieldBarH = 8;

    if (jet.shieldActive) {
        glColor4f(0.0f, 0.5f, 1.0f, 0.8f);
    } else {
        glColor4f(0.0f, 0.5f, 1.0f, 0.3f);
    }
    glBegin(GL_QUADS);
    glVertex2f(shieldBarX, shieldBarY);
    glVertex2f(shieldBarX + shieldBarW * (jet.shieldEnergy / 100.0f), shieldBarY);
    glVertex2f(shieldBarX + shieldBarW * (jet.shieldEnergy / 100.0f), shieldBarY + shieldBarH);
    glVertex2f(shieldBarX, shieldBarY + shieldBarH);
    glEnd();

    glColor4f(0.0f, 0.5f, 1.0f, 0.4f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(shieldBarX, shieldBarY);
    glVertex2f(shieldBarX + shieldBarW, shieldBarY);
    glVertex2f(shieldBarX + shieldBarW, shieldBarY + shieldBarH);
    glVertex2f(shieldBarX, shieldBarY + shieldBarH);
    glEnd();

    /* Controls hint at bottom */
    glColor4f(0.0f, 1.0f, 0.5f, 0.3f);
    drawText(WINDOW_W / 2 - 220, 20,
        "[UP] Throttle  [</>] Rotate  [Q/SPACE] Fire  [S] Shield  [P] Pause",
        GLUT_BITMAP_HELVETICA_10);

    /* Pause overlay */
    if (paused) {
        glColor4f(0.0f, 0.0f, 0.0f, 0.5f);
        glBegin(GL_QUADS);
        glVertex2f(0, 0);
        glVertex2f(WINDOW_W, 0);
        glVertex2f(WINDOW_W, WINDOW_H);
        glVertex2f(0, WINDOW_H);
        glEnd();

        glColor4f(0.0f, 1.0f, 0.5f, 1.0f);
        drawText(WINDOW_W / 2 - 40, WINDOW_H / 2, "PAUSED", GLUT_BITMAP_TIMES_ROMAN_24);
        glColor4f(0.0f, 1.0f, 0.5f, 0.5f);
        drawText(WINDOW_W / 2 - 60, WINDOW_H / 2 - 30, "Press P to resume", GLUT_BITMAP_HELVETICA_12);
    }

    /* Start screen */
    if (!gameStarted) {
        glColor4f(0.0f, 0.0f, 0.0f, 0.7f);
        glBegin(GL_QUADS);
        glVertex2f(0, 0);
        glVertex2f(WINDOW_W, 0);
        glVertex2f(WINDOW_W, WINDOW_H);
        glVertex2f(0, WINDOW_H);
        glEnd();

        glColor4f(0.0f, 1.0f, 0.5f, 1.0f);
        drawText(WINDOW_W / 2 - 70, WINDOW_H / 2 + 40, "FIGHTER JET", GLUT_BITMAP_TIMES_ROMAN_24);
        glColor4f(0.0f, 1.0f, 0.5f, 0.6f);
        drawText(WINDOW_W / 2 - 90, WINDOW_H / 2, "Press any key to start", GLUT_BITMAP_HELVETICA_12);

        glColor4f(0.0f, 1.0f, 0.5f, 0.35f);
        drawText(WINDOW_W / 2 - 100, WINDOW_H / 2 - 40, "[UP] Throttle   [LEFT/RIGHT] Rotate", GLUT_BITMAP_HELVETICA_10);
        drawText(WINDOW_W / 2 - 100, WINDOW_H / 2 - 55, "[Q/SPACE] Fire  [S] Shield  [P] Pause", GLUT_BITMAP_HELVETICA_10);
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

/* ==================== DISPLAY =============================== */

void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    glLoadIdentity();

    /* Camera */
    float ox = (float)WINDOW_W / 2.0f - camX;
    float oy = (float)WINDOW_H / 2.0f - camY;

    /* Draw stars (parallax) */
    for (int i = 0; i < MAX_STARS; i++) {
        float sx = stars[i].x - camX * 0.3f;
        /* wrap stars */
        sx = fmodf(sx + 1600.0f, 1600.0f) - 400.0f;
        float sy = stars[i].y - camY * 0.3f;
        sy = fmodf(sy + 1200.0f, 1200.0f) - 200.0f;
        glColor4f(0.0f, 1.0f, 0.5f, stars[i].brightness * 0.5f);
        glPointSize(stars[i].size);
        glBegin(GL_POINTS);
        glVertex2f(sx + (float)WINDOW_W / 2.0f - 400, sy + (float)WINDOW_H / 2.0f - 300);
        glEnd();
    }

    /* Subtle grid */
    glColor4f(0.0f, 1.0f, 0.5f, 0.04f);
    glLineWidth(1.0f);
    float gridSize = 80.0f;
    for (float gx = fmodf(-camX + ox, gridSize) - gridSize; gx < WINDOW_W + gridSize; gx += gridSize) {
        glBegin(GL_LINES);
        glVertex2f(gx, 0);
        glVertex2f(gx, (float)WINDOW_H);
        glEnd();
    }
    for (float gy = fmodf(-camY + oy, gridSize) - gridSize; gy < WINDOW_H + gridSize; gy += gridSize) {
        glBegin(GL_LINES);
        glVertex2f(0, gy);
        glVertex2f((float)WINDOW_W, gy);
        glEnd();
    }

    /* Exhaust particles */
    for (int i = 0; i < MAX_EXHAUST; i++) {
        if (!exhausts[i].active) continue;
        float sx = exhausts[i].x + ox;
        float sy = exhausts[i].y + oy;
        glColor4f(1.0f, 0.4f + exhausts[i].life * 0.4f, 0.0f, exhausts[i].life * 0.5f);
        drawCircle(sx, sy, 2.0f + (1.0f - exhausts[i].life) * 3.0f, 8);
    }

    /* Targets */
    for (int i = 0; i < MAX_TARGETS; i++) {
        if (!targets[i].active) continue;
        float sx = targets[i].x + ox;
        float sy = targets[i].y + oy;
        if (sx > -60 && sx < WINDOW_W + 60 && sy > -60 && sy < WINDOW_H + 60)
            drawTarget(&targets[i], sx, sy);
    }

    /* Bullets */
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) continue;
        float sx = bullets[i].x + ox;
        float sy = bullets[i].y + oy;
        glColor4f(0.0f, 1.0f, 0.5f, 1.0f);
        drawCircle(sx, sy, 3.0f, 8);
        /* trail */
        glColor4f(0.0f, 1.0f, 0.5f, 0.3f);
        drawCircle(sx - bullets[i].vx * 0.5f, sy - bullets[i].vy * 0.5f, 2.0f, 6);
    }

    /* Explosion particles */
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) continue;
        float sx = particles[i].x + ox;
        float sy = particles[i].y + oy;
        glColor4f(particles[i].r, particles[i].g, particles[i].b, particles[i].life);
        drawCircle(sx, sy, particles[i].size * particles[i].life, 6);
    }

    /* Fighter Jet */
    float jx = jet.x + ox;
    float jy = jet.y + oy;
    drawJet(jx, jy, jet.angle);

    /* Off-screen target indicators */
    for (int i = 0; i < MAX_TARGETS; i++) {
        if (!targets[i].active) continue;
        float sx = targets[i].x + ox;
        float sy = targets[i].y + oy;
        if (sx < 0 || sx > WINDOW_W || sy < 0 || sy > WINDOW_H) {
            float ang = atan2f(targets[i].y - jet.y, targets[i].x - jet.x);
            float minDim = (WINDOW_W < WINDOW_H) ? WINDOW_W : WINDOW_H;
            float ix = WINDOW_W / 2.0f + cosf(ang) * minDim * 0.42f;
            float iy = WINDOW_H / 2.0f + sinf(ang) * minDim * 0.42f;

            if (targets[i].type == 0) glColor4f(1.0f, 0.3f, 0.3f, 0.6f);
            else if (targets[i].type == 1) glColor4f(1.0f, 0.7f, 0.0f, 0.6f);
            else glColor4f(1.0f, 0.0f, 1.0f, 0.6f);

            glPushMatrix();
            glTranslatef(ix, iy, 0);
            glRotatef(ang * 180.0f / (float)M_PI, 0, 0, 1);
            glBegin(GL_TRIANGLES);
            glVertex2f(10, 0);
            glVertex2f(-5, -5);
            glVertex2f(-5, 5);
            glEnd();
            glPopMatrix();
        }
    }

    /* HUD */
    drawHUD();

    glutSwapBuffers();
}

/* ==================== TIMER ================================= */

void timer(int value) {
    update();
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0); /* ~60 FPS */
}

/* ==================== INPUT ================================= */

void keyboard(unsigned char key, int x, int y) {
    if (!gameStarted) { gameStarted = 1; return; }

    switch (key) {
        case 'q': case 'Q': keyFire = 1; break;
        case ' ':            keyFire = 1; break;
        case 's': case 'S':  keyShield = 1; break;
        case 'p': case 'P':  paused = !paused; break;
        case 27:             exit(0); break; /* ESC */
    }
}

void keyboardUp(unsigned char key, int x, int y) {
    switch (key) {
        case 'q': case 'Q': keyFire = 0; break;
        case ' ':            keyFire = 0; break;
        case 's': case 'S':  keyShield = 0; break;
    }
}

void specialKey(int key, int x, int y) {
    if (!gameStarted) { gameStarted = 1; return; }

    switch (key) {
        case GLUT_KEY_UP:    keyUp = 1; break;
        case GLUT_KEY_DOWN:  keyDown = 1; break;
        case GLUT_KEY_LEFT:  keyLeft = 1; break;
        case GLUT_KEY_RIGHT: keyRight = 1; break;
    }
}

void specialKeyUp(int key, int x, int y) {
    switch (key) {
        case GLUT_KEY_UP:    keyUp = 0; break;
        case GLUT_KEY_DOWN:  keyDown = 0; break;
        case GLUT_KEY_LEFT:  keyLeft = 0; break;
        case GLUT_KEY_RIGHT: keyRight = 0; break;
    }
}

/* ==================== MAIN ================================== */

int main(int argc, char **argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(WINDOW_W, WINDOW_H);
    glutInitWindowPosition(100, 50);
    glutCreateWindow("FIGHTER JET - OpenGL Simulation");

    /* OpenGL setup */
    glClearColor(0.01f, 0.04f, 0.02f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_POINT_SMOOTH);
    glHint(GL_POINT_SMOOTH_HINT, GL_NICEST);

    /* Orthographic projection */
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WINDOW_W, 0, WINDOW_H);
    glMatrixMode(GL_MODELVIEW);

    /* Initialize game */
    initGame();

    /* Callbacks */
    glutDisplayFunc(display);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutSpecialFunc(specialKey);
    glutSpecialUpFunc(specialKeyUp);
    glutTimerFunc(16, timer, 0);

    /* Prevent key repeat for smooth controls */
    glutSetKeyRepeat(GLUT_KEY_REPEAT_OFF);

    printf("========================================\n");
    printf("   FIGHTER JET - OpenGL Simulation\n");
    printf("========================================\n");
    printf("  Controls:\n");
    printf("    UP Arrow     - Throttle\n");
    printf("    LEFT/RIGHT   - Rotate\n");
    printf("    Q / SPACE    - Fire\n");
    printf("    S            - Shield\n");
    printf("    P            - Pause\n");
    printf("    ESC          - Exit\n");
    printf("========================================\n");
    printf("  Press any key to start!\n");
    printf("========================================\n");

    glutMainLoop();
    return 0;
}
