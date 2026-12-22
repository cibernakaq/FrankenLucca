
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

typedef struct { float sr, ph_c, ph_m, env, freq, ratio, index, decay, gain; } HvCtx;
static HvCtx g_ctx;
__attribute__((export_name("hv_new")))
void *hv_new(double sr) {
    g_ctx.sr = sr > 8000.0 ? (float)sr : 44100.0f;
    g_ctx.ph_c = g_ctx.ph_m = 0.0f; g_ctx.env = 1.0f;
    g_ctx.freq = 440.0f; g_ctx.ratio = 2.756f; g_ctx.index = 2.4f; g_ctx.decay = 0.65f; g_ctx.gain = 0.7f;
    return &g_ctx;
}
__attribute__((export_name("hv_sendFloatToReceiver")))
void hv_sendFloatToReceiver(void *c, uint32_t h, float v) {
    HvCtx *k = (HvCtx *)c;
    if (h == hv_hash_str("freq")) k->freq = hv_clampf(v, 40.0f, 4000.0f);
    else if (h == hv_hash_str("ratio")) k->ratio = hv_clampf(v, 0.5f, 8.0f);
    else if (h == hv_hash_str("index")) k->index = hv_clampf(v, 0.0f, 6.0f);
    else if (h == hv_hash_str("decay")) { k->decay = hv_clampf(v, 0.1f, 1.0f); k->env = 1.0f; }
    else if (h == hv_hash_str("__hv_notein")) { k->freq = hv_mtof(v); k->env = 1.0f; }
}
__attribute__((export_name("hv_sendBangToReceiver")))
void hv_sendBangToReceiver(void *c, uint32_t h) { (void)h; ((HvCtx *)c)->env = 1.0f; }
__attribute__((export_name("hv_process")))
void hv_process(void *c, float **inBuf, float **outBuf, int32_t n) {
    (void)inBuf; HvCtx *k = (HvCtx *)c;
    float *oL = outBuf[0], *oR = outBuf[1];
    float dt_c = 6.2831853f * k->freq / k->sr;
    float dt_m = dt_c * k->ratio;
    float d_mul = 1.0f - 0.00018f / hv_clampf(k->decay, 0.1f, 1.0f);
    for (int32_t i = 0; i < n; i++) {
        float m = hv_sinf(k->ph_m) * k->index * k->env;
        float yl = hv_sinf(k->ph_c + m) * k->env * k->gain;
        float yr = hv_sinf(k->ph_c * 1.003f + m * 0.92f) * k->env * k->gain;
        oL[i] = hv_tanhf(yl); oR[i] = hv_tanhf(yr);
        k->ph_c += dt_c; if (k->ph_c > 6.2831853f) k->ph_c -= 6.2831853f;
        k->ph_m += dt_m; if (k->ph_m > 6.2831853f) k->ph_m -= 6.2831853f;
        k->env *= d_mul;
        if (k->env < 0.05f) k->env = 0.72f; /* keep live demo audibility */
    }
}
