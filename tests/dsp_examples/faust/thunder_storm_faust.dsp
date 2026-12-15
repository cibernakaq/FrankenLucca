// SPDX-License-Identifier: GPL-3.0-only
// Procedural Thunder Storm (Crack + Sub-Bass Rolling Rumble) in Faust
import("stdfaust.lib");

declare name "Thunder Storm Faust";
declare author "FrankenLucca DSP Lab";

fastSin(f) = sin(2.0 * ma.PI * os.lf_sawpos(max(0.01, f)));

freq = hslider("freq", 75, 28, 320, 0.1);
gain = hslider("gain", 0.75, 0, 1, 0.01);
gate = button("gate");

crackSharp = hslider("Lightning Crack[midi:ctrl 74]", 0.6, 0.0, 1.0, 0.01) : si.smoo;
rollDepth = hslider("Roll Depth[midi:ctrl 71]", 0.75, 0.1, 1.0, 0.01) : si.smoo;
distance = hslider("Storm Distance", 0.45, 0.05, 0.95, 0.01) : si.smoo;

crackEnv = en.ar(0.002, 0.14, gate);
rollEnv = en.adsr(0.08, 0.9, 0.45, 1.4, gate);
modRoll = 0.55 + 0.45 * fastSin(2.1 + 1.5 * rollDepth) * fastSin(0.73);

rawNoise = no.pink_noise;
crack = rawNoise : fi.resonbp(650.0 + 1800.0 * crackSharp, 1.4, 1.0) * crackEnv * crackSharp * (1.2 - distance);
rumble = rawNoise : fi.lowpass(3, max(45.0, freq * (2.6 - 1.5 * distance))) * rollEnv * modRoll * (1.5 + 1.4 * rollDepth);

subOsc = fastSin(max(30.0, freq * 0.65)) * 0.25 * rollEnv;
sigL = (crack + rumble + subOsc) * gain : ma.tanh * 0.72;
sigR = (crack * 0.85 + de.delay(1024, min(900, int(0.017 * ma.SR)), rumble) + subOsc * 0.92) * gain : ma.tanh * 0.72;
process = sigL, sigR;
