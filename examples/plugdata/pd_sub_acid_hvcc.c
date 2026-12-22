
#include <stdint.h>

static uint32_t hv_hash_str(const char *s) {
    uint32_t h = 2166136261u;
    if (!s) return 0u;
    while (*s) { h ^= (uint8_t)(*s++); h *= 16777619u; }
    return h;
}
static inline float hv_sinf(float x) {
    /* Range-reduce to [-pi, pi] then 7th-order minimax */
    const float TWO_PI = 6.28318530718f, INV_2PI = 0.15915494309f, PI = 3.14159265359f;
    x -= TWO_PI * (float)((int32_t)(x * INV_2PI + (x >= 0.0f ? 0.5f : -0.5f)));
    if (x > PI) x -= TWO_PI;
    if (x < -PI) x += TWO_PI;
    float x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.00833333f - x2 * 0.00019841f)));
}
static inline float hv_tanhf(float x) {
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
static inline float hv_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}
static inline float hv_mtof(float note) {
    /* 2^((note-69)/12) via fast rational exp2 */
    float p = (note - 69.0f) * (1.0f / 12.0f);
    int32_t ip = (int32_t)(p >= 0.0f ? p : (p - 0.999999f));
    float fp = p - (float)ip;
    float f = 1.0f + fp * (0.693147f + fp * (0.240226f + fp * (0.055504f + fp * 0.011123f)));
    float scale = 1.0f;
    while (ip > 0) { scale *= 2.0f; ip--; }
    while (ip < 0) { scale *= 0.5f; ip++; }
    return 440.0f * scale * f;
}
__attribute__((export_name("hv_stringToHash")))
uint32_t hv_stringToHash(const char *s) { return hv_hash_str(s); }
__attribute__((export_name("hv_getNumInputChannels")))
int32_t hv_getNumInputChannels(void *c) { (void)c; return 0; }
__attribute__((export_name("hv_getNumOutputChannels")))
int32_t hv_getNumOutputChannels(void *c) { (void)c; return 2; }

typedef struct { float sr, ph, s1, s2, freq, cutoff, res, drive; } HvCtx;
static HvCtx g_ctx;
__attribute__((export_name("hv_new")))
void *hv_new(double sr) {
    g_ctx.sr = sr > 8000.0 ? (float)sr : 44100.0f;
    g_ctx.ph = g_ctx.s1 = g_ctx.s2 = 0.0f;
    g_ctx.freq = 110.0f; g_ctx.cutoff = 950.0f; g_ctx.res = 0.65f; g_ctx.drive = 1.8f;
    return &g_ctx;
}
__attribute__((export_name("hv_sendFloatToReceiver")))
void hv_sendFloatToReceiver(void *c, uint32_t h, float v) {
    HvCtx *k = (HvCtx *)c;
    if (h == hv_hash_str("freq")) k->freq = hv_clampf(v, 30.0f, 1500.0f);
    else if (h == hv_hash_str("cutoff")) k->cutoff = hv_clampf(v, 80.0f, 10000.0f);
    else if (h == hv_hash_str("res")) k->res = hv_clampf(v, 0.15f, 1.9f);
    else if (h == hv_hash_str("drive")) k->drive = hv_clampf(v, 0.5f, 4.5f);
    else if (h == hv_hash_str("__hv_notein")) k->freq = hv_mtof(v);
}
__attribute__((export_name("hv_process")))
void hv_process(void *c, float **inBuf, float **outBuf, int32_t n) {
    (void)inBuf; HvCtx *k = (HvCtx *)c;
    float *oL = outBuf[0], *oR = outBuf[1];
    float dt = k->freq / k->sr;
    float g = hv_clampf(3.14159265f * k->cutoff / k->sr, 0.01f, 0.85f);
    float a1 = 1.0f / (1.0f + g * (g + k->res));
    float a2 = g * a1, a3 = g * a2;
    for (int32_t i = 0; i < n; i++) {
        float saw = 2.0f * k->ph - 1.0f;
        float v3 = saw - k->s2;
        float v1 = a1 * k->s1 + a2 * v3;
        float v2 = k->s2 + a2 * k->s1 + a3 * v3;
        k->s1 = 2.0f * v1 - k->s1;
        k->s2 = 2.0f * v2 - k->s2;
        float y = hv_tanhf(v2 * k->drive) * 0.65f;
        oL[i] = y; oR[i] = y * 0.96f;
        k->ph += dt; if (k->ph >= 1.0f) k->ph -= 1.0f;
    }
}
