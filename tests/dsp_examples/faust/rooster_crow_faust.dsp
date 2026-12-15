// SPDX-License-Identifier: GPL-3.0-only
// Procedural 5-Syllable Rooster Crow (Avian Syrinx + Pharyngeal Formants)
import("stdfaust.lib");

declare name "Rooster Crow Faust";
declare author "FrankenLucca Bioacoustics";

fastSin(f) = sin(2.0 * ma.PI * os.lf_sawpos(max(0.01, f)));

freq = hslider("freq", 440, 120, 1200, 0.1);
gain = hslider("gain", 0.75, 0, 1, 0.01);
gate = button("gate");

crowBright = hslider("Brightness[midi:ctrl 74]", 0.68, 0.1, 1.0, 0.01) : si.smoo;
rasp = hslider("Vocal Rasp[midi:ctrl 71]", 0.35, 0.0, 0.9, 0.01) : si.smoo;
phraseTempo = hslider("Crow Tempo", 1.0, 0.5, 2.0, 0.01) : si.smoo;

// Cyclical 1.8s crow phrase while gate is held
tSec = ba.period(int(ma.SR * 1.8 / phraseTempo)) / (ma.SR / phraseTempo);

// 5-syllable contour approximation: Ki (0.0-0.12), Ki (0.16-0.28), Ri (0.32-0.46), KIII (0.50-1.35)
s1 = (tSec > 0.01) * (tSec < 0.13);
s2 = (tSec > 0.16) * (tSec < 0.28);
s3 = (tSec > 0.32) * (tSec < 0.46);
s4 = (tSec > 0.50) * (tSec < 1.38) * (1.0 - max(0.0, (tSec - 0.90) / 0.50));
ampContour = (s1 * 0.72 + s2 * 0.78 + s3 * 0.90 + s4 * 1.0) : si.smooth(ba.tau2pole(0.012));

pitchMul = 1.0 + s1 * 0.15 + s2 * 0.26 + s3 * 0.45 + s4 * (0.62 - 0.52 * max(0.0, tSec - 0.50));
fInst = max(120.0, min(3600.0, freq * pitchMul));

// Dual syrinx source + breath rasp
syr = os.sawtooth(fInst) * 0.65 + fastSin(fInst * 1.018) * 0.35 + no.noise * (0.18 * rasp);
f1 = syr : fi.resonbp(760.0 + 340.0 * crowBright, 5.5, 0.75);
f2 = syr : fi.resonbp(1850.0 + 750.0 * crowBright, 7.5, 0.60);
f3 = syr : fi.resonbp(3100.0 + 800.0 * crowBright, 9.0, 0.32);

voice = (f1 + f2 + f3) * ampContour * en.asr(0.01, 1.0, 0.12, gate) * gain : ma.tanh * 0.55;
process = voice <: (_, _);
