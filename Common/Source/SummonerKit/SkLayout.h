#pragma once

// Which kit slots (L R C LFE Ls Rs Lsr Rsr = bits 0 to 7) the host's input has, for engines with processMulti
// that treat channels by role. The kit calls the engine's setLayoutMask (mask) when the layout is set; an engine
// that is never told (tests, older hosts) gets the layout from processMulti's numIn: 1, 2, 6 or 8.
//   mono 0x01, stereo 0x03, quad 0x33 (L R Ls Rs), 5.0 0x37, 5.1 0x3F, 7.1 0xFF; an LFE-only track is a mono track.
// nch is the channel count the engine works with, in kit order (1, 2, 6 or 8: quad and 5.0 are 5.1 with empty slots).

namespace sk
{
    struct Layout
    {
        int mask = 0x03, nch = 2, count = 2;
        bool hasC = false, hasLfe = false, fromHost = false;

        void set (int m)
        {
            m &= 0xFF;
            if (m == 0) m = 0x03;
            fromHost = true;
            apply (m);
        }
        // the channel count to use for this call (numIn from the kit when it has not told us the mask)
        int channelsFor (int numIn)
        {
            if (! fromHost) { const int m = numIn <= 1 ? 0x01 : numIn == 2 ? 0x03 : numIn <= 6 ? 0x3F : 0xFF; if (m != mask) apply (m); }
            return nch;
        }
        bool has (int c) const { return (mask >> c & 1) != 0; }
        // a channel the engine processes as signal: present, and not the LFE of a 5.1 / 7.1
        bool processed (int c) const { return has (c) && ! (hasLfe && c == 3); }

    private:
        void apply (int m)
        {
            mask = m;
            nch = m == 0x01 ? 1 : (m & 0xFC) == 0 ? 2 : (m & 0xC0) ? 8 : 6;
            if (m == 0x01) { count = 1; hasC = hasLfe = false; return; }
            count = 0; for (int c = 0; c < 8; ++c) count += m >> c & 1;
            hasC = nch >= 6 && (m & 0x04) != 0;
            hasLfe = nch >= 6 && (m & 0x08) != 0;
        }
    };
}
