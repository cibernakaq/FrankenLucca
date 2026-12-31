/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 FrankenLucca / RemoteFM1 Contributors
 *
 * User DSP .wasm sandbox runner over wasm3 (MIT) for Felucca Unleashed core:
 *   - ABI 0 (FELUCCA):    fl_dsp_init / fl_dsp_set_param / fl_dsp_process + optional fl_dsp_midi / fl_dsp_transport
 *   - ABI 1 (HVCC_HEAVY): Heavy (hvcc) hv_*_new / hv_process(_Inline) + __hv_* MIDI/clock & @hv_param receivers
 *   - ABI 2 (FAUST_WASM): Faust -lang wasm init / compute / setParamValue + 1..32 poly voices & MPE
 *
 * Precompiled .wasm execution only (zero on-device .pd / .dsp / C compilation).
 * C-callable slot API (fl_userdsp_wasm_*) with zero-cost stubs when FL_USERDSP_WASM == 0.
 */
#ifndef UNLEASHED_USERDSP_WASM_H
#define UNLEASHED_USERDSP_WASM_H

#include <stdint.h>

#ifndef FL_USERDSP_WASM
#define FL_USERDSP_WASM 0
#endif

#ifndef FL_USERDSP_API
#  if defined(FL_USERDSP_EXPORT) && !defined(_WIN32)
#    define FL_USERDSP_API __attribute__((visibility("default")))
#  else
#    define FL_USERDSP_API
#  endif
#endif

#define FL_USERDSP_MAX_SLOTS    8u
#define FL_USERDSP_MAX_VOICES   32
#define FL_USERDSP_NUM_PARAMS   8

enum {
    FL_USERDSP_ABI_NONE    = -1,
    FL_USERDSP_ABI_FELUCCA = 0,
    FL_USERDSP_ABI_HVCC    = 1,
    FL_USERDSP_ABI_FAUST   = 2
};

enum {
    FL_USERDSP_MODE_SYNTH  = 0,
    FL_USERDSP_MODE_INSERT = 1
};

enum {
    FL_USERDSP_CH_ALL    = 0,
    FL_USERDSP_CH_MPE    = 17,
    FL_USERDSP_CH_ACTIVE = 18
};

#ifdef __cplusplus
extern "C" {
#endif

#if FL_USERDSP_WASM

FL_USERDSP_API int      fl_userdsp_wasm_load_file(uint32_t slot, const char *path, char *err, uint32_t err_cap);
FL_USERDSP_API int      fl_userdsp_wasm_load_bytes(uint32_t slot, const uint8_t *bytes, uint32_t len,
                                                   const char *label, const char *meta_json,
                                                   char *err, uint32_t err_cap);
FL_USERDSP_API void     fl_userdsp_wasm_unload(uint32_t slot);
FL_USERDSP_API int      fl_userdsp_wasm_is_loaded(uint32_t slot);
FL_USERDSP_API int      fl_userdsp_wasm_is_bypassed(uint32_t slot);
FL_USERDSP_API int      fl_userdsp_wasm_abi(uint32_t slot);
FL_USERDSP_API int      fl_userdsp_wasm_mode(uint32_t slot);
FL_USERDSP_API void     fl_userdsp_wasm_set_sample_rate(uint32_t slot, int sr);
FL_USERDSP_API void     fl_userdsp_wasm_set_mode(uint32_t slot, int mode);
FL_USERDSP_API void     fl_userdsp_wasm_set_bypass(uint32_t slot, int bypass);
FL_USERDSP_API void     fl_userdsp_wasm_set_param(uint32_t slot, int idx, float v01);
FL_USERDSP_API float    fl_userdsp_wasm_get_param(uint32_t slot, int idx);
FL_USERDSP_API void     fl_userdsp_wasm_set_channel_filter(uint32_t slot, int ch);
FL_USERDSP_API void     fl_userdsp_wasm_set_active_channel(uint32_t slot, int ch1);
FL_USERDSP_API void     fl_userdsp_wasm_set_poly_voices(uint32_t slot, int voices);
FL_USERDSP_API int      fl_userdsp_wasm_poly_voices(uint32_t slot);
FL_USERDSP_API void     fl_userdsp_wasm_set_mpe_bend_range(uint32_t slot, int semis);
FL_USERDSP_API void     fl_userdsp_wasm_set_param_cc(uint32_t slot, int idx, int cc);
FL_USERDSP_API void     fl_userdsp_wasm_set_dry_wet(uint32_t slot, float mix01);
FL_USERDSP_API void     fl_userdsp_wasm_set_transport(uint32_t slot, float bpm, int playing, float beat_pos);
FL_USERDSP_API int      fl_userdsp_wasm_push_midi(uint32_t slot, uint8_t status, uint8_t d1, uint8_t d2);
FL_USERDSP_API int      fl_userdsp_wasm_process(uint32_t slot, float *l, float *r, uint32_t nframes);
FL_USERDSP_API int      fl_userdsp_wasm_status_json(uint32_t slot, char *out, uint32_t cap);
FL_USERDSP_API uint32_t fl_userdsp_wasm_module_hash(uint32_t slot);
FL_USERDSP_API int      fl_userdsp_wasm_is_trapped(uint32_t slot);
FL_USERDSP_API uint32_t fl_userdsp_wasm_trap_count(uint32_t slot);
FL_USERDSP_API uint32_t fl_userdsp_wasm_midi_rx_count(uint32_t slot);

#else /* !FL_USERDSP_WASM: zero-cost stubs for constrained/single-file C targets */

static inline int fl_userdsp_wasm_load_file(uint32_t s, const char *p, char *e, uint32_t c)
{ (void)s; (void)p; if (e && c) e[0] = '\0'; return 0; }
static inline int fl_userdsp_wasm_load_bytes(uint32_t s, const uint8_t *b, uint32_t l, const char *lbl, const char *m, char *e, uint32_t c)
{ (void)s; (void)b; (void)l; (void)lbl; (void)m; if (e && c) e[0] = '\0'; return 0; }
static inline void fl_userdsp_wasm_unload(uint32_t s) { (void)s; }
static inline int fl_userdsp_wasm_is_loaded(uint32_t s) { (void)s; return 0; }
static inline int fl_userdsp_wasm_is_bypassed(uint32_t s) { (void)s; return 0; }
static inline int fl_userdsp_wasm_abi(uint32_t s) { (void)s; return FL_USERDSP_ABI_NONE; }
static inline int fl_userdsp_wasm_mode(uint32_t s) { (void)s; return FL_USERDSP_MODE_SYNTH; }
static inline void fl_userdsp_wasm_set_sample_rate(uint32_t s, int sr) { (void)s; (void)sr; }
static inline void fl_userdsp_wasm_set_mode(uint32_t s, int m) { (void)s; (void)m; }
static inline void fl_userdsp_wasm_set_bypass(uint32_t s, int b) { (void)s; (void)b; }
static inline void fl_userdsp_wasm_set_param(uint32_t s, int i, float v) { (void)s; (void)i; (void)v; }
static inline float fl_userdsp_wasm_get_param(uint32_t s, int i) { (void)s; (void)i; return 0.0f; }
static inline void fl_userdsp_wasm_set_channel_filter(uint32_t s, int ch) { (void)s; (void)ch; }
static inline void fl_userdsp_wasm_set_active_channel(uint32_t s, int ch1) { (void)s; (void)ch1; }
static inline void fl_userdsp_wasm_set_poly_voices(uint32_t s, int v) { (void)s; (void)v; }
static inline int fl_userdsp_wasm_poly_voices(uint32_t s) { (void)s; return 0; }
static inline void fl_userdsp_wasm_set_mpe_bend_range(uint32_t s, int semis) { (void)s; (void)semis; }
static inline void fl_userdsp_wasm_set_param_cc(uint32_t s, int idx, int cc) { (void)s; (void)idx; (void)cc; }
static inline void fl_userdsp_wasm_set_dry_wet(uint32_t s, float w) { (void)s; (void)w; }
static inline void fl_userdsp_wasm_set_transport(uint32_t s, float b, int p, float bp) { (void)s; (void)b; (void)p; (void)bp; }
static inline int fl_userdsp_wasm_push_midi(uint32_t s, uint8_t st, uint8_t d1, uint8_t d2) { (void)s; (void)st; (void)d1; (void)d2; return 0; }
static inline int fl_userdsp_wasm_process(uint32_t s, float *l, float *r, uint32_t n) { (void)s; (void)l; (void)r; (void)n; return 0; }
static inline int fl_userdsp_wasm_status_json(uint32_t s, char *o, uint32_t c) { (void)s; if (o && c) o[0] = '\0'; return 0; }
static inline uint32_t fl_userdsp_wasm_module_hash(uint32_t s) { (void)s; return 0u; }
static inline int fl_userdsp_wasm_is_trapped(uint32_t s) { (void)s; return 0; }
static inline uint32_t fl_userdsp_wasm_trap_count(uint32_t s) { (void)s; return 0u; }
static inline uint32_t fl_userdsp_wasm_midi_rx_count(uint32_t s) { (void)s; return 0u; }

#endif /* FL_USERDSP_WASM */

#ifdef __cplusplus
} /* extern "C" */
#endif

#ifdef __cplusplus
#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

struct M3Environment;
struct M3Runtime;
struct M3Module;
struct M3Function;

namespace fl {

class FL_USERDSP_API UserDspWasm {
public:
    static constexpr uint32_t kMaxBlockFrames = 512;
    static constexpr int kNumParams = FL_USERDSP_NUM_PARAMS;
    static constexpr int kMaxPolyVoices = FL_USERDSP_MAX_VOICES;
    static constexpr uint32_t kMidiQueueSize = 512;

    static constexpr int kModeSynth = FL_USERDSP_MODE_SYNTH;
    static constexpr int kModeInsert = FL_USERDSP_MODE_INSERT;

    static constexpr int kAbiFelucca = FL_USERDSP_ABI_FELUCCA;
    static constexpr int kAbiHvccHeavy = FL_USERDSP_ABI_HVCC;
    static constexpr int kAbiFaustWasm = FL_USERDSP_ABI_FAUST;

    static constexpr int kChannelAll = FL_USERDSP_CH_ALL;
    static constexpr int kChannelMpe = FL_USERDSP_CH_MPE;
    static constexpr int kChannelActive = FL_USERDSP_CH_ACTIVE;

    struct ParamMeta {
        char name[32] = {};
        float min = 0.0f;
        float max = 1.0f;
        float def = 0.5f;
        int cc = -1;
        int idx = -1;
        uint32_t hvHash = 0;
        bool hasMeta = false;
    };

    struct MidiEvent {
        uint8_t status = 0;
        uint8_t d1 = 0;
        uint8_t d2 = 0;
    };

    UserDspWasm();
    ~UserDspWasm();

    UserDspWasm(const UserDspWasm &) = delete;
    UserDspWasm &operator=(const UserDspWasm &) = delete;

    bool loadFile(const char *path, char *err, uint32_t errCap);
    bool loadBytes(const uint8_t *bytes, uint32_t len, const char *label, char *err, uint32_t errCap);
    bool loadBytes(const uint8_t *bytes, uint32_t len, const char *label, const char *metaJson, char *err, uint32_t errCap);
    void unload();

    bool isLoaded() const { return loaded_.load(std::memory_order_acquire); }
    bool isBypassed() const { return bypassed_.load(std::memory_order_relaxed); }
    void setBypass(bool bypass) { bypassed_.store(bypass, std::memory_order_relaxed); }
    int mode() const { return mode_.load(std::memory_order_relaxed); }
    void setMode(int mode) { mode_.store(mode == kModeSynth ? kModeSynth : kModeInsert, std::memory_order_relaxed); }
    void setSampleRate(int sr);
    void setParam(int idx, float v01);
    float param(int idx) const;

    bool pushMidi(uint8_t status, uint8_t d1, uint8_t d2);
    void setChannelFilter(int ch);
    int channelFilter() const { return channelFilter_.load(std::memory_order_relaxed); }
    void setActiveChannel(int ch1);
    int activeChannel() const { return activeChannel_.load(std::memory_order_relaxed); }
    void setPolyVoices(int voices);
    int polyVoices() const { return polyVoices_.load(std::memory_order_relaxed); }
    void setMpeBendRange(int semis);
    int mpeBendRange() const { return mpeBendRange_.load(std::memory_order_relaxed); }
    void setParamCc(int idx, int cc);
    void setDryWet(float mix01);
    float dryWet() const { return dryWet_.load(std::memory_order_relaxed); }
    void setTransportState(float bpm, bool playing, float beatPos);

    int abi() const { return abi_.load(std::memory_order_relaxed); }
    bool isTrapped() const { return trapped_.load(std::memory_order_relaxed); }
    uint32_t trapCount() const { return trapCount_.load(std::memory_order_relaxed); }
    uint32_t moduleHash() const { return moduleHash_.load(std::memory_order_relaxed); }
    uint32_t midiRxCount() const { return midiRxCount_.load(std::memory_order_relaxed); }
    uint32_t lastBlockUs() const { return lastBlockUs_.load(std::memory_order_relaxed); }
    uint32_t maxBlockUs() const { return maxBlockUs_.load(std::memory_order_relaxed); }
    std::string statusJson() const;

    // Real-time safe block processing: never blocks on load/unload, catches traps & timeouts cleanly.
    bool process(float *L, float *R, uint32_t nframes);

private:
    struct FaustVoice {
        bool active = false;
        bool sustained = false;
        uint8_t note = 0;
        uint8_t channel = 0;
        uint64_t age = 0;
        float baseFreqHz = 440.0f;
        float bendSemis = 0.0f;
        float slide01 = 0.5f;
        float aftertouch01 = 0.0f;
    };

    struct Instance {
        M3Environment *env = nullptr;
        M3Runtime *rt = nullptr;
        M3Module *mod = nullptr;

        int abi = kAbiFelucca;

        // ABI_FELUCCA
        M3Function *fnInit = nullptr;
        M3Function *fnSetParam = nullptr;
        M3Function *fnProcess = nullptr;
        M3Function *fnMidi = nullptr;
        M3Function *fnTransport = nullptr;

        // ABI_HVCC_HEAVY
        M3Function *fnHvNew = nullptr;
        M3Function *fnHvProcess = nullptr;
        M3Function *fnHvSendFloat = nullptr;
        M3Function *fnHvSendBang = nullptr;
        M3Function *fnHvSendMsgV = nullptr;
        M3Function *fnHvSendMsgFF = nullptr;
        M3Function *fnHvSendMsgFFF = nullptr;
        M3Function *fnHvStringToHash = nullptr;
        M3Function *fnHvNumIn = nullptr;
        M3Function *fnHvNumOut = nullptr;
        bool hvProcessInline = false;
        bool hvProcessHasRet = false;
        bool hvMsgVTsF64 = true;
        bool hvMsgFFTsF64 = true;
        bool hvMsgFFFTsF64 = true;
        int hvNumIn = 2;
        int hvNumOut = 2;
        uint32_t hvCtxOff = 0;
        uint32_t hvNoteInHash = 0;
        uint32_t hvCtlInHash = 0;
        uint32_t hvBendInHash = 0;
        uint32_t hvTouchInHash = 0;
        uint32_t hvPolyTouchInHash = 0;
        uint32_t hvPgmInHash = 0;
        uint32_t hvMidiInHash = 0;
        uint32_t hvClockHash = 0;
        uint32_t hvStartHash = 0;
        uint32_t hvStopHash = 0;
        uint32_t hvContinueHash = 0;
        uint32_t hvClockBpmHash = 0;
        uint32_t hvTransportPlayHash = 0;
        float lastSentBpm = -1.0f;
        int lastSentPlaying = -1;

        // ABI_FAUST_WASM
        M3Function *fnFaustClassInit = nullptr;
        M3Function *fnFaustInit = nullptr;
        M3Function *fnFaustCompute = nullptr;
        M3Function *fnFaustSetParam = nullptr;
        M3Function *fnFaustGetNumIn = nullptr;
        M3Function *fnFaustGetNumOut = nullptr;
        M3Function *fnFaustGetSize = nullptr;
        bool faustParamF64 = false;
        bool faustPolyCapable = false;
        int faustNumInputs = 0;
        int faustNumOutputs = 2;
        uint32_t faustDspSize = 4096;
        uint32_t faustVoiceOff[kMaxPolyVoices] = {};
        int allocatedVoices = 1;
        int effectiveVoices = 1;
        int faustFreqIdx = -1;
        int faustGainIdx = -1;
        int faustGateIdx = -1;
        int faustChanPressIdx = -1;
        int faustPolyPressIdx = -1;
        int faustClockIdx = -1;
        int faustBpmIdx = -1;
        int faustTransportIdx = -1;
        float faustFreqMin = 20.0f;
        float faustFreqMax = 20000.0f;
        float faustGainMin = 0.0f;
        float faustGainMax = 1.0f;
        float faustChanPressMin = 0.0f;
        float faustChanPressMax = 1.0f;
        float faustPolyPressMin = 0.0f;
        float faustPolyPressMax = 1.0f;
        float faustClockMin = 0.0f;
        float faustClockMax = 1.0f;
        float faustBpmMin = 20.0f;
        float faustBpmMax = 300.0f;
        float faustTransportMin = 0.0f;
        float faustTransportMax = 1.0f;
        bool faustClockPulsed = false;
        FaustVoice voices[kMaxPolyVoices] = {};
        uint64_t voiceAge = 0;
        bool sustainDown = false;
        bool channelSustainDown[16] = {};
        float channelBendSemis[16] = {};
        float channelBendRangeSemis[16] = {};
        bool rpnBendRangeSet[16] = {};
        uint8_t rpnMsb[16] = {};
        uint8_t rpnLsb[16] = {};
        float channelAftertouch01[16] = {};
        float channelCc01[16][128] = {};

        // Linear memory scratch offsets
        std::vector<uint8_t> wasmBytes;
        uint32_t inLOff = 0;
        uint32_t inROff = 0;
        uint32_t outLOff = 0;
        uint32_t outROff = 0;
        uint32_t extraBufOff = 0;
        uint32_t inPtrsOff = 0;
        uint32_t outPtrsOff = 0;
        uint32_t scratchOff = 0;

        uint32_t hash = 0;
        std::string label;
        std::string metaName;
        uint32_t metaDspSize = 0;
        ParamMeta paramMeta[kNumParams] = {};
        ~Instance();
    };

    bool instantiate(std::vector<uint8_t> &&bytes, const char *label, const char *metaJson, char *err, uint32_t errCap);
    bool applyInitAndParamsLocked(Instance &inst, int sr);
    bool setParamLocked(Instance &inst, int idx, float v01);
    bool setParamVoiceLocked(Instance &inst, int voiceIdx, int idx, float v01);
    bool setParamVoiceRawLocked(Instance &inst, int voiceIdx, int faustIdx, float rawVal);
    void syncPolyVoicesLocked(Instance &inst);
    void applyTransportLocked(Instance &inst, bool force);
    void dispatchMidiLocked(Instance &inst, const MidiEvent &ev);
    bool popMidi(MidiEvent &ev);
    void clearMidiQueue();

    mutable std::mutex mu_;
    Instance *inst_ = nullptr;
    std::atomic<bool> loaded_{false};
    std::atomic<bool> bypassed_{false};
    std::atomic<int> mode_{kModeInsert};
    std::atomic<int> abi_{kAbiFelucca};
    std::atomic<int> sr_{44100};
    std::atomic<bool> srDirty_{false};
    std::atomic<int> channelFilter_{kChannelAll};
    std::atomic<int> activeChannel_{1};
    std::atomic<int> polyVoices_{4};
    std::atomic<int> mpeBendRange_{48};
    std::atomic<bool> polyDirty_{false};
    std::atomic<float> dryWet_{1.0f};
    std::atomic<float> transportBpm_{120.0f};
    std::atomic<bool> transportPlaying_{false};
    std::atomic<float> transportBeatPos_{0.0f};
    std::atomic<bool> transportDirty_{false};
    std::atomic<float> params_[kNumParams];
    std::atomic<bool> paramDirty_[kNumParams];
    std::atomic<int> paramCcOverride_[kNumParams];
    std::atomic<bool> trapped_{false};
    std::atomic<uint32_t> trapCount_{0};
    std::atomic<uint32_t> moduleHash_{0};
    std::atomic<uint32_t> midiRxCount_{0};
    std::atomic<uint32_t> lastBlockUs_{0};
    std::atomic<uint32_t> maxBlockUs_{0};
    std::string lastError_;

    // Lock-free SPSC MIDI ring (producer spinlock allows multi-thread pushMidi safely; audio thread popMidi is wait-free)
    std::array<MidiEvent, kMidiQueueSize> midiQ_{};
    std::atomic<uint32_t> midiW_{0};
    std::atomic<uint32_t> midiR_{0};
    std::atomic_flag midiPushLock_ = ATOMIC_FLAG_INIT;

    // Stage-3 DC blocker state (5 Hz mild HPF)
    float dcXL_ = 0.0f;
    float dcYL_ = 0.0f;
    float dcXR_ = 0.0f;
    float dcYR_ = 0.0f;
};

} // namespace fl
#endif /* __cplusplus */

#endif /* UNLEASHED_USERDSP_WASM_H */
