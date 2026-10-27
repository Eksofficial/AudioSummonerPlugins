#include "ItsComingEditor.h"

using namespace itc;
using sk::cantrip::rgb;

namespace
{
    void comingPalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff0c0a10); P.edge = juce::Colour (0xff3b2f45); P.gold = juce::Colour (0xffb89a6a);
        P.ink = juce::Colour (0xffe9e2ec); P.dim = juce::Colour (0xff8a7f92); P.well = juce::Colour (0xff050407);
        P.btn = juce::Colour (0xff1a0f12); P.btnInk = juce::Colour (0xffe94a3a);
    }
    juce::Colour mul (uint32_t c, float k)
    {
        const juce::Colour col (c);
        k = juce::jlimit (0.0f, 1.2f, k);
        return juce::Colour::fromFloatRGBA (juce::jmin (1.0f, col.getFloatRed() * k), juce::jmin (1.0f, col.getFloatGreen() * k), juce::jmin (1.0f, col.getFloatBlue() * k), 1.0f);
    }
}

juce::AudioProcessorEditor* ItsComingTraits::createEditor (sk::SkProcessorBase& p)
{
    comingPalette();
    return sk::cantrip::makeEditor<ItsComingEditor> (static_cast<ItsComingProcessor&> (p));
}

//==============================================================================
Labyrinth::Labyrinth (ItsComingProcessor& p) : Scene (p), typed (p)
{
    // stone textures: cellar (brown), catacomb (grey), abyss (blue-black)
    const uint32_t base[3][3] = { { 0x6a5644, 0x7a6450, 0x56463a }, { 0x6a6a70, 0x7a7a82, 0x56565c }, { 0x34384a, 0x3e4458, 0x2a2e3c } };
    juce::Random r (5);
    for (int m = 0; m < 3; ++m)
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
            {
                const int row = y / 4, off = (row % 2) * 4;
                const bool mortar = (y % 4 == 0) || ((x + off) % 8 == 0);
                const float n = r.nextFloat();
                uint32_t c = mortar ? rgb (0x1a1614) : rgb (base[m][n < 0.2f ? 2 : n < 0.85f ? 0 : 1]);
                if (! mortar && (x + off) % 8 == 1) c = rgb (base[m][1]);
                tex[(size_t) m][(size_t) (y * 16 + x)] = c;
            }
    using sk::cantrip::makeSprite;
    skelSpr = makeSprite ({ "....BBBB....", "...BBBBBB...", "...BeBBeB...", "...BBBBBB...", "....BkkB....", ".....BB.....",
                            "..BBBBBBBB..", ".B.B.BB.B.B.", "B..BBBBBB..B", "B...B..B...B", "B..BBBBBB..B", "b....BB....b",
                            ".....BB.....", "...BBBBBB...", "...B....B...", "...B....B...", "...B....B...", "..BB....BB.." },
                          { { 'B', rgb (0xe6dcc4) }, { 'b', rgb (0xb8ae98) }, { 'e', rgb (0x1a0e0a) }, { 'k', rgb (0x5a4a3a) } });
    knightSpr = makeSprite ({ "...HHHHHH...", "..HHHHHHHH..", "..HHeHHeHH..", "...BBBBBB...", "....BkkB....", ".....BB.....",
                              ".HHHHHHHHHH.", "HH.HHHHHH.HH", "H..HHHHHH..H", "B...HHHH...B", "B..BBBBBB..B", "b....BB....b",
                              ".....BB.....", "...BBBBBB...", "...B....B...", "...H....H...", "...H....H...", "..HH....HH.." },
                            { { 'B', rgb (0xe6dcc4) }, { 'b', rgb (0xb8ae98) }, { 'e', rgb (0xff3a2a) }, { 'k', rgb (0x5a4a3a) }, { 'H', rgb (0x6a7078) } });
    best = juce::jmax (1, (int) p.state->state.getProperty ("crawlBest", 1));
}

void Labyrinth::buildMaze (int seed)
{
    grid.assign ((size_t) (N * N), 1);
    juce::Random r (seed * 31 + 7);
    std::vector<std::pair<int, int>> stack { { 1, 1 } };
    grid[(size_t) (1 * N + 1)] = 0;
    while (! stack.empty())
    {
        const auto [cx, cy] = stack.back();
        int dirs[4] = { 0, 1, 2, 3 };
        for (int i = 3; i > 0; --i) std::swap (dirs[i], dirs[r.nextInt (i + 1)]);
        bool moved = false;
        for (int d : dirs)
        {
            const int dx = d == 0 ? 2 : d == 1 ? -2 : 0, dy = d == 2 ? 2 : d == 3 ? -2 : 0;
            const int nx = cx + dx, ny = cy + dy;
            if (nx <= 0 || ny <= 0 || nx >= N - 1 || ny >= N - 1 || grid[(size_t) (ny * N + nx)] == 0) continue;
            grid[(size_t) ((cy + dy / 2) * N + cx + dx / 2)] = 0;
            grid[(size_t) (ny * N + nx)] = 0;
            stack.push_back ({ nx, ny });
            moved = true;
            break;
        }
        if (! moved) stack.pop_back();
    }
    for (int k = 0; k < 30; ++k)   // a few loops, so it can come from anywhere
    {
        const int x = 1 + r.nextInt (N - 2), y = 1 + r.nextInt (N - 2);
        if (x % 2 != y % 2) grid[(size_t) (y * N + x)] = 0;
    }
    camX = 1.5f; camY = 1.5f; cellX = 1; cellY = 1; prevX = 1; prevY = 1;
    pickNext();
    ang = angTarget;
}

void Labyrinth::pickNext()
{
    struct D { int x, y; };
    std::vector<D> options;
    const int dx = cellX - prevX, dy = cellY - prevY;
    for (auto d : { D { 1, 0 }, D { -1, 0 }, D { 0, 1 }, D { 0, -1 } })
        if (! wall (cellX + d.x, cellY + d.y) && ! (cellX + d.x == prevX && cellY + d.y == prevY)) options.push_back (d);
    if (options.empty()) { nextX = prevX; nextY = prevY; }
    else
    {
        D pick = options[(size_t) rnd.nextInt ((int) options.size())];
        for (auto& o : options) if (o.x == dx && o.y == dy && rnd.nextFloat() < 0.6f) pick = o;   // usually straight on
        nextX = cellX + pick.x; nextY = cellY + pick.y;
    }
    angTarget = std::atan2 ((float) (nextY - cellY), (float) (nextX - cellX));
}

void Labyrinth::update (float dt)
{
    typed.copyView (view);
    if (crawling()) updateCrawl (dt);
    const int m = juce::jlimit (0, 2, (int) std::lround (param (pMaze)));
    if (m != maze) { maze = m; buildMaze (m); }
    if (view.catching && scareFlash <= 0.0f && view.sinceScare < 1.0f) scareFlash = 1.1f;
    scareFlash = juce::jmax (0.0f, scareFlash - dt);

    // walk on (faster when it's near), turning at corners
    float da = angTarget - ang;
    while (da > juce::MathConstants<float>::pi) da -= juce::MathConstants<float>::twoPi;
    while (da < -juce::MathConstants<float>::pi) da += juce::MathConstants<float>::twoPi;
    ang += da * juce::jmin (1.0f, dt * 3.0f);
    if (view.hidden || view.catching) return;
    // in the crawl you stop to fight whatever is in front of you
    if (crawling())
    {
        if (caughtT > 0.0f) return;
        for (auto& sk0 : skels) if (sk0.dying < 0.0f && sk0.d < 4.0f) return;
    }
    if (std::abs (da) < 0.25f)
    {
        const float sp = 0.55f * (1.0f + view.closeness * 0.9f);
        const float tx = nextX + 0.5f, ty = nextY + 0.5f;
        const float ex = tx - camX, ey = ty - camY, d = std::hypot (ex, ey);
        if (d < sp * dt) { camX = tx; camY = ty; prevX = cellX; prevY = cellY; cellX = nextX; cellY = nextY; pickNext(); }
        else { camX += ex / d * sp * dt; camY += ey / d * sp * dt; bob += dt * sp * 9.0f; }
    }
}

void Labyrinth::render (sk::cantrip::Pix& px)
{
    const float t = (float) time;
    const int m = juce::jlimit (0, 2, maze);
    const float flick = 0.92f + 0.05f * std::sin (t * 11.0f) + 0.03f * std::sin (t * 23.0f);
    const float close = view.closeness;
    const int horizon = H / 2 + (int) std::lround (std::sin (bob) * 1.2f) + (shake > 0.0f ? rnd.nextInt (3) - 1 : 0);
    const float dirX = std::cos (ang), dirY = std::sin (ang), plX = -dirY * 0.66f, plY = dirX * 0.66f;
    std::array<float, W> zbuf {};
    const uint32_t floorC[3] = { 0x4a3c30, 0x4a4a50, 0x262a36 }, ceilC[3] = { 0x241c16, 0x222226, 0x101218 };

    // floor and ceiling
    for (int y = 0; y < H; ++y)
    {
        const int p = y - horizon;
        if (p == 0) { for (int x = 0; x < W; ++x) px.set (x, y, rgb (0x000000)); continue; }
        const float rowDist = (0.5f * H) / std::abs ((float) p);
        const float L = juce::jlimit (0.0f, 1.0f, 1.1f / (1.0f + rowDist * rowDist * 0.45f)) * flick;
        const float lx0 = dirX - plX, ly0 = dirY - plY, lx1 = dirX + plX, ly1 = dirY + plY;
        float fx = camX + rowDist * lx0, fy = camY + rowDist * ly0;
        const float sx = rowDist * (lx1 - lx0) / W, sy = rowDist * (ly1 - ly0) / W;
        for (int x = 0; x < W; ++x)
        {
            const int tx = (int) (16.0f * (fx - std::floor (fx))) & 15, ty = (int) (16.0f * (fy - std::floor (fy))) & 15;
            const bool joint = tx == 0 || ty == 0;
            const uint32_t c = p > 0 ? (joint ? 0x1a1614 : floorC[m]) : ceilC[m];
            px.set (x, y, mul (rgb (c), L * (p > 0 ? 0.85f : 0.55f)).getARGB());
            fx += sx; fy += sy;
        }
    }
    // walls (DDA)
    for (int x = 0; x < W; ++x)
    {
        const float cam = 2.0f * x / W - 1.0f;
        const float rx = dirX + plX * cam, ry = dirY + plY * cam;
        int mx = (int) camX, my = (int) camY;
        const float ddx = std::abs (1.0f / (rx == 0.0f ? 1e-6f : rx)), ddy = std::abs (1.0f / (ry == 0.0f ? 1e-6f : ry));
        int stepX, stepY;
        float sdx, sdy;
        if (rx < 0) { stepX = -1; sdx = (camX - mx) * ddx; } else { stepX = 1; sdx = (mx + 1.0f - camX) * ddx; }
        if (ry < 0) { stepY = -1; sdy = (camY - my) * ddy; } else { stepY = 1; sdy = (my + 1.0f - camY) * ddy; }
        int side = 0;
        for (int k = 0; k < 64; ++k)
        {
            if (sdx < sdy) { sdx += ddx; mx += stepX; side = 0; } else { sdy += ddy; my += stepY; side = 1; }
            if (wall (mx, my)) break;
        }
        const float perp = juce::jmax (0.05f, side == 0 ? sdx - ddx : sdy - ddy);
        zbuf[(size_t) x] = perp;
        zbufLast[(size_t) x] = perp;
        const int lh = (int) (H / perp);
        const int y0 = juce::jmax (0, horizon - lh / 2), y1 = juce::jmin (H - 1, horizon + lh / 2);
        float wx = side == 0 ? camY + perp * ry : camX + perp * rx;
        wx -= std::floor (wx);
        const int tx = juce::jlimit (0, 15, (int) (wx * 16.0f));
        const float L = juce::jlimit (0.0f, 1.0f, 1.25f / (1.0f + perp * perp * 0.45f)) * flick * (side == 1 ? 0.75f : 1.0f);
        for (int y = y0; y <= y1; ++y)
        {
            const int ty = juce::jlimit (0, 15, (int) ((y - (horizon - lh / 2)) * 16 / juce::jmax (1, lh)));
            px.set (x, y, mul (tex[(size_t) m][(size_t) (ty * 16 + tx)], L).getARGB());
        }
    }

    // the skeletons, back to front, lit by your light
    if (crawling())
    {
        std::vector<const Skel*> order;
        for (auto& sk0 : skels) order.push_back (&sk0);
        std::sort (order.begin(), order.end(), [] (const Skel* a, const Skel* b) { return a->d > b->d; });
        for (auto* sp : order)
        {
            const auto r = skelRect (*sp, horizon);
            const auto& spr = sp->knight ? knightSpr : skelSpr;
            const float L = juce::jlimit (0.0f, 1.0f, 1.3f / (1.0f + sp->d * sp->d * 0.4f)) * flick;
            const float fall = sp->dying >= 0.0f ? juce::jlimit (0.0f, 1.0f, sp->dying / 0.5f) : 0.0f;   // it collapses
            const bool raise = sp->dying < 0.0f && sp->d <= 1.0f && sp->cd < 0.35f;                     // about to strike
            for (int y = 0; y < r.getHeight(); ++y)
            {
                const int sy = y * spr.h / juce::jmax (1, r.getHeight());
                const int py = r.getY() + y + (int) (fall * (float) r.getHeight() * 0.6f * (float) y / (float) r.getHeight());
                for (int x = 0; x < r.getWidth(); ++x)
                {
                    const int px0 = r.getX() + x;
                    if (! juce::isPositiveAndBelow (px0, W) || zbuf[(size_t) px0] < sp->d) continue;
                    const int sx = x * spr.w / juce::jmax (1, r.getWidth());
                    if (raise && sy >= 6 && sy <= 9 && sx >= 9) continue;   // the arm goes up...
                    const uint32_t c = spr.px[(size_t) (sy * spr.w + sx)];
                    if (c == 0u) continue;
                    if (sp->flash > 0.0f) px.set (px0, py, rgb (0xffffff));
                    else px.set (px0, py, mul (c, L * (1.0f - 0.6f * fall)).getARGB());
                }
            }
            if (raise)   // ...holding a rusty blade
                for (int k = 0; k < r.getHeight() / 3; ++k) px.set (r.getRight() - 1 + k / 3, r.getY() + r.getHeight() / 4 - k, mul (0x9aa0a8, L).getARGB());
            if (sp->dying < 0.0f && sp->hp < sp->maxHp && sp->d < 4.0f)
            {
                px.rect (r.getX(), r.getY() - 3, r.getWidth(), 1, rgb (0x3a1010));
                px.rect (r.getX(), r.getY() - 3, (int) ((float) r.getWidth() * sp->hp / sp->maxHp), 1, rgb (0xe83a2a));
            }
        }
    }

    // it, when it's ahead of you and in sight
    if (view.front && view.dist < 0.97f && ! view.catching)
    {
        const float depth = juce::jmax (0.25f, view.metres / 3.0f);
        const int sxc = W / 2 + (int) (std::tan (view.az) * W * 0.5f / 0.66f);
        const int h = (int) (H / depth * 0.95f), w = juce::jmax (3, h / 3);
        const bool visible = juce::isPositiveAndBelow (sxc, W) && zbuf[(size_t) sxc] > depth;
        if (visible)
        {
            const float a = juce::jlimit (0.0f, 1.0f, 1.4f - depth * 0.25f);
            for (int y = horizon - h / 2; y < horizon + h / 2; ++y)
                for (int x = sxc - w / 2; x <= sxc + w / 2; ++x)
                {
                    const float u = std::abs ((float) (x - sxc)) / (w * 0.5f + 0.01f);
                    if (u < 1.0f - 0.2f * (y < horizon - h / 3 ? 1.0f : 0.0f)) px.shade (x, y, a * 0.95f);
                }
            const int ey = horizon - h / 3, eg = juce::jmax (1, w / 4);
            if ((int) (t * 7.0f) % 23 != 0)   // it blinks
                for (int k : { -1, 1 })
                {
                    const int ex = sxc + k * eg;
                    const int es = juce::jmax (1, h / 40);
                    for (int yy = -es * 2; yy <= es * 2; ++yy) for (int xx = -es * 3; xx <= es * 3; ++xx) px.blend (ex + xx, ey + yy, juce::Colour (0xffff2a1a), 0.12f);
                    px.rect (ex - es / 2, ey - es / 2, juce::jmax (1, es), juce::jmax (1, es), rgb (0xff3a2a));
                }
        }
    }

    // your sword
    if (crawling() && caughtT <= 0.0f && ! view.hidden)
    {
        const float k = swingT > 0.0f ? 1.0f - swingT / 0.22f : -1.0f;   // a swing, right to left across the screen
        const float a = k < 0.0f ? -0.5f : -0.5f - 1.9f * std::sin (k * juce::MathConstants<float>::pi * 0.5f);
        const float bx = (float) W - 46.0f + (k < 0.0f ? 0.0f : -60.0f * k), by = (float) H + 4.0f + std::sin (bob) * 1.5f;
        const float len = 70.0f;
        for (int i = 0; i < (int) len; ++i)
        {
            const float u = (float) i / len;
            const int x = (int) (bx + std::sin (a) * (float) i), y = (int) (by - std::cos (a) * (float) i);
            if (u < 0.18f) { px.rect (x - 1, y, 3, 1, rgb (0x5a3a22)); continue; }          // the grip
            if (u < 0.22f) { px.rect (x - 6, y, 13, 2, rgb (0xb89a6a)); continue; }         // the guard
            px.set (x, y, rgb (0xdfe6ee)); px.set (x + 1, y, rgb (0x9aa6b2)); px.set (x - 1, y, rgb (0xc8d0d8));
        }
        if (k >= 0.0f && k < 0.8f)   // the swing's smear
            for (int i = 0; i < 26; ++i)
            {
                const float aa = a + 0.08f * (float) i;
                px.blend ((int) (bx + std::sin (aa) * len * 0.9f), (int) (by - std::cos (aa) * len * 0.9f), juce::Colour (0xffdfe6ee), 0.5f * (1.0f - (float) i / 26.0f));
            }
    }

    // darkness closing in: tunnel vision as it nears
    const float rad = 1.05f - 0.45f * close;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float v = std::hypot ((x - W * 0.5f) / (W * 0.5f), (y - H * 0.5f) / (H * 0.55f));
            if (v > rad * 0.6f) px.shade (x, y, juce::jmin (0.95f, (v - rad * 0.6f) * 2.2f));
        }
    if (view.hidden)
    {
        px.blendRect (0, 0, W, H, juce::Colours::black, 0.7f);
        px.text ("HOLD YOUR BREATH", W / 2 - 48, 20, rgb (0x8a7f92), 0u);
        if (close > 0.5f)   // it passes by
        {
            const int ex = (int) (std::fmod (t * 30.0f, (float) W + 40.0f)) - 20;
            px.rect (ex, 60, 1, 1, rgb (0xff3a2a)); px.rect (ex + 4, 60, 1, 1, rgb (0xff3a2a));
        }
    }
    // caught
    if (scareFlash > 0.0f)
    {
        px.fill (rgb (0x000000));
        if (scareFlash > 0.75f)
        {
            for (int k : { -1, 1 })
            {
                const int ex = W / 2 + k * 40;
                for (int y = -10; y <= 10; ++y) for (int x = -16; x <= 16; ++x) if (x * x / 256.0f + y * y / 100.0f < 1.0f) px.set (ex + x, 44 + y, rgb (0xd81a10));
                px.rect (ex - 2, 40, 4, 8, rgb (0xfff0d0));
            }
            for (int x = -70; x <= 70; ++x)
            {
                const int y = 92 + (int) (std::abs (x) * 0.15f);
                px.rect (W / 2 + x, y, 1, 3, rgb (0x2a0000));
                if (x % 7 == 0) { px.rect (W / 2 + x, y - 6, 3, 7, rgb (0xe8e0d0)); px.rect (W / 2 + x + 3, y + 2, 2, 6, rgb (0xe8e0d0)); }
            }
        }
    }
    else if (view.sinceScare < 2.2f) px.fill (rgb (0x000000));

    if (hurtFlash > 0.0f) px.blendRect (0, 0, W, H, juce::Colour (0xffc01a10), juce::jmin (0.4f, hurtFlash * 1.2f));

    // the crawl's HUD: how close it is, the depth, your breath
    if (crawling())
    {
        const int bw = 80, bx = W / 2 - bw / 2;
        px.rect (bx - 1, 3, bw + 2, 5, rgb (0x2a1418));
        const int fillW = (int) ((float) bw * (1.0f - entity));
        px.rect (bx, 4, fillW, 3, (1.0f - entity) > 0.7f && (int) (t * 6.0f) % 2 ? rgb (0xff5a4a) : rgb (0xb0302a));
        px.text ("IT", bx - 14, 2, rgb (0xb0302a));
        px.text ("DEPTH " + juce::String (depthLvl), 4, 2, rgb (0xb89a6a));
        const juce::String k = juce::String (kills);
        px.text (k, W - 4 - k.length() * 6, 2, rgb (0xe6dcc4));
        if (breath < 0.999f || view.hidden)
        {
            px.rect (bx, 10, bw, 2, rgb (0x101828));
            px.rect (bx, 10, (int) ((float) bw * breath), 2, breath < 0.25f ? rgb (0xe94a3a) : rgb (0x6aa8ff));
        }
        if (msgT > 0.0f) px.text (msg, W / 2 - msg.length() * 3, 30, msgC);
        if (kills == 0 && depthLvl == 1 && entity > 0.9f && ! view.hidden) px.text ("CLICK TO SWING", W / 2 - 42, 40, rgb (0x8a7f92));
    }

    // your heart
    const bool beat = view.sinceBeat < 0.12f;
    const int hs = beat ? 2 : 1;
    const char* heart[6] = { ".XX.XX.", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..." };
    for (int j = 0; j < 6; ++j) for (int i = 0; i < 7; ++i) if (heart[j][i] == 'X') px.rect (6 + i * hs - (hs - 1) * 3, H - 16 + j * hs - (hs - 1) * 3, hs, hs, beat ? rgb (0xff5a4a) : rgb (0xb0302a));
    px.text (juce::String ((int) view.heartRate), 22, H - 14, rgb (0xb0302a));
}

//==============================================================================
// The crawl

void Labyrinth::restartRun()
{
    skels.clear();
    depthLvl = 1; kills = 0; waveKills = 0;
    entity = 1.0f; breath = 1.0f; spawnT = 2.5f; passed = false;
    if (param (pHide) > 0.5f) typed.setParamFromUi (pHide, 0.0f);
}

void Labyrinth::spawn()
{
    int alive = 0;
    for (auto& s : skels) if (s.dying < 0.0f) ++alive;
    if (alive >= juce::jmin (4, 1 + depthLvl / 2)) return;
    Skel s;
    s.d = 4.5f + rnd.nextFloat() * 2.0f;
    s.x = (rnd.nextFloat() - 0.5f) * 0.5f;
    s.knight = depthLvl >= 4 && rnd.nextFloat() < 0.12f + 0.03f * (float) depthLvl;
    s.maxHp = s.hp = (float) (2 + (int) (depthLvl * 0.6f)) * (s.knight ? 2.0f : 1.0f);
    s.speed = (0.9f + 0.08f * (float) depthLvl) * (s.knight ? 0.8f : 1.0f) * (0.85f + 0.3f * rnd.nextFloat());
    s.cd = 1.0f;
    skels.push_back (s);
}

void Labyrinth::hit (Skel& s, bool crit)
{
    s.hp -= crit ? 2.0f : 1.0f;
    s.flash = 0.15f;
    s.d += 0.25f;   // knocked back
    const bool dead = s.hp <= 0.0f;
    typed.postEvent (evHit, juce::jlimit (-1.0f, 1.0f, s.x * 2.0f), dead ? 1.0f : 0.0f, juce::jlimit (0.0f, 1.0f, s.maxHp / 12.0f));
    if (crit) say ("CRITICAL!", rgb (0xffd04a));
    if (! dead) return;
    s.dying = 0.0f;
    ++kills; ++waveKills;
    // every kill pushes it back (a little less the deeper you are)
    entity = juce::jmin (1.0f, entity + 0.06f + 0.06f / (1.0f + 0.25f * (float) depthLvl) + (s.knight ? 0.08f : 0.0f));
    if (waveKills >= 5 + depthLvl)
    {
        ++depthLvl; waveKills = 0;
        best = juce::jmax (best, depthLvl);
        say ("DEEPER... " + juce::String (depthLvl), rgb (0xb89a6a));
    }
}

void Labyrinth::updateCrawl (float dt)
{
    const bool hiding = param (pHide) > 0.5f;
    const float dread = param (pDread) / 100.0f;
    const bool canCatch = param (pScare) > 0.5f;

    swingT = juce::jmax (0.0f, swingT - dt);
    swingCd = juce::jmax (0.0f, swingCd - dt);
    hurtFlash = juce::jmax (0.0f, hurtFlash - dt);
    shake = juce::jmax (0.0f, shake - dt);
    msgT = juce::jmax (0.0f, msgT - dt);

    if (caughtT > 0.0f)   // it has you: then it drags you back to the start
    {
        caughtT -= dt;
        if (caughtT <= 0.0f) { restartRun(); say ("YOU WAKE IN THE DARK", rgb (0x8a7f92)); }
        typed.postEvent (evCrawl, 0.0f, 0.0f);
        return;
    }

    // hiding: hold your breath. It may pass; your breath runs out.
    if (hiding)
    {
        if (! wasHiding) { hideT = 0.0f; passed = false; }
        hideT += dt;
        breath -= dt / 5.0f;
        if (! passed && entity < 0.45f && hideT > 2.5f) { passed = true; entity = juce::jmin (1.0f, entity + 0.35f); say ("IT PASSES YOU BY", rgb (0x8a7f92)); }
        if (breath <= 0.0f)
        {
            breath = 0.0f;
            typed.setParamFromUi (pHide, 0.0f);
            typed.postEvent (evGasp);
            entity = juce::jmax (0.0f, entity - 0.08f);
            say ("YOU GASP", rgb (0xe94a3a));
        }
    }
    else breath = juce::jmin (1.0f, breath + dt / 6.0f);
    wasHiding = hiding;

    // the skeletons
    int alive = 0;
    for (auto& s : skels)
    {
        s.flash = juce::jmax (0.0f, s.flash - dt);
        if (s.dying >= 0.0f) { s.dying += dt; continue; }
        ++alive;
        if (hiding) { s.d = juce::jmin (8.0f, s.d + 0.4f * dt); continue; }   // they lose you
        if (s.d > 1.0f) s.d -= s.speed * dt;
        else
        {
            s.cd -= dt;
            if (s.cd <= 0.0f)
            {
                s.cd = juce::jmax (0.6f, 1.4f - 0.05f * (float) depthLvl);
                entity = juce::jmax (0.0f, entity - (0.04f + 0.01f * (float) depthLvl));   // you stumble; it gains
                hurtFlash = 0.25f; shake = 0.2f;
                typed.postEvent (evHurt);
            }
        }
        s.rattle -= dt;
        if (s.rattle <= 0.0f) { s.rattle = 0.5f + rnd.nextFloat() * 0.5f; typed.postEvent (evRattle, juce::jlimit (-1.0f, 1.0f, s.x * 2.0f), juce::jlimit (0.0f, 1.0f, 1.0f - s.d / 8.0f)); }
    }
    skels.erase (std::remove_if (skels.begin(), skels.end(), [] (const Skel& s) { return s.dying > 0.8f; }), skels.end());

    if (! hiding)
    {
        spawnT -= dt;
        if (spawnT <= 0.0f) { spawn(); spawnT = juce::jmax (1.0f, 4.0f - 0.25f * (float) depthLvl) * (0.7f + 0.6f * rnd.nextFloat()); }
        // it gains on you, faster the deeper you are (a little slower while the way is clear)
        const float gain = (0.008f + 0.018f * dread) * (1.0f + 0.12f * (float) (depthLvl - 1)) * (alive > 0 ? 1.0f : 0.6f);
        entity -= gain * dt;
    }
    if (entity <= 0.0f)
    {
        if (canCatch)
        {
            entity = 0.0f;
            caughtT = 2.4f;
            skels.clear();
            typed.postEvent (evCaught);
        }
        else entity = 0.06f;   // Scare 0: the dread, never the catch
    }
    typed.postEvent (evCrawl, entity, hiding ? 1.0f : 0.0f);
}

juce::Rectangle<int> Labyrinth::skelRect (const Skel& s, int horizon) const
{
    const float d = juce::jmax (0.3f, s.d);
    const int h = (int) (H / d * 0.85f), w = juce::jmax (2, h * 12 / 20);
    const int cx = W / 2 + (int) (s.x / d * W * 0.5f / 0.66f);
    return { cx - w / 2, horizon + (int) (H / d * 0.5f) - h, w, h };
}

void Labyrinth::sceneDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (! crawling() || caughtT > 0.0f || param (pHide) > 0.5f || swingCd > 0.0f) return;
    swingT = 0.22f; swingCd = 0.32f;
    // what you clicked, if it's in reach; else the nearest one in reach
    Skel* target = nullptr;
    const int horizon = H / 2;
    for (auto& s : skels)
        if (s.dying < 0.0f && s.d <= 1.9f && skelRect (s, horizon).expanded (3).contains (p.toInt())) target = &s;
    if (target == nullptr)
        for (auto& s : skels)
            if (s.dying < 0.0f && s.d <= 1.6f && (target == nullptr || s.d < target->d)) target = &s;
    typed.postEvent (evSwing, target != nullptr ? juce::jlimit (-1.0f, 1.0f, target->x * 2.0f) : (p.x / W - 0.5f));
    if (target != nullptr) hit (*target, rnd.nextFloat() < 0.12f);
}

void Labyrinth::sceneMove (juce::Point<float>)
{
    setMouseCursor (crawling() ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
}

void DistanceLabel::paint (juce::Graphics& g)
{
    if (proc == nullptr) return;
    Dsp::View v;
    juce::String s = "IT IS FAR AWAY";
    if (proc->copyView (v))
    {
        if (v.catching) s = "IT HAS YOU";
        else if (v.dist < 0.97f)
        {
            const bool behind = std::abs (v.az) > 2.2f;
            s = juce::String ("IT IS ") + juce::String ((int) v.metres) + " M " + (behind ? "BEHIND" : (std::abs (v.az) < 0.6f ? "AHEAD" : (v.az > 0 ? "RIGHT" : "LEFT")));
        }
    }
    const auto& P = sk::cantrip::pal();
    g.setColour (P.edge); g.drawRect (getLocalBounds(), 1);
    sk::cantrip::drawText (g, s, (getWidth() - sk::cantrip::textWidth (s, 2)) / 2, 4, 2, v.dist < 0.4f ? juce::Colour (0xffe94a3a) : P.dim);
}

//==============================================================================
ItsComingEditor::ItsComingEditor (ItsComingProcessor& p)
    : Editor (p, { "IT'S COMING", sk::ui::Emblem::eye,
                   "Your track, deep in a labyrinth, and something hunts you, made of your own sound: its breath, its footsteps, its whispers. "
                   "You have a sword. Skeletons come out of the dark: click to swing. Every kill pushes it back, but each wave is tougher, and "
                   "while you're slow - or when they strike you - it gains (the IT bar). If it reaches you... HIDE holds your breath: they lose "
                   "you and it may pass you by, until your breath runs out. Scare at 0 keeps the dread without the catch. For a render that always "
                   "does the same thing, set Hunt to Free or every few bars; Scare Now can be automated." }),
      typed (p), labyrinth (p)
{
    setScene (labyrinth);
    bar (pDread);
    bar (pDark);
    bar (pMaze);
    hideButton = &button ("HIDE", [this] { typed.setParamFromUi (pHide, typed.getParam (pHide) > 0.5f ? 0.0f : 1.0f); });
    distance.proc = &typed;
    placeUnder (distance);
    setting (pScare);
    setting (pCycle);
    setting (pEntity);
    setting (pFight);
    setting (pHeart);
    setting (pMix);
    setting (pOutput);
    setting (pCeiling);
    outputSettings();
    settingButton ("RESEED", [this] { typed.reroll(); });
}

void ItsComingEditor::tick()
{
    if (hideButton != nullptr) hideButton->setButtonText (typed.getParam (pHide) > 0.5f ? "STOP HIDING" : "HIDE");
}

void ItsComingEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    if (labyrinth.crawling())
    {
        left = "Depth " + juce::String (labyrinth.depthLvl) + "  -  best " + juce::String (labyrinth.best) + "  -  " + juce::String (labyrinth.kills) + " slain";
        if ((int) proc.state->state.getProperty ("crawlBest", 1) < labyrinth.best) proc.state->state.setProperty ("crawlBest", labyrinth.best, nullptr);
    }
}
