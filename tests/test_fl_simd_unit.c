/* SPDX-License-Identifier: GPL-3.0-only */
/* Unit test & parity check for firmware/src/fl_simd.h (ARM64 NEON / x86 SSE2 / scalar). */

#include "fl_simd.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>

static int g_fails = 0;

static void check_near(const char *label, float got, float ref, float tol)
{
    float err = fabsf(got - ref);
    if (!isfinite(got) || err > tol) {
        fprintf(stderr, "FAIL [%s]: got=%.8g ref=%.8g err=%.8g tol=%.8g\n",
                label, (double)got, (double)ref, (double)err, (double)tol);
        g_fails++;
    }
}

int main(void)
{
    FL_ALIGN16 float a[4] = { -3.5f, -0.75f, 0.25f, 4.25f };
    FL_ALIGN16 float b[4] = {  1.5f,  2.0f,  0.5f, -2.0f };
    FL_ALIGN16 float c[4] = {  0.1f, -0.2f,  0.3f,  0.4f };
    FL_ALIGN16 float out[4];
    int i;

    printf("[test_fl_simd_unit] backend=%s\n", fl_simd_backend_name());

    if ((((uintptr_t)a) & 15u) != 0u || (((uintptr_t)out) & 15u) != 0u) {
        fprintf(stderr, "FAIL: FL_ALIGN16 buffer not 16-byte aligned\n");
        return 1;
    }

    {
        fl_f32x4_t va = fl_vload4(a);
        fl_f32x4_t vb = fl_vload4(b);
        fl_f32x4_t vc = fl_vload4(c);

        fl_vstore4(out, fl_vadd4(va, vb));
        for (i = 0; i < 4; i++) check_near("add", out[i], a[i] + b[i], 1e-6f);

        fl_vstore4(out, fl_vsub4(va, vb));
        for (i = 0; i < 4; i++) check_near("sub", out[i], a[i] - b[i], 1e-6f);

        fl_vstore4(out, fl_vmul4(va, vb));
        for (i = 0; i < 4; i++) check_near("mul", out[i], a[i] * b[i], 1e-6f);

        fl_vstore4(out, fl_vdiv4(va, vb));
        for (i = 0; i < 4; i++) check_near("div", out[i], a[i] / b[i], 1e-5f);

        fl_vstore4(out, fl_vfma4(va, vb, vc));
        for (i = 0; i < 4; i++) check_near("fma", out[i], a[i] * b[i] + c[i], 1e-5f);

        fl_vstore4(out, fl_vmin4(va, vb));
        for (i = 0; i < 4; i++) check_near("min", out[i], a[i] < b[i] ? a[i] : b[i], 1e-6f);

        fl_vstore4(out, fl_vmax4(va, vb));
        for (i = 0; i < 4; i++) check_near("max", out[i], a[i] > b[i] ? a[i] : b[i], 1e-6f);

        fl_vstore4(out, fl_vclamp4(va, fl_vsplat4(-1.0f), fl_vsplat4(1.0f)));
        for (i = 0; i < 4; i++) {
            float ref = a[i] < -1.0f ? -1.0f : (a[i] > 1.0f ? 1.0f : a[i]);
            check_near("clamp", out[i], ref, 1e-6f);
        }

        fl_vstore4(out, fl_vabs4(va));
        for (i = 0; i < 4; i++) check_near("abs", out[i], fabsf(a[i]), 1e-6f);

        check_near("hsum", fl_vhsum4(va), a[0] + a[1] + a[2] + a[3], 1e-5f);

        /* Fast tanh sweep against libm tanhf */
        {
            static const float xs[8] = { -5.0f, -3.0f, -1.5f, -0.3f, 0.0f, 0.3f, 1.5f, 5.0f };
            for (i = 0; i < 8; i += 4) {
                fl_f32x4_t vx = fl_vloadu4(&xs[i]);
                fl_vstoreu4(out, fl_vfast_tanh4(vx));
                for (int j = 0; j < 4; j++) {
                    check_near("fast_tanh", out[j], tanhf(xs[i + j]), 0.01f);
                }
            }
        }

        /* floor / wrap01 / select_gt */
        {
            static const float fx[4] = { -2.75f, -0.001f, 0.0f, 3.99f };
            fl_f32x4_t vfx = fl_vloadu4(fx);
            fl_vstoreu4(out, fl_vfloor4(vfx));
            for (i = 0; i < 4; i++) check_near("floor", out[i], floorf(fx[i]), 1e-6f);

            fl_vstoreu4(out, fl_vwrap01_4(vfx));
            for (i = 0; i < 4; i++) {
                float ref = fx[i] - floorf(fx[i]);
                check_near("wrap01", out[i], ref, 1e-6f);
            }

            fl_vstoreu4(out, fl_vselect_gt4(va, vb, fl_vsplat4(10.0f), fl_vsplat4(-10.0f)));
            for (i = 0; i < 4; i++) {
                check_near("select_gt", out[i], a[i] > b[i] ? 10.0f : -10.0f, 1e-6f);
            }
        }

        /* sin_turns4 sweep */
        {
            static const float ps[8] = { -1.25f, -0.37f, 0.0f, 0.125f, 0.25f, 0.5f, 0.875f, 3.33f };
            const float two_pi = 6.28318530717958647692f;
            for (i = 0; i < 8; i += 4) {
                fl_vstoreu4(out, fl_vsin_turns4(fl_vloadu4(&ps[i])));
                for (int j = 0; j < 4; j++) {
                    check_near("sin_turns4", out[j], sinf(ps[i + j] * two_pi), 2e-5f);
                }
            }
        }

        /* exp2_4 & exp_4 sweep */
        {
            static const float ex[8] = { -10.0f, -2.5f, -0.5f, 0.0f, 0.25f, 1.0f, 3.7f, 10.0f };
            for (i = 0; i < 8; i += 4) {
                fl_vstoreu4(out, fl_vexp2_4(fl_vloadu4(&ex[i])));
                for (int j = 0; j < 4; j++) {
                    float ref = exp2f(ex[i + j]);
                    check_near("exp2_4", out[j], ref, fabsf(ref) * 1e-5f + 1e-7f);
                }
                fl_vstoreu4(out, fl_vexp_4(fl_vloadu4(&ex[i])));
                for (int j = 0; j < 4; j++) {
                    float ref = expf(ex[i + j]);
                    check_near("exp_4", out[j], ref, fabsf(ref) * 1e-5f + 1e-7f);
                }
            }
        }

        /* exp underflow check */
        {
            static const float ux[4] = { -130.0f, -126.1f, -90.0f, -87.4f };
            fl_vstoreu4(out, fl_vexp2_4(fl_vloadu4(ux)));
            check_near("exp2_under0", out[0], 0.0f, 1e-9f);
            check_near("exp2_under1", out[1], 0.0f, 1e-9f);
            fl_vstoreu4(out, fl_vexp_4(fl_vloadu4(ux)));
            check_near("exp_under0", out[2], 0.0f, 1e-9f);
            check_near("exp_under1", out[3], 0.0f, 1e-9f);
        }

        /* rsqrt4 sweep */
        {
            static const float rx[8] = { 0.01f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 16.0f, 123.45f };
            for (i = 0; i < 8; i += 4) {
                fl_vstoreu4(out, fl_vrsqrt4(fl_vloadu4(&rx[i])));
                for (int j = 0; j < 4; j++) {
                    float ref = 1.0f / sqrtf(rx[i + j]);
                    check_near("rsqrt4", out[j], ref, ref * 1e-5f + 1e-7f);
                }
            }
        }
    }

    /* FTZ/DAZ guard round-trip + subnormal check */
    {
        volatile float tiny = 1.0e-40f;
        volatile float one = 1.0f;
        fl_audio_ftz_state_t st = fl_audio_ftz_enter();
        volatile float flushed = tiny * one;
        fl_audio_ftz_leave(st);
#if FL_SIMD_BACKEND_SSE2 || defined(__aarch64__)
        if (flushed != 0.0f) {
            fprintf(stderr, "WARN: subnormal not flushed to zero (got %.8g)\n", (double)flushed);
        }
#else
        (void)flushed;
#endif
    }

    if (g_fails == 0) {
        printf("[test_fl_simd_unit] PASS (%s)\n", fl_simd_backend_name());
        return 0;
    }
    fprintf(stderr, "[test_fl_simd_unit] FAILED (%d errors)\n", g_fails);
    return 1;
}
