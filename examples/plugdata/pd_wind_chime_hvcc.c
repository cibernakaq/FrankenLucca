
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

typedef struct { float sr, ph[4], env[4], freq, spread, shimmer, decay; uint32_t rng, cnt; } HvCtx;
static HvCtx g_ctx;
__attribute__((export_name("hv_new")))
void *hv_new(double sr) {
    g_ctx.sr = sr > 8000.0 ? (float)sr : 44100.0f;
    g_ctx.freq = 660.0f; g_ctx.spread = 0.65f; g_ctx.shimmer = 0.55f; g_ctx.decay = 0.75f;
    g_ctx.rng = 0xCAFEBABEu; g_ctx.cnt = 0u;
    for (int i = 0; i < 4; i++) { g_ctx.ph[i] = 0.0f; g_ctx.env[i] = 0.8f; }
    return &g_ctx;
}
__attribute__((export_name("hv_sendFloatToReceiver")))
void hv_sendFloatToReceiver(void *c, uint32_t h, float v) {
    HvCtx *k = (HvCtx *)c;
    if (h == hv_hash_str("freq")) k->freq = hv_clampf(v, 180.0f, 3200.0f);
    else if (h == hv_hash_str("spread")) k->spread = hv_clampf(v, 0.0f, 1.0f);
    else if (h == hv_hash_str("shimmer")) k->shimmer = hv_clampf(v, 0.0f, 1.0f);
    else if (h == hv_hash_str("decay")) k->decay = hv_clampf(v, 0.15f, 1.0f);
    else if (h == hv_hash_str("__hv_notein")) { k->freq = hv_mtof(v); for (int i = 0; i < 4; i++) k->env[i] = 0.9f; }
}
__attribute__((export_name("hv_sendBangToReceiver")))
void hv_sendBangToReceiver(void *c, uint32_t h) { (void)h; HvCtx *k = (HvCtx *)c; for (int i = 0; i < 4; i++) k->env[i] = 0.9f; }
__attribute__((export_name("hv_process")))
void hv_process(void *c, float **inBuf, float **outBuf, int32_t n) {
    (void)inBuf; HvCtx *k = (HvCtx *)c;
    float *oL = outBuf[0], *oR = outBuf[1];
    static const float RAT[4] = { 1.0f, 1.498f, 2.756f, 4.112f };
    float dm = 1.0f - 0.00014f / hv_clampf(k->decay, 0.15f, 1.0f);
    for (int32_t i = 0; i < n; i++) {
        float l = 0.0f, r = 0.0f;
        for (int m = 0; m < 4; m++) {
            float dt = 6.2831853f * k->freq * RAT[m] / k->sr;
            if (dt > 2.5f) dt = 2.5f;
            float s = hv_sinf(k->ph[m]) * k->env[m] * (m == 0 ? 0.45f : (0.28f * (0.4f + 0.6f * k->shimmer)));
            float pan = (m & 1) ? (0.5f - 0.4f * k->spread) : (0.5f + 0.4f * k->spread);
            l += s * pan; r += s * (1.0f - pan);
            k->ph[m] += dt; if (k->ph[m] > 6.2831853f) k->ph[m] -= 6.2831853f;
            k->env[m] *= dm;
        }
        oL[i] = hv_tanhf(l); oR[i] = hv_tanhf(r);
        if (++k->cnt > 11025u) {
            k->cnt = 0u;
            k->rng = k->rng * 1664525u + 1013904223u;
            k->env[k->rng & 3u] = 0.9f;
        }
    }
}
