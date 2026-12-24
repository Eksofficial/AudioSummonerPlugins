#pragma once

// Conclave, Legion model "Water rods": our own code, no recordings. Bronze rods of uneven length around a steel bowl with water in it.
// 14 rods, each a bar fixed at one end (1, 6.27, 17.55 times its note), the first six with a twin (the other direction the rod can bend).
// Every mode is a turning, shrinking pair of numbers, so bending its pitch never changes its energy: stable at every setting.
// The bow is a friction force with a falling curve (stick and slip), worked out against the rod it rides on in every sample. Its rosin is uneven: the grip
// chatters, lets go and catches again, and what slips is heard as a scrape.
// The bowl has ten tones of its own, at the same place for every key, like the body of a violin: rods, bow and mallet set them ringing, water pulls them down.
// The main voice is smooth: a wet finger's steady tone drives all rods at once, and as the water moves them they drift in and out of tune with it, so they swell
// and fade by themselves. Two more tones wander slowly over the neighbouring rods.
// Dials: harmonics = Water, timbre = Touch (mallet, smooth and dark, smooth and full, at the end the rough bow and its scream), morph = Rods (even to ragged). accent = pressure.
// Runs at 48 kHz, like every Legion model.

#include "legion/engine/engine.h"
#include <algorithm>
#include <cmath>

namespace cnc
{
    class WaterRodsEngine : public legion::Engine
    {
    public:
        static constexpr int kRods = 14, kTwins = 6, kModes = 3 * kRods + kTwins, kBowl = 10;    // modes: rod r, partial k at k * kRods + r; then the twins

        void Init (legion_util::BufferAllocator*) override { post_processing_settings.resting_twist = 0.5f; }
        void LoadUserData (const uint8_t*) override {}
        void Reset() override
        {
            for (int m = 0; m < kModes; ++m) re[m] = im[m] = cr[m] = ci[m] = leak[m] = take[m] = other[m] = 0; for (int b = 0; b < kBowl; ++b) bRe[b] = bIm[b] = bC[b] = bS[b] = bIn[b] = bGl[b] = 0; for (float& x : bHold) x = 1; rosin = rosinTo = 1; rosinLeft = 0; hiss = 0; sing = body = glass = 0; for (int o = 0; o < 3; ++o) { phase[o] = low1[o] = low2[o] = life[o] = lifeStep[o] = 0; goal[o] = 0; }
            for (float& x : hold) x = 1; begun = caught = touched = false; bowOn = 0; wait = 0; pulse = pulseLen = jerk = jerkLen = 0; jumpLeft = 0; bowRod = 0; bowPart = 0; for (int k = 0; k < 3; ++k) grip[k] = 0; noise = 0; ripple = rippleTo = 0; rippleLeft = 0;
        }

        void Render (const legion::EngineParameters& p, float* out, float* aux, size_t size, bool* enveloped) override
        {
            *enveloped = true;
            const float water = unit (p.harmonics), bowDial = unit (p.timbre), ragged = unit (p.morph), press = unit (p.accent * 1.45f);
            const float bow = smooth ((bowDial - 0.74f) / 0.14f), mallet = 1 - smooth ((bowDial - 0.03f) / 0.2f), scream = smooth ((bowDial - 0.82f) / 0.18f), touch = smooth ((bowDial - 0.02f) / 0.14f) * (1 - 0.75f * bow), full = unit (bowDial / 0.72f);
            const bool edge = (p.trigger & legion::TRIGGER_RISING_EDGE) != 0, held = (p.trigger & legion::TRIGGER_HIGH) != 0;
            if (! begun) { slosh1 = rnd(); slosh2 = rnd(); slosh3 = rnd(); for (int r = 0; r < kRods; ++r) spread[r] = rnd() - 0.5f; }
            if (edge)
            {
                const float level = begun ? 0.45f + 0.55f * press : mallet * (0.45f + 0.55f * press);
                if (level > 0.001f) { pulseLen = (int) (kRate * (0.0045f - 0.004f * press)) + 4; pulse = pulseLen; hitLevel = 1.6f * level; hard = press; }
                if (! begun) { bowPart = 0; bowRod = 0; grip[0] = 1; wait = rnd() < 0.45f - 0.3f * press ? (int) (kRate * (0.05f + 0.3f * rnd())) : 0; jumpLeft = (int) (kRate * (0.25f + rnd())); }
                begun = true;
            }

            // where the bow is: at high settings it jumps to another partial, or to another rod
            jumpLeft -= (int) size;
            if (jumpLeft <= 0)
            {
                jumpLeft = (int) (kRate * (0.12f + (1.3f - scream) * rnd()));
                if (rnd() < 0.75f * scream) { const float u = rnd(); bowPart = u < 0.55f ? 1 : u < 0.8f ? 2 : 0; bowRod = rnd() < 0.3f ? 1 + (int) (rnd() * 4.99f) : 0; }
                else { bowPart = 0; bowRod = 0; }
            }
            if (scream <= 0) { bowPart = 0; bowRod = 0; }

            // water: a slow slosh, and at high settings a quicker, random ripple
            const float dt = (float) size / kRate;
            slosh1 = frac (slosh1 + dt * (0.17f + 0.25f * water)); slosh2 = frac (slosh2 + dt * (0.43f + 0.8f * water * water)); slosh3 = frac (slosh3 + dt * 1.9f);
            rippleLeft -= (int) size; if (rippleLeft <= 0) { rippleLeft = (int) (kRate * (0.07f + 0.2f * rnd())); rippleTo = rnd() * 2 - 1; }
            ripple += (rippleTo - ripple) * 0.006f;
            const float depth = water > 0 ? 3.2f * water * std::sqrt (water) : 0.0f, restless = water * water;

            // the modes: frequency, decay
            const float f0 = legion::NoteToFrequency (p.note);                       // cycles a sample
            const float ring = 9.0f * legion_util::SemitonesToRatio (-0.35f * limit (p.note - 60, -36, 48));      // s, to -60 dB
            for (int r = 0; r < kRods; ++r)
            {
                const float st = r == 0 ? 0.0f : step (r) + ragged * (jit (r) + 0.3f * spread[r]);
                float bend = 0;
                if (depth > 0) bend = depth * (0.62f * wave (slosh1 + 0.035f * (float) r * water) + 0.26f * wave (slosh2 + 0.11f * (float) r) + restless * (0.5f * ripple + 0.12f * wave (slosh3 + 0.29f * (float) r)));
                const float pull = r == bowRod ? bowOn * (0.05f + 0.11f * scream) : 0.0f;        // friction drags a bowed rod flat: give it back
                const float f = f0 * legion_util::SemitonesToRatio (st + bend + pull);
                for (int k = 0; k < 4; ++k)
                {
                    if (k == 3 && r >= kTwins) break;
                    const int m = k < 3 ? k * kRods + r : 3 * kRods + r;
                    const float fm = k == 3 ? f * (1.0027f + 0.0012f * (float) r + 0.012f * water * (0.5f + 0.5f * wave (slosh2 + 0.17f * (float) r))) : f * kPartial[k];
                    if (fm > 0.42f) { cr[m] = ci[m] = re[m] = im[m] = 0; continue; }
                    const float free = ring * (k == 1 ? 0.4f : k == 2 ? 0.18f : 1.0f) * (1 - 0.45f * water * (k == 0 || k == 3 ? 0.3f : 1.0f));
                    const float t60 = free + (std::min (free, 1.5f) - free) * std::min (1.0f, sing), d = 1 - 6.9078f / (t60 * kRate);      // a finger on the glass damps it; it rings free when the finger lifts
                    cr[m] = d * hold[m] * wave (fm + 0.25f); ci[m] = d * hold[m] * wave (fm);
                }
            }
            // how a force at the bowl reaches each mode, and how each is heard
            for (int r = 0; r < kRods; ++r)
            {
                const float near = r == 0 ? 1.0f : 0.34f / (1 + 0.22f * (float) (r < 8 ? r : r - 5)) * (1 + spread[r]);
                for (int k = 0; k < 3; ++k) { const int m = k * kRods + r; leak[m] = near * (k == 0 ? 1.0f : k == 1 ? 0.45f : 0.22f); const float h = k == 0 ? 1.0f : k == 1 ? 0.55f : 0.35f; take[m] = h * (r == 0 ? 1.0f : 0.8f); other[m] = h * (r & 1 ? 1.0f : -0.55f) * (r == 0 ? 0.6f : 0.9f); }
                if (r < kTwins) { const int m = 3 * kRods + r; leak[m] = leak[r] * 0.4f; take[m] = 0.45f; other[m] = r & 1 ? -0.7f : 0.7f; }
            }

            for (int m = 0; m < kModes; ++m) reach[m] = leak[m] * (m % kRods == 0 && m < 3 * kRods ? 0.11f : 0.9f);
            // the bowl: its tones, lower with water in it and moving with it
            for (int b = 0; b < kBowl; ++b)
            {
                const float f = kBowlHz[b] / kRate * legion_util::SemitonesToRatio (-2.5f * water + 0.5f * depth * wave (slosh1 + 0.06f * (float) b) + (b & 1 ? 0.4f : -0.4f) * ragged), d = 1 - 6.9078f / (kBowlRing[b] * (1 - 0.35f * water) * kRate), h = d * bHold[b];
                bC[b] = h * wave (f + 0.25f); bS[b] = h * wave (f); bIn[b] = 2 * (1 - d);
                const float sw = 0.5f - 0.5f * wave (slosh1 * (float) (1 + b % 2) + 0.37f * (float) b); bGl[b] = bIn[b] * (b == 0 ? 0.6f : 10.0f * (0.35f + 0.65f * full)) * (0.12f + 0.88f * sw * sw);      // each tone of the bowl swells in its own time
            }

            // the smooth touch: tone 0 is the note, tones 1 and 2 wander over the neighbours; they follow half of the water, the rods all of it
            const float follow = 0.5f * depth * (0.62f * wave (slosh1) + 0.26f * wave (slosh2));
            float turn[3], much[3];
            for (int o = 0; o < 3; ++o)
            {
                if (o > 0)
                {
                    life[o] += lifeStep[o] * dt;
                    if (lifeStep[o] <= 0 || life[o] >= 1) { life[o] = touched ? 0.0f : 0.25f * (float) (o - 1); goal[o] = 1 + (int) (rnd() * 9.99f); lifeStep[o] = 1 / (3.0f + 5.0f * rnd()); }
                }
                const int g = goal[o]; const float st = g == 0 ? 0.0f : step (g) + ragged * (jit (g) + 0.3f * spread[g]);
                turn[o] = f0 * legion_util::SemitonesToRatio (st + follow + 0.04f * water * wave (slosh3 + 0.3f * (float) o));
                much[o] = o == 0 ? 1.0f : (0.25f + 0.75f * full) * 0.8f * (0.5f - 0.5f * wave (life[o] + 0.25f));
            }
            touched = true;
            const float wantTouch = held && begun ? touch * (0.55f + 0.45f * press) : 0.0f, dark = limit ((260.0f + 1500.0f * full * full + 700.0f * press) / kRate + 1.5f * f0, 0.004f, 0.2f), lp = 1 - std::exp (-6.2831853f * dark);
            const float swell = wantTouch > sing ? 1 / (kRate * (0.30f - 0.18f * press)) : 1 / (kRate * 0.35f);

            // the bow
            const float rough = bow * (0.35f + 0.25f * press + 0.4f * scream);
            const float want = held && begun ? bow : 0.0f;
            const int at[3] = { bowRod, kRods + bowRod, 2 * kRods + bowRod };
            float to[3] = { bowPart == 0 ? 1.0f : 0.06f, bowPart == 1 ? 1.0f : 0.05f + 0.13f * rough, bowPart == 2 ? 1.0f : 0.03f };
            for (int k = 0; k < 3; ++k) grip[k] += (to[k] - grip[k]) * 0.02f;
            const float speed = (0.34f + 0.4f * press) * (1 + 0.45f * scream), mus = 0.95f, mud = 0.25f, v0 = 0.32f - 0.22f * scream;
            const float theta = 6.2831853f * f0 * (bowPart == 0 ? 1.0f : bowPart == 1 ? 3.0f : 6.0f);
            float stiff = limit (theta, 0.007f, 0.06f) * (0.035f + 0.08f * press + 0.22f * scream);    // the force a sample, in the rod's speed
            const bool bowing = want > 0 || bowOn > 1.0e-4f;
            const float g2 = grip[0] * grip[0] + grip[1] * grip[1] + grip[2] * grip[2];

            const float* off = p.frequency_offset;
            for (size_t i = 0; i < size; ++i)
            {
                const float turnC = off ? wave (off[i] + 0.25f) : 1.0f, turnS = off ? wave (off[i]) : 0.0f;
                float bridge = 0;
                for (int m = 0; m < kModes; ++m) { const float a = cr[m] * re[m] - ci[m] * im[m], b = ci[m] * re[m] + cr[m] * im[m]; re[m] = a; im[m] = b; bridge += a; }
                if (off) for (int m = 0; m < kModes; ++m) { const float a = turnC * re[m] - turnS * im[m], b = turnS * re[m] + turnC * im[m]; re[m] = a; im[m] = b; }

                float force = excite ? excite[i] * 0.012f : 0.0f, knock = force * 0.6f;
                if (pulse > 0)                                                          // the mallet: a raised cosine of area 1
                {
                    --pulse; const float hit = hitLevel * (1 - wave ((float) pulse / (float) pulseLen + 0.25f)) / (float) pulseLen;
                    knock += hit * (0.28f + 0.3f * hard);
                    for (int r = 0; r < kRods; ++r) { re[r] += hit * leak[r]; re[kRods + r] += hit * leak[kRods + r] * (0.2f + 0.7f * hard); re[2 * kRods + r] += hit * leak[2 * kRods + r] * hard; }
                }
                if (force != 0) for (int m = 0; m < kModes; ++m) re[m] += force * leak[m];
                for (int m = 0; m < kModes; ++m) re[m] -= 1.2e-5f * bridge;            // the bowl takes and gives back: passive

                if (bowing)
                {
                    if (wait > 0) --wait;
                    else if (! caught) { caught = true; jerkLen = jerk = (int) limit (0.5f / f0, 48.0f, 400.0f); }      // the bow catches: a small, soft jerk
                    if (jerk > 0) { --jerk; re[at[0]] += (0.05f + 0.12f * press) * (1 - wave ((float) jerk / (float) jerkLen + 0.25f)) / (float) jerkLen; }
                    bowOn += ((wait > 0 ? 0.04f : 1.0f) * want - bowOn) * (want > bowOn ? 0.0006f : 0.0015f);
                    const float white = rnd() * 2 - 1; noise += (white - noise) * 0.2f;
                    if (--rosinLeft <= 0) { rosinLeft = (int) (kRate * (0.008f + 0.05f * rnd() * (1.3f - 0.8f * scream))); const float u = rnd(); rosinTo = u < 0.34f * rough ? 0.0f : 1 + 1.5f * rough * (rnd() - 0.35f); }
                    rosin += (rosinTo - rosin) * 0.012f;
                    const float n = stiff * bowOn * rosin * std::max (0.0f, 1 + (0.3f + 0.6f * rough) * noise);
                    float v = 0; for (int k = 0; k < 3; ++k) v += grip[k] * re[at[k]];
                    float slip = 0; const float rel = speed * std::min (1.0f, 0.3f + bowOn) - v, size_ = std::fabs (rel), K = n * g2;
                    float dv;                                                           // what the contact point's speed changes by
                    if (size_ <= K * mus) dv = rel;                                     // stick
                    else { const float B = v0 - size_ + K * mud, C = v0 * (K * mus - size_); const float x = 0.5f * (-B + std::sqrt (std::max (0.0f, B * B - 4 * C))); dv = std::copysign (size_ - x, rel); slip = std::min (1.0f, x / speed); }
                    const float each = dv / std::max (0.05f, g2);
                    for (int k = 0; k < 3; ++k) re[at[k]] += grip[k] * each;
                    hiss += (slip * bowOn * rosin * (0.012f + 0.17f * rough * (0.4f + 0.6f * press)) * (white - noise) - hiss) * 0.45f; knock += 0.05f * dv + 0.03f * hiss;
                    const float scrape = 0.02f * n * white; for (int r = 1; r < kRods; ++r) re[r] += (dv * 0.02f) * leak[r] + scrape * leak[r];    // the bowl wakes the neighbours
                }

                if (sing > 1.0e-5f || wantTouch > 0)                                      // the smooth touch
                {
                    sing += (wantTouch - sing) * swell; float push = 0;
                    for (int o = 0; o < 3; ++o)
                    {
                        phase[o] += turn[o]; if (phase[o] >= 1) phase[o] -= 1;
                        const float t = phase[o], w1 = turn[o]; float saw = 2 * t - 1; if (t < w1) { const float q = t / w1; saw -= q + q - q * q - 1; } else if (t > 1 - w1) { const float q = (t - 1) / w1; saw -= q * q + q + q + 1; }
                        low1[o] += (saw - low1[o]) * lp; low2[o] += (low1[o] - low2[o]) * lp; push += low2[o] * much[o];
                    }
                    push *= sing; const float f = push * 0.0021f; for (int m = 0; m < kModes; ++m) re[m] += f * reach[m]; glass = 0.12f * push; body = push * 0.12f;
                }
                else body = glass = 0;
                float a = body, u = 0; for (int m = 0; m < kModes; ++m) { a += re[m] * take[m]; u += re[m] * other[m]; }
                float w = 0, x = 0; const float shake = 0.75f * bridge;
                for (int b = 0; b < kBowl; ++b) { const float c = bC[b] * bRe[b] - bS[b] * bIm[b]; bIm[b] = bS[b] * bRe[b] + bC[b] * bIm[b]; bRe[b] = c + bIn[b] * shake + bGl[b] * glass + kBowlHit[b] * knock; w += bRe[b]; x += b & 1 ? bRe[b] : -bRe[b]; }
                out[i] = a + w + hiss; aux[i] = u + x + 0.7f * hiss; hiss *= bowing ? 1.0f : 0.99f;
            }
            // the bowl wakes the neighbours of a bowed rod: they swell slowly towards a share of its size
            if (bowOn > 0.05f && wait == 0)
            {
                const float big = std::sqrt (re[bowRod] * re[bowRod] + im[bowRod] * im[bowRod]) * bowOn * (0.75f + 0.6f * scream);
                for (int r = 0; r < kRods; ++r)
                {
                    if (r == bowRod || cr[r] == 0) continue;
                    const float goal = big * leak[r], e = re[r] * re[r] + im[r] * im[r];
                    if (e < 1.0e-8f) re[r] += 0.0002f; else if (e < goal * goal) { re[r] *= 1.004f; im[r] *= 1.004f; }
                }
            }
            // under the smooth touch a soft ceiling holds each mode, without an edge
            for (int m = 0; m < kModes; ++m) hold[m] = 1;
            if (sing > 1.0e-4f) for (int m = 0; m < kModes; ++m)
            {
                const float top = 0.3f * leak[m] + 0.05f, e = (re[m] * re[m] + im[m] * im[m]) / (top * top);
                hold[m] = e > 0.25f ? std::max (0.9992f, 1 / (1 + 0.0004f * (e - 0.25f))) : 1.0f;
            }
            // no mode grows past a fixed size; tiny ones are set to nothing
            for (int m = 0; m < kModes; ++m)
            {
                const float e = re[m] * re[m] + im[m] * im[m];
                if (! (e < 4.0f)) { const float s = e < 1.0e12f ? 2.0f / std::sqrt (e) : 0.0f; re[m] = s > 0 ? re[m] * s : 0.0f; im[m] = s > 0 ? im[m] * s : 0.0f; }
                else if (e < 1.0e-13f) re[m] = im[m] = 0;
            }
            for (int b = 0; b < kBowl; ++b) { const float e = bRe[b] * bRe[b] + bIm[b] * bIm[b]; if (! (e < 1.0e12f) || e < 1.0e-13f) bRe[b] = bIm[b] = 0; bHold[b] = e > 0.09f && e < 1.0e12f ? std::max (0.998f, 1 / (1 + 0.002f * (e - 0.09f))) : 1.0f; }
            if (std::fabs (hiss) < 1.0e-7f) hiss = 0;
            if (bowOn < 1.0e-4f && want <= 0) bowOn = 0;
            if (sing < 1.0e-5f && wantTouch <= 0) sing = 0;
        }

    private:
        static constexpr float kRate = 48000.0f;
        static constexpr float kPartial[3] = { 1.0f, 6.267f, 17.547f };
        static constexpr float kBowlHz[kBowl] = { 171, 263, 398, 547, 811, 1130, 1580, 2210, 3060, 4270 }, kBowlRing[kBowl] = { 1.5f, 1.3f, 1.4f, 1.0f, 0.9f, 0.7f, 0.55f, 0.4f, 0.3f, 0.2f };
        static constexpr float kBowlHit[kBowl] = { 0.5f, 0.7f, 1.0f, 0.8f, 0.9f, 0.7f, 0.8f, 0.6f, 0.5f, 0.4f };
        static float step (int r) { static constexpr float s[kRods] = { 0, 1.8f, 3.7f, 5.9f, 7.6f, 9.8f, 11.5f, 13.6f, -1.9f, -3.7f, -5.8f, 15.4f, 17.5f, 19.3f }; return s[r]; }
        static float jit (int r) { static constexpr float s[kRods] = { 0, -0.7f, 0.65f, -0.45f, 0.9f, -0.85f, 0.55f, -0.95f, 0.75f, -0.6f, 0.85f, 0.7f, -0.8f, 0.6f }; return s[r]; }
        static float unit (float x) { return x > 0 ? x < 1 ? x : 1.0f : 0.0f; }
        static float limit (float x, float lo, float hi) { return x > lo ? x < hi ? x : hi : lo; }
        static float smooth (float x) { x = unit (x); return x * x * (3 - 2 * x); }
        static float frac (float x) { return x - std::floor (x); }
        static float wave (float x)                                              // sin (2 pi x)
        {
            x -= std::floor (x + 0.5f); if (x > 0.25f) x = 0.5f - x; else if (x < -0.25f) x = -0.5f - x;
            const float y = x * 6.2831853f, q = y * y; return y * (1 + q * (-1.6666667e-1f + q * (8.3333333e-3f + q * (-1.9841270e-4f + q * 2.7557319e-6f))));
        }
        static float rnd() { return legion_util::Random::GetFloat(); }

        float re[kModes], im[kModes], reach[kModes], hold[kModes], cr[kModes], ci[kModes], leak[kModes], take[kModes], other[kModes], bRe[kBowl], bIm[kBowl], bC[kBowl], bS[kBowl], bIn[kBowl], bGl[kBowl], bHold[kBowl], rosin, rosinTo, hiss, sing, body, glass, phase[3], low1[3], low2[3], life[3], lifeStep[3];
        float grip[3], spread[kRods], bowOn, noise, ripple, rippleTo, slosh1, slosh2, slosh3, hitLevel, hard;
        int goal[3], rosinLeft, wait, pulse, pulseLen, jerk, jerkLen, jumpLeft, rippleLeft, bowRod, bowPart; bool begun, caught, touched;
    };
}
