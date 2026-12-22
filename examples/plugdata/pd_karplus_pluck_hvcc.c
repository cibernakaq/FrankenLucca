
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

#define KP_MAX 1024u
typedef struct { float sr, dl[KP_MAX], lp, freq, damp, fb, bright; uint32_t wp, rng, cnt; } HvCtx;
static HvCtx g_ctx;
static void kp_pluck(HvCtx *k) {
    uint32_t d = (uint32_t)(k->sr / k->freq); if (d < 16u) d = 16u; if (d >= KP_MAX) d = KP_MAX - 1u;
    for (uint32_t i = 0; i < d; i++) {
        k->rng = k->rng * 1664525u + 1013904223u;
        float nz = ((float)(k->rng >> 8) / 8388608.0f) - 1.0f;
        uint32_t idx = (k->wp + KP_MAX - d + i) & (KP_MAX - 1u);
        k->dl[idx] = nz * (0.45f + 0.55f * k->bright);
    }
    k->cnt = 0u;
}
__attribute__((export_name("hv_new")))
void *hv_new(double sr) {
    g_ctx.sr = sr > 8000.0 ? (float)sr : 44100.0f;
    g_ctx.wp = 0u; g_ctx.rng = 0x12345678u; g_ctx.lp = 0.0f;
    g_ctx.freq = 220.0f; g_ctx.damp = 0.72f; g_ctx.fb = 0.990f; g_ctx.bright = 0.6f;
    kp_pluck(&g_ctx);
    return &g_ctx;
}
__attribute__((export_name("hv_sendFloatToReceiver")))
void hv_sendFloatToReceiver(void *c, uint32_t h, float v) {
    HvCtx *k = (HvCtx *)c;
    if (h == hv_hash_str("freq")) { k->freq = hv_clampf(v, 55.0f, 1800.0f); kp_pluck(k); }
    else if (h == hv_hash_str("damp")) k->damp = hv_clampf(v, 0.1f, 0.98f);
    else if (h == hv_hash_str("fb")) k->fb = hv_clampf(v, 0.80f, 0.998f);
    else if (h == hv_hash_str("bright")) k->bright = hv_clampf(v, 0.0f, 1.0f);
    else if (h == hv_hash_str("__hv_notein")) { k->freq = hv_mtof(v); kp_pluck(k); }
}
__attribute__((export_name("hv_sendBangToReceiver")))
void hv_sendBangToReceiver(void *c, uint32_t h) { (void)h; kp_pluck((HvCtx *)c); }
__attribute__((export_name("hv_process")))
void hv_process(void *c, float **inBuf, float **outBuf, int32_t n) {
    (void)inBuf; HvCtx *k = (HvCtx *)c;
    float *oL = outBuf[0], *oR = outBuf[1];
    uint32_t d = (uint32_t)(k->sr / k->freq); if (d < 16u) d = 16u; if (d >= KP_MAX) d = KP_MAX - 1u;
    for (int32_t i = 0; i < n; i++) {
        uint32_t rp = (k->wp + KP_MAX - d) & (KP_MAX - 1u);
        float y = k->dl[rp];
        k->lp += k->damp * (y - k->lp);
        k->dl[k->wp] = hv_tanhf(k->lp * k->fb);
        k->wp = (k->wp + 1u) & (KP_MAX - 1u);
        oL[i] = y * 0.72f; oR[i] = k->lp * 0.72f;
        if (++k->cnt > (uint32_t)(k->sr * 0.8f)) kp_pluck(k);
    }
}
