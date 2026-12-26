# Impact: sound prototype

The first instrument of the planned "several instruments in one Cabal". No window yet, and nothing in the plugin uses it.

`impact.cpp` renders six hits to 24-bit WAV. Crack, Body and Debris are played by Cabal's existing engines and effects.
Boom (a gliding sine with harmonics) and the output stage (glue, lift, look-ahead limiter to -7 dB over 0.4 s, ceiling -1 dB)
are new. All parts start on the same sample. The levels were set against the owner's `AS_LowEnd_Demo.wav` (not committed).

    g++ -std=c++17 -O2 -pthread -I Common/Source/SummonerKit -I Common/Source -I plugins/instruments/*/Source (one -I each) docs/cabal/impact/impact.cpp -o impact
    ./impact <out folder>

## Second try: borrowed from the instruments

`borrowed.py` mixes six hits from Testudo, Caltrop, Springald, Palisade (with its stones) and Deadfall, rendered by
`hit.cpp` (build once per instrument with `-DDEADFALL`, `-DCALTROP` and so on, into one folder). Offline only.
