#!/usr/bin/env python3
# Reads the renders written by behemoth_test and prints what the added notes are doing.
import sys, numpy as np
d = sys.argv[1]; sr = 48000
def load(n):  return np.fromfile(f"{d}/{n}.f64").reshape(-1, 2)[:, 0]
def inp(n):   return np.fromfile(f"{d}/{n}.in.f64")
def peaks(x, lo=10, hi=1000, n=6, seg=None):
    if seg: x = x[int(seg[0]*sr):int(seg[1]*sr)]
    w = np.hanning(len(x)); X = np.abs(np.fft.rfft(x*w)) / (len(x)/4); f = np.fft.rfftfreq(len(x), 1/sr)
    m = (f >= lo) & (f <= hi); idx = np.argsort(X[m])[::-1]; out = []; used = []
    for i in idx:
        ff = f[m][i]
        if all(abs(ff-u) > 3 for u in used): used.append(ff); out.append((round(ff, 1), round(20*np.log10(X[m][i]+1e-12), 1)))
        if len(out) >= n: break
    return out
for n in sys.argv[2:]:
    o = load(n+"_only"); i = inp(n)
    print(f"--- {n}: rms in {np.sqrt(np.mean(i**2)):.3f}  added rms {np.sqrt(np.mean(o**2)):.3f}")
    print("   added-notes peaks (Hz, dB):", peaks(o, seg=(1.0, 2.0)))

# ---- pitch tracking and purity of each added note ----
def inst_freq(x, lo, hi, win=0.2, hop=0.1):
    """dominant frequency per window"""
    out = []
    for t0 in np.arange(0.2, len(x)/sr - win, hop):
        seg = x[int(t0*sr):int((t0+win)*sr)]
        if np.sqrt(np.mean(seg**2)) < 1e-4: out.append((t0, None, 0)); continue
        w = np.hanning(len(seg)); n = 1 << 17
        X = np.abs(np.fft.rfft(seg*w, n)); f = np.fft.rfftfreq(n, 1/sr); m = (f >= lo) & (f <= hi)
        out.append((t0, f[m][np.argmax(X[m])], np.sqrt(np.mean(seg**2))))
    return out
def purity(x, f0, seg=(1.0, 2.5)):
    x = x[int(seg[0]*sr):int(seg[1]*sr)]; n = len(x); t = np.arange(n)/sr
    c = np.exp(-2j*np.pi*f0*t); a = 2*np.abs(np.mean(x*np.hanning(n)*c))/np.mean(np.hanning(n))
    tot = np.sqrt(2*np.mean(x**2)); 
    return a, 20*np.log10(max(1e-12, np.sqrt(max(0, tot**2 - a**2))/max(a, 1e-12)))
print("\n=== purity: steady sines (amplitude 0.5 in, Weight 67% = x1.0) ===")
for n, f in (("sine60", 60), ("sine110", 110)):
    for note, ratio, nm in (("sub", .5, "-1 oct"), ("deep", .25, "-2 oct"), ("up", 2, "+1 oct"), ("bite", 3, "+12th")):
        x = load(f"{n}_n_{note}"); a, dd = purity(x, f*ratio)
        print(f"  {n} {nm:7s}: amplitude {a:.3f} (ideal 0.500), everything else {dd:.1f} dB below it")
print("\n=== pitch tracking (added note frequency / expected) ===")
for n, lo, hi in (("sweep", 12, 90), ("kick", 12, 120), ("voice", 25, 90)):
    x = load(f"{n}_n_sub"); i = inp(n)
    print(f"  {n}: window start, sub Hz | input fundamental Hz ({n})")
    ii = inst_freq(i, 25 if n != 'voice' else 80, 400 if n != 'kick' else 200)
    oo = inst_freq(x, lo, hi)
    for (t0, fo, r), (_, fi, _) in list(zip(oo, ii))[::3]:
        if fo and fi: print(f"     t={t0:4.1f}s  in {fi:6.1f}  sub {fo:5.1f}   ratio {fo/fi:.3f}   rms {r:.3f}")
