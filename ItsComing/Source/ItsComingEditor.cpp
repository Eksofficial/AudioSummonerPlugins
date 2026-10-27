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
    setInterceptsMouseClicks (false, false);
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
    const int horizon = H / 2 + (int) std::lround (std::sin (bob) * 1.2f);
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

    // your heart
    const bool beat = view.sinceBeat < 0.12f;
    const int hs = beat ? 2 : 1;
    const char* heart[6] = { ".XX.XX.", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..." };
    for (int j = 0; j < 6; ++j) for (int i = 0; i < 7; ++i) if (heart[j][i] == 'X') px.rect (6 + i * hs - (hs - 1) * 3, H - 16 + j * hs - (hs - 1) * 3, hs, hs, beat ? rgb (0xff5a4a) : rgb (0xb0302a));
    px.text (juce::String ((int) view.heartRate), 22, H - 14, rgb (0xb0302a));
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
                   "Your track, deep in a labyrinth. Something hunts you, made of your own sound: its breath, its footsteps (almost in time "
                   "with your song), its whispers. It comes in waves - closer, then away, and you never know which. Your heart hears it first. "
                   "If it catches you... Scare at 0 keeps the dread without the catch. HIDE holds your breath: it may pass you by. "
                   "Stalking can follow your song (one hunt every few bars) so a render always does the same thing, and Scare Now can be automated." }),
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
}
