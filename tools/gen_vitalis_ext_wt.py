#!/usr/bin/env python3
"""
Generate 12 clean-room / CC0-inspired 8-frame spectral wavetable banks
for FrankenLucca Unleashed ENG_VITALIS (#61 VITALIS):
  firmware/src/generated/vitalis_ext_wt.h -> VTL_WT_BANK_EXT[12][8][64][2]

Format mirrors VTL_WT_BANK[8][8][64][2]:
  - 12 banks x 8 keyframes x 64 harmonics (h = 1..64) x (re, im) int16_t in Q14.
  - Zero DC (h >= 1 only).
  - Frame RMS energy normalized cleanly (~0.38 in Q14^2 units) for balanced loudness.
"""
from pathlib import Path
import math

Q14 = 16384.0
TARGET_NORM = 0.62  # sqrt(sum(re^2 + im^2)) / 16384 (~0.384 energy, matches VTL_WT_BANK)


def norm_frame(re_list, im_list):
    e = sum(r * r + i * i for r, i in zip(re_list, im_list))
    if e < 1e-12:
        re_list[0] = 1.0
        e = 1.0
    sc = (TARGET_NORM * Q14) / math.sqrt(e)
    out = []
    for r, i in zip(re_list, im_list):
        ri = max(-32000, min(32000, int(round(r * sc))))
        ii = max(-32000, min(32000, int(round(i * sc))))
        out.append((ri, ii))
    return out


def make_formant_frame(f_centers_harm, f_widths, gains, phase_tilt=0.35, base_rolloff=0.9):
    re, im = [], []
    for idx in range(64):
        h = idx + 1
        env = 0.25 / (h ** base_rolloff)
        for fc, fw, fg in zip(f_centers_harm, f_widths, gains):
            d = (h - fc) / max(0.5, fw)
            env += fg * math.exp(-0.5 * d * d)
        ph = phase_tilt * h + 0.17 * math.sin(0.5 * h)
        re.append(env * math.cos(ph))
        im.append(env * math.sin(ph))
    return norm_frame(re, im)


def bank_neuro_reese():
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        notch_c = 4.0 + 18.0 * t
        for idx in range(64):
            h = idx + 1
            base = 1.0 / (h ** (0.85 - 0.15 * t))
            # Comb/notch sweeping through mids + dispersion phase
            comb = 0.55 + 0.45 * math.cos(h * (0.45 + 0.55 * t))
            notch = 1.0 - 0.72 * math.exp(-0.5 * ((h - notch_c) / 2.2) ** 2)
            mag = base * comb * notch * (1.3 if h <= 2 else 1.0)
            ph = 0.11 * h * h * (0.2 + 0.8 * t) + 0.6 * math.sin(h * 0.4)
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "NEURO REESE", frames


def bank_vocal_choir():
    # Vowels: A -> E -> I -> O -> U -> Nasal -> High Air -> Choir Shimmer
    specs = [
        ([3.2, 6.0, 12.5], [1.2, 1.5, 2.2], [1.2, 0.95, 0.35]),
        ([2.3, 9.2, 13.5], [1.0, 1.8, 2.2], [1.1, 0.85, 0.40]),
        ([1.6, 11.2, 16.0], [0.9, 1.8, 2.5], [1.15, 0.80, 0.45]),
        ([2.4, 4.4, 11.5], [1.0, 1.2, 2.0], [1.25, 0.90, 0.25]),
        ([1.8, 3.6, 10.5], [0.9, 1.0, 1.8], [1.30, 0.70, 0.18]),
        ([1.5, 6.8, 14.5], [0.8, 1.2, 1.8], [1.20, 0.65, 0.40]),
        ([2.0, 8.0, 18.0], [1.0, 1.8, 3.0], [1.05, 0.75, 0.50]),
        ([2.8, 7.2, 15.0], [1.2, 2.0, 2.8], [1.15, 0.90, 0.55]),
    ]
    return "VOCAL CHOIR", [make_formant_frame(c, w, g, 0.22 + 0.08 * i, 1.15) for i, (c, w, g) in enumerate(specs)]


def bank_crystal_glass():
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        center = 6.0 + 26.0 * t
        for idx in range(64):
            h = idx + 1
            odd_boost = 1.0 if (h & 1) else (0.15 + 0.55 * t)
            bell = math.exp(-0.5 * ((h - center) / (2.5 + 3.0 * t)) ** 2)
            mag = (1.15 if h == 1 else 0.35 / (h ** 0.95)) * odd_boost + 0.65 * bell
            ph = -math.pi * 0.5 + 0.35 * math.sin(h * (0.7 + 0.4 * t))
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "CRYSTAL GLASS", frames


def bank_andean_panpipe():
    # Hollow open bamboo tubes: dominant odd harmonics, gentle 2nd/3rd breath overtone morphing into ensemble 5th sheen
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        for idx in range(64):
            h = idx + 1
            if h == 1:
                mag = 1.35 - 0.20 * t
            elif h % 2 == 1:
                mag = (0.72 + 0.45 * t) / (h ** 1.38)
            else:
                # Breath/edge tone gradually blooms on even harmonics 2, 4, 6
                mag = (0.08 + 0.36 * t) / (h ** 1.65)
            # Subtle 5th / 12th pipe resonance around h=3, 5, 9
            if h in (3, 5, 9):
                mag *= 1.18 + 0.25 * math.sin(math.pi * t)
            ph = -math.pi * 0.5 + 0.12 * t * h
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "ANDEAN PANPIPE", frames


def bank_gamelan_bronze():
    # Bronze percussion spectral clusters emphasizing non-octave metallic peaks (2, 3, 5, 7, 11, 13, 17, 23, 29, 37)
    peaks_all = [1, 2, 3, 5, 7, 11, 13, 17, 23, 29, 37, 47]
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        hi_cut = 10.0 + 42.0 * t
        for idx in range(64):
            h = idx + 1
            min_d = min(abs(h - p) for p in peaks_all)
            res = math.exp(-0.5 * (min_d / 0.85) ** 2)
            env = math.exp(-h / hi_cut)
            mag = (0.90 if h == 1 else 0.08) + 0.85 * res * env / (h ** 0.55)
            ph = (h * 0.93 + f * 0.41) % (2.0 * math.pi)
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "GAMELAN BRONZE", frames


def bank_acid_fold_pwm():
    frames = []
    for f in range(8):
        duty = 0.50 - 0.38 * (f / 7.0)
        fold = 1.0 + 2.8 * (f / 7.0)
        re, im = [], []
        for idx in range(64):
            h = idx + 1
            # Analytic pulse spectrum + Bessel-like fold modulation
            pwm = abs(math.sin(math.pi * h * duty)) / max(1.0, math.pi * h * 0.5)
            fold_bump = 0.55 + 0.45 * math.cos(h * 0.35 * fold)
            mag = (pwm * 1.4 + 0.25 * math.exp(-0.5 * ((h - 4.0 * fold) / 2.2) ** 2)) * fold_bump
            ph = 0.0 if (math.sin(math.pi * h * duty) >= 0) else math.pi
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "ACID FOLD PWM", frames


def bank_hyper_supersaw():
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        for idx in range(64):
            h = idx + 1
            # Bright saw harmonic series with multi-voice spectral comb ripple & dispersed phases
            comb = 0.65 + 0.35 * math.cos(h * (0.20 + 0.85 * t))
            mag = (1.0 / (h ** (0.95 - 0.22 * t))) * comb
            ph = -math.pi * 0.5 + 1.9 * t * math.sin(h * 1.37 + f * 0.7)
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "HYPER SUPERSAW", frames


def bank_organ_drawbar():
    # Harmonic drawbar registrations mapped cleanly into harmonic multiples: 1, 2, 3, 4, 6, 8, 10, 12, 16
    regs = [
        {1: 1.0, 2: 0.7},
        {1: 1.0, 2: 0.8, 3: 0.6},
        {1: 1.0, 2: 0.9, 3: 0.8, 4: 0.5},
        {1: 1.0, 2: 0.85, 3: 0.85, 4: 0.7, 6: 0.4},
        {1: 1.0, 2: 0.7, 3: 0.6, 4: 0.8, 8: 0.6, 12: 0.35},
        {1: 0.9, 2: 0.8, 3: 0.8, 4: 0.8, 6: 0.65, 8: 0.7, 10: 0.45, 16: 0.30},
        {1: 0.85, 2: 0.9, 3: 0.9, 4: 0.9, 6: 0.8, 8: 0.85, 10: 0.65, 12: 0.55, 16: 0.45},
        {1: 1.0, 2: 0.6, 3: 0.4, 4: 0.5, 8: 0.8, 12: 0.7, 16: 0.6, 24: 0.35},
    ]
    frames = []
    for f, r in enumerate(regs):
        re, im = [], []
        for idx in range(64):
            h = idx + 1
            mag = r.get(h, 0.015 / (h ** 1.1))
            ph = -math.pi * 0.5 + 0.15 * f * (h & 3)
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "ORGAN DRAWBAR", frames


def bank_sitar_drone():
    # Curved-bridge jawari dispersion: strong midrange buzz hump (h=6..28) that sweeps upward cleanly
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        jawari_c = 7.0 + 18.0 * t
        for idx in range(64):
            h = idx + 1
            fund = 1.0 / (h ** 0.85)
            jawari = 0.85 * math.exp(-0.5 * ((h - jawari_c) / 5.5) ** 2)
            symp = 0.35 * (0.5 + 0.5 * math.cos(h * 1.25))
            mag = (fund + jawari) * (0.8 + 0.25 * symp)
            ph = 0.45 * math.sin(h * 0.35 + t * 2.1) - math.pi * 0.4
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "SITAR DRONE", frames


def bank_morpher_brass():
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        cutoff = 4.0 + 28.0 * t
        for idx in range(64):
            h = idx + 1
            lp = 1.0 / math.sqrt(1.0 + (h / cutoff) ** 4)
            flare = 1.0 + (0.65 * t) * math.exp(-0.5 * ((h - (3.5 + 4.5 * t)) / 2.2) ** 2)
            mag = (1.0 / (h ** 0.78)) * lp * flare
            ph = -math.pi * 0.5 + 0.18 * t * h
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "MORPHER BRASS", frames


def bank_sub_dark_drone():
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        for idx in range(64):
            h = idx + 1
            sub = 1.5 if h == 1 else (0.65 * (1.0 - 0.3 * t) if h == 2 else 0.0)
            fifth = (0.45 + 0.40 * t) if h in (3, 6) else 0.0
            dark = 0.45 / (h ** (1.75 - 0.35 * t))
            mag = sub + fifth + dark
            ph = -math.pi * 0.5 + 0.4 * math.sin(h * 0.6 + t * 1.5)
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "SUB DARK DRONE", frames


def bank_glisson_sparkle():
    frames = []
    for f in range(8):
        t = f / 7.0
        re, im = [], []
        c1 = 3.0 + 22.0 * t
        c2 = 12.0 + 36.0 * ((f * 3 % 8) / 7.0)
        for idx in range(64):
            h = idx + 1
            g1 = math.exp(-0.5 * ((h - c1) / 2.0) ** 2)
            g2 = 0.65 * math.exp(-0.5 * ((h - c2) / 2.6) ** 2)
            mag = (0.85 if h == 1 else 0.06 / h) + 0.85 * g1 + g2
            ph = 0.5 * h * (0.4 + t)
            re.append(mag * math.cos(ph))
            im.append(mag * math.sin(ph))
        frames.append(norm_frame(re, im))
    return "GLISSON SPARKLE", frames


def main():
    banks = [
        bank_neuro_reese(),
        bank_vocal_choir(),
        bank_crystal_glass(),
        bank_andean_panpipe(),
        bank_gamelan_bronze(),
        bank_acid_fold_pwm(),
        bank_hyper_supersaw(),
        bank_organ_drawbar(),
        bank_sitar_drone(),
        bank_morpher_brass(),
        bank_sub_dark_drone(),
        bank_glisson_sparkle(),
    ]
    out_path = Path("firmware/src/generated/vitalis_ext_wt.h")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    lines = [
        "/* Auto-generated by tools/gen_vitalis_ext_wt.py -- DO NOT EDIT MANUALLY. */",
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "#ifndef FELUCCA_GENERATED_VITALIS_EXT_WT_H",
        "#define FELUCCA_GENERATED_VITALIS_EXT_WT_H",
        "",
        "#include <stdint.h>",
        "",
        f"#define VTL_EXT_NBANK {len(banks)}u",
        "",
        "static const char *const VTL_EXT_BANK_NAME[VTL_EXT_NBANK] = {",
    ]
    for bname, _ in banks:
        lines.append(f'    "{bname}",')
    lines.append("};")
    lines.append("")
    lines.append(f"static const int16_t VTL_WT_BANK_EXT[VTL_EXT_NBANK][8][64][2] = {{")
    for bi, (bname, frames) in enumerate(banks):
        lines.append(f"  {{ /* Ext Bank {bi}: {bname} */")
        for fi, harm in enumerate(frames):
            lines.append(f"    {{ /* Frame {fi} */")
            for row in range(0, 64, 8):
                chunk = ",".join(f"{{{r:6d},{i:6d}}}" for r, i in harm[row : row + 8])
                lines.append(f"     {chunk},")
            lines.append("    },")
        lines.append("  },")
    lines.append("};")
    lines.append("")
    lines.append("#endif /* FELUCCA_GENERATED_VITALIS_EXT_WT_H */")
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Generated {out_path} with {len(banks)} banks ({out_path.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
