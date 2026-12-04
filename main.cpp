#include <graphics.h>
#include <windows.h>
#include <conio.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

// ================= SETTINGS =================
const int W = 1300, H = 750;
const double PI = 3.14159265358979323846;

const int BG = COLOR(5, 12, 17), PANEL = COLOR(10, 24, 30);
const int ECG_GREEN = COLOR(0, 255, 110), TXT = COLOR(190, 235, 225);

const int L = 420, R = 1240, T = 145, B = 525;
const int EW = R - L, BASE = 355;
const double SPEED = 70.0;

// ================= GLOBALS =================
int bpm = 75, page = 0, cur = 0, hist[EW];
bool paused = false, sound = true;
double beatPhase = 0.0, sweep = 0.0;

// ================= HELPERS =================
void text(int x, int y, const char* s, int c, int size = 1)
{
    setcolor(c);
    settextstyle(DEFAULT_FONT, HORIZ_DIR, size);
    outtextxy(x, y, (char*)s);
}

void panel(int x1, int y1, int x2, int y2)
{
    setfillstyle(SOLID_FILL, PANEL);
    bar(x1, y1, x2, y2);
    setcolor(COLOR(35, 80, 75));
    rectangle(x1, y1, x2, y2);
}

double gauss(double x, double c, double w, double a)
{
    double z = (x - c) / w;
    return a * exp(-0.5 * z * z);
}

// P, Q, R, S, T waves (only called once per new pixel, so it is cheap)
double ecg(double p)
{
    return gauss(p, 0.18, 0.035, 0.14) + gauss(p, 0.37, 0.012, -0.15)
         + gauss(p, 0.40, 0.009, 1.00) + gauss(p, 0.43, 0.014, -0.25)
         + gauss(p, 0.66, 0.065, 0.28);
}

// ================= UPDATE =================
DWORD WINAPI beep(LPVOID) { Beep(1000, 65); return 0; }

void update(double dt)
{
    // heartbeat (R peak at phase 0.40) + sound
    double prev = beatPhase;
    beatPhase += dt * bpm / 60.0;
    if (sound && floor(beatPhase - 0.40) > floor(prev - 0.40))
        CloseHandle(CreateThread(NULL, 0, beep, NULL, 0, NULL));

    // ECG sweep
    sweep += SPEED * dt;
    int n = (int)sweep;
    sweep -= n;
    if (n > EW) n = EW;

    for (int i = 0; i < n; i++)
    {
        cur = (cur + 1) % EW;
        double ph = beatPhase - (n - 1 - i) / SPEED * bpm / 60.0;
        hist[cur] = BASE - (int)(ecg(ph - floor(ph)) * 130.0);
    }
}

void drawWave()
{
    for (int i = 1; i < EW; i++)
    {
        int d = (i - cur + EW) % EW;                 // gap around the cursor
        if (d <= 1 || d >= EW - 11) continue;

        setcolor(COLOR(0, 70, 35));                  // glow
        line(L + i - 1, hist[i - 1] - 2, L + i, hist[i] - 2);
        line(L + i - 1, hist[i - 1] + 2, L + i, hist[i] + 2);
        setcolor(ECG_GREEN);                             // signal
        line(L + i - 1, hist[i - 1], L + i, hist[i]);
    }

    setcolor(COLOR(0, 145, 75));
    line(L + cur, T, L + cur, B);
    setfillstyle(SOLID_FILL, WHITE);
    fillellipse(L + cur, hist[cur], 4, 4);
}

// ================= 3D HEART =================
// The surface is sampled densely ONE time into "cache" (with a depth test).
// Every frame the cache is only resized. dep == 0 means "empty pixel".
const int TW = 224, TH = 238;
const double CS = 6.5;                  // scale of the cached image

int cache[TW * TH];
double dep[TW * TH];

void rot(double &x, double &y, double &z)
{
    double cy = cos(-0.28), sy = sin(-0.28), cx = cos(0.10), sx = sin(0.10);
    double z1 = -x * sy + z * cy, x1 = x * cy + z * sy, y1 = y * cx - z1 * sx;
    z = y * sx + z1 * cx;
    x = x1;
    y = y1;
}

int cl(double v) { return v < 0 ? 0 : v > 255 ? 255 : (int)v; }

void buildHeart()
{
    const int COLS = 1600, ROWS = 500;
    const double thick = 8.5;

    double lx = -0.45, ly = 0.55, lz = 1.0, n = sqrt(lx * lx + ly * ly + lz * lz);
    lx /= n; ly /= n; lz /= n;                            // light direction
    double hx = lx, hy = ly, hz = lz + 1.0;
    n = sqrt(hx * hx + hy * hy + hz * hz);
    hx /= n; hy /= n; hz /= n;                            // halfway (shine)

    for (int col = 0; col < COLS; col++)
    {
        double t = 2.0 * PI * col / COLS, s = sin(t), c = cos(t);
        double x = 16.0 * s * s * s;
        double y = 13.0 * c - 5.0 * cos(2 * t) - 2.0 * cos(3 * t) - cos(4 * t) + 2.0;

        double u = fabs(s) < 1e-9 ? t + 0.015 : t;        // avoid the cusp
        double dx = 48.0 * sin(u) * sin(u) * cos(u);
        double dy = -13.0 * sin(u) + 10.0 * sin(2 * u) + 6.0 * sin(3 * u) + 4.0 * sin(4 * u);

        for (int row = 0; row <= ROWS; row++)
        {
            double lat = -PI / 2.0 + PI * row / ROWS;
            double rad = cos(lat), depth = sin(lat);

            double nx = -thick * dy * rad, ny = thick * dx * rad, nz = (dx * y - dy * x) * depth;
            rot(nx, ny, nz);
            n = sqrt(nx * nx + ny * ny + nz * nz);
            if (n == 0) continue;

            double px = x * rad, py = y * rad, pz = thick * depth;
            rot(px, py, pz);

            int sx = (int)floor(TW / 2 + px * CS), sy = (int)floor(TH / 2 - py * CS);
            if (sx < 0 || sx >= TW || sy < 0 || sy >= TH) continue;

            int i = sy * TW + sx;
            if (pz + 100 <= dep[i]) continue;             // +100 keeps depth > 0
            dep[i] = pz + 100;

            double d = (nx * lx + ny * ly + nz * lz) / n;
            double sh = (nx * hx + ny * hy + nz * hz) / n;
            if (d < 0) d = 0;
            sh = sh < 0 ? 0 : pow(sh, 36.0);

            cache[i] = COLOR(cl(67.5 + 165.0 * d + 55.0 * sh),
                             cl( 5.5 +  27.0 * d + 95.0 * sh),
                             cl(19.5 +  28.0 * d + 85.0 * sh));
        }
    }
}

void drawHeart(int cx, int cy, double scale)
{
    double k = CS / scale;               // cache pixels per screen pixel
    int rx = (int)(TW / 2 / k) + 1, ry = (int)(TH / 2 / k) + 1;

    for (int dy = -ry; dy <= ry; dy++)
        for (int dx = -rx; dx <= rx; dx++)
        {
            int sx = (int)(TW / 2 + dx * k), sy = (int)(TH / 2 + dy * k);
            if (sx < 0 || sx >= TW || sy < 0 || sy >= TH) continue;
            if (dep[sy * TW + sx] > 0) putpixel(cx + dx, cy + dy, cache[sy * TW + sx]);
        }
}

// ================= DRAWING =================
// Drawn ONE time, then copied every frame
void drawStatic()
{
    text(70, 35, "ECG HEART MONITOR", ECG_GREEN, 3);
    text(72, 85, "3D Heart Animation | ECG Simulation", TXT);

    panel(40, 125, 375, 560);
    text(105, 145, "HEART ACTIVITY", TXT, 2);
    text(125, 465, "LIVE HEARTBEAT", ECG_GREEN);
    text(90, 510, "Simulated ECG Monitor", TXT);

    panel(400, 125, 1260, 560);

    for (int k = 0; k < 2; k++)                      // small grid, then big grid
    {
        int step = k ? 100 : 20;
        setcolor(k ? COLOR(30, 75, 70) : COLOR(20, 48, 45));
        for (int x = L; x <= R; x += step) line(x, T, x, B);
        for (int y = T; y <= B; y += step) line(L, y, R, y);
    }

    setcolor(COLOR(60, 110, 100));
    line(L, BASE, R, BASE);
    text(435, 160, "LEAD II - ECG", TXT);

    panel(40, 585, 1260, 705);
    text(1000, 615, "SpO2: 98%", LIGHTCYAN, 2);
    text(75, 675, "1:Normal  2:Fast  3:Slow  UP/DOWN:BPM", TXT);
    text(720, 675, "S:Sound  SPACE:Pause  ESC:Exit", TXT);
}

// Drawn every frame
void drawDynamic()
{
    char buf[64];

    drawWave();

    double ph = beatPhase - floor(beatPhase);
    drawHeart(205, 325, 5.4 + gauss(ph, 0.40, 0.045, 1.0) * 0.95
                            + 0.08 * sin(beatPhase * 2.0 * PI));

    if (sound) text(1050, 85, "SOUND: ON", ECG_GREEN);
    else       text(1050, 85, "SOUND: OFF", YELLOW);

    sprintf(buf, "HEART RATE: %d BPM", bpm);
    text(75, 615, buf, ECG_GREEN, 2);

    if (bpm < 60)       text(500, 615, "BRADYCARDIA", YELLOW, 2);
    else if (bpm > 100) text(500, 615, "TACHYCARDIA", LIGHTRED, 2);
    else                text(500, 615, "NORMAL", ECG_GREEN, 2);

    if (paused) text(550, 115, "PAUSED", YELLOW, 2);
}

// ================= KEYBOARD =================
bool handleKeyboard()
{
    if (!kbhit()) return true;
    int key = getch();

    if (key == 27) return false;
    if (key == ' ') paused = !paused;
    if (key == 's' || key == 'S') sound = !sound;
    if (key == '1') bpm = 75;
    if (key == '2') bpm = 130;
    if (key == '3') bpm = 45;

    if (key == 0 || key == 224)
    {
        int arrow = getch();
        if (arrow == 72 && bpm < 180) bpm += 5;
        if (arrow == 80 && bpm > 30)  bpm -= 5;
    }
    return true;
}

// ================= MAIN =================
int main()
{
    initwindow(W, H, "ECG Monitor - 3D Heart Animation");

    for (int i = 0; i < EW; i++) hist[i] = BASE;
    buildHeart();

    // draw the static background once and save it as an image
    setbkcolor(BG);
    cleardevice();
    drawStatic();
    void* bg = malloc(imagesize(0, 0, W - 1, H - 1));
    getimage(0, 0, W - 1, H - 1, bg);

    DWORD prev = GetTickCount();

    while (handleKeyboard())
    {
        DWORD now = GetTickCount();
        double dt = (now - prev) / 1000.0;
        prev = now;
        if (dt > 0.1) dt = 0.1;

        if (!paused) update(dt);

        setactivepage(page);
        putimage(0, 0, bg, COPY_PUT);       // replaces cleardevice + static drawing
        drawDynamic();
        setvisualpage(page);
        page = 1 - page;

        delay(16);
    }

    free(bg);
    closegraph();
    return 0;
}

