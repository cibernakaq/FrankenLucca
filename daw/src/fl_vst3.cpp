/* SPDX-License-Identifier: GPL-3.0-only
 * Clean-room VST3 plugin wrapper for FrankenLucca Unleashed. */

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "vst3_abi.h"
#include "fl_daw_core.h"
#include "fl_daw_gui.h"

namespace {

using namespace vst3;

static const TUID kProcessorCID = VST3_INLINE_UID(0x464C554Cu, 0x56535433u, 0x4652414Eu, 0x4B454E31u);

static void copyAsciiTo16(char16 *dst, size_t cap, const char *src)
{
    size_t i = 0;
    if (!dst || cap == 0)
        return;
    if (src) {
        for (; i + 1 < cap && src[i]; ++i)
            dst[i] = static_cast<char16>(static_cast<unsigned char>(src[i]));
    }
    dst[i] = u'\0';
}

static void copyAsciiBounded(char *dst, size_t cap, const char *src)
{
    if (!dst || cap == 0)
        return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    std::strncpy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

class FlVst3View final
    : public IPlugView
    , public IPlugViewContentScaleSupport
{
public:
    FlVst3View(fl_daw_t *core, FUnknown *owner) : core_(core), owner_(owner) {
        if (owner_) owner_->addRef();
        if (core_) {
            gui_ = fl_daw_gui_create(core_);
            if (gui_)
                fl_daw_gui_get_preferred_size(gui_, &width_, &height_);
        }
    }

    ~FlVst3View() {
#if defined(__linux__)
        unregisterLinuxTimer();
#endif
        if (gui_) {
            fl_daw_gui_destroy(gui_);
            gui_ = nullptr;
        }
        if (owner_) {
            owner_->release();
            owner_ = nullptr;
        }
    }

#if defined(__linux__)
    void unregisterLinuxTimer() {
        if (runLoop_) {
            runLoop_->unregisterTimer(&timerBridge_);
            runLoop_->release();
            runLoop_ = nullptr;
        }
    }
#endif

    tresult VST3_API queryInterface(const TUID iid_, void **obj) override {
        if (!obj) return kInvalidArgument;
        if (uidEqual(iid_, FUnknown::iid) || uidEqual(iid_, IPlugView::iid)) {
            *obj = static_cast<IPlugView *>(this);
            addRef();
            return kResultOk;
        }
        if (uidEqual(iid_, IPlugViewContentScaleSupport::iid)) {
            *obj = static_cast<IPlugViewContentScaleSupport *>(this);
            addRef();
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }

    uint32 VST3_API addRef() override { return ++refCount_; }

    uint32 VST3_API release() override {
        uint32 r = --refCount_;
        if (r == 0) delete this;
        return r;
    }

    tresult VST3_API isPlatformTypeSupported(FIDString type) override {
        if (!type) return kInvalidArgument;
#if defined(_WIN32)
        return std::strcmp(type, kPlatformTypeHWND) == 0 ? kResultOk : kResultFalse;
#elif defined(__linux__)
        return std::strcmp(type, kPlatformTypeX11EmbedWindowID) == 0 ? kResultOk : kResultFalse;
#else
        return kResultFalse;
#endif
    }

    tresult VST3_API attached(void *parent, FIDString type) override {
        if (!gui_ || isPlatformTypeSupported(type) != kResultOk)
            return kResultFalse;
#if defined(_WIN32)
        if (!fl_daw_gui_attach_win32(gui_, parent))
            return kInternalError;
#elif defined(__linux__)
        if (!fl_daw_gui_attach_x11(gui_, reinterpret_cast<uintptr_t>(parent)))
            return kInternalError;
        if (frame_ && !runLoop_) {
            void *rl = nullptr;
            if (frame_->queryInterface(IRunLoop::iid, &rl) == kResultOk && rl) {
                runLoop_ = static_cast<IRunLoop *>(rl);
                runLoop_->registerTimer(&timerBridge_, 33u);
            }
        }
#endif
        fl_daw_gui_set_size(gui_, width_, height_);
        fl_daw_gui_set_visible(gui_, 1);
        return kResultOk;
    }

    tresult VST3_API removed() override {
#if defined(__linux__)
        unregisterLinuxTimer();
#endif
        if (gui_)
            fl_daw_gui_detach(gui_);
        return kResultOk;
    }

    tresult VST3_API onWheel(float distance) override {
        if (gui_)
            fl_daw_gui_mouse_wheel(gui_, width_ / 2, height_ / 2, distance);
        return kResultOk;
    }

    tresult VST3_API onKeyDown(char16 key, int16 keyCode, int16 modifiers) override {
        (void)keyCode; (void)modifiers;
        if (gui_)
            return fl_daw_gui_key(gui_, int(key), 1) ? kResultOk : kResultFalse;
        return kResultFalse;
    }

    tresult VST3_API onKeyUp(char16 key, int16 keyCode, int16 modifiers) override {
        (void)keyCode; (void)modifiers;
        if (gui_)
            return fl_daw_gui_key(gui_, int(key), 0) ? kResultOk : kResultFalse;
        return kResultFalse;
    }

    tresult VST3_API getSize(ViewRect *size) override {
        if (!size) return kInvalidArgument;
        size->left = 0;
        size->top = 0;
        size->right = width_;
        size->bottom = height_;
        return kResultOk;
    }

    tresult VST3_API onSize(ViewRect *newSize) override {
        if (!newSize) return kInvalidArgument;
        width_ = newSize->getWidth();
        height_ = newSize->getHeight();
        if (gui_)
            fl_daw_gui_set_size(gui_, width_, height_);
        return kResultOk;
    }

    tresult VST3_API onFocus(TBool state) override {
        (void)state;
        return kResultOk;
    }

    tresult VST3_API setFrame(IPlugFrame *frame) override {
        frame_ = frame;
        return kResultOk;
    }

    tresult VST3_API canResize() override {
        return kResultOk;
    }

    tresult VST3_API checkSizeConstraint(ViewRect *rect) override {
        if (!rect) return kInvalidArgument;
        int32 w = rect->getWidth();
        int32 h = rect->getHeight();
        if (w < 680) w = 680;
        if (w > 3840) w = 3840;
        h = static_cast<int32>(std::llround(double(w) * double(FL_DAW_GUI_CANONICAL_H) / double(FL_DAW_GUI_CANONICAL_W)));
        rect->right = rect->left + w;
        rect->bottom = rect->top + h;
        return kResultOk;
    }

    tresult VST3_API setContentScaleFactor(ScaleFactor factor) override {
        if (gui_) {
            fl_daw_gui_set_scale(gui_, double(factor));
            int nw = FL_DAW_GUI_CANONICAL_W, nh = FL_DAW_GUI_CANONICAL_H;
            fl_daw_gui_get_preferred_size(gui_, &nw, &nh);
            width_ = nw;
            height_ = nh;
            if (frame_) {
                ViewRect r{0, 0, nw, nh};
                frame_->resizeView(this, &r);
            }
        }
        return kResultOk;
    }

private:
    std::atomic<uint32> refCount_{1};
    fl_daw_t *core_{nullptr};
    FUnknown *owner_{nullptr};
    fl_daw_gui_t *gui_{nullptr};
    IPlugFrame *frame_{nullptr};
#if defined(__linux__)
    class TimerBridge final : public ITimerHandler {
    public:
        explicit TimerBridge(FlVst3View *view) : view_(view) {}
        tresult VST3_API queryInterface(const TUID iid_, void **obj) override {
            if (!obj) return kInvalidArgument;
            if (uidEqual(iid_, FUnknown::iid) || uidEqual(iid_, ITimerHandler::iid)) {
                *obj = static_cast<ITimerHandler *>(this);
                addRef();
                return kResultOk;
            }
            *obj = nullptr;
            return kNoInterface;
        }
        uint32 VST3_API addRef() override { return view_->addRef(); }
        uint32 VST3_API release() override { return view_->release(); }
        void VST3_API onTimer() override {
            if (view_->gui_)
                fl_daw_gui_tick(view_->gui_);
        }
    private:
        FlVst3View *view_;
    };
    IRunLoop *runLoop_{nullptr};
    TimerBridge timerBridge_{this};
#endif
    int32 width_{FL_DAW_GUI_CANONICAL_W};
    int32 height_{FL_DAW_GUI_CANONICAL_H};
};

class FlVst3Plugin final
    : public IComponent
    , public IAudioProcessor
    , public IEditController
    , public IMidiMapping {
public:
    FlVst3Plugin() = default;
    ~FlVst3Plugin()
    {
        if (core_) {
            fl_daw_destroy(core_);
            core_ = nullptr;
        }
    }

    /* ---- FUnknown ---- */
    tresult VST3_API queryInterface(const TUID iid_, void **obj) override
    {
        if (!obj)
            return kInvalidArgument;
        if (uidEqual(iid_, FUnknown::iid) || uidEqual(iid_, IPluginBase::iid) || uidEqual(iid_, IComponent::iid)) {
            *obj = static_cast<IComponent *>(this);
            addRef();
            return kResultOk;
        }
        if (uidEqual(iid_, IAudioProcessor::iid)) {
            *obj = static_cast<IAudioProcessor *>(this);
            addRef();
            return kResultOk;
        }
        if (uidEqual(iid_, IEditController::iid)) {
            *obj = static_cast<IEditController *>(this);
            addRef();
            return kResultOk;
        }
        if (uidEqual(iid_, IMidiMapping::iid)) {
            *obj = static_cast<IMidiMapping *>(this);
            addRef();
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }

    uint32 VST3_API addRef() override
    {
        return ++refCount_;
    }

    uint32 VST3_API release() override
    {
        uint32 r = --refCount_;
        if (r == 0)
            delete this;
        return r;
    }

    /* ---- IPluginBase (shared by IComponent and IEditController) ---- */
    tresult VST3_API initialize(FUnknown *context) override
    {
        (void)context;
        if (!core_) {
            core_ = fl_daw_create(sampleRate_);
            if (!core_)
                return kInternalError;
        }
        initCount_++;
        return kResultOk;
    }

    tresult VST3_API terminate() override
    {
        if (initCount_ > 0 && --initCount_ > 0)
            return kResultOk;
        if (core_) {
            fl_daw_destroy(core_);
            core_ = nullptr;
        }
        handler_ = nullptr;
        return kResultOk;
    }

    /* ---- IComponent ---- */
    tresult VST3_API getControllerClassId(TUID classId) override
    {
        std::memset(classId, 0, sizeof(TUID));
        return kNoInterface;
    }

    tresult VST3_API setIoMode(int32 mode) override
    {
        (void)mode;
        return kResultOk;
    }

    int32 VST3_API getBusCount(int32 type, int32 dir) override
    {
        if (type == kAudio && dir == kInput)
            return 1;
        if (type == kAudio && dir == kOutput)
            return 3; /* 0: Main Stereo, 1: FOA 4ch, 2: HOA2 9ch */
        if (type == kEvent && (dir == kInput || dir == kOutput))
            return 1;
        return 0;
    }

    tresult VST3_API getBusInfo(int32 type, int32 dir, int32 index, BusInfo &bus) override
    {
        std::memset(&bus, 0, sizeof(bus));
        if (type == kAudio && dir == kInput && index == 0) {
            bus.mediaType = kAudio;
            bus.direction = kInput;
            bus.channelCount = 2;
            copyAsciiTo16(bus.name, 128, "Sidechain / Audio In");
            bus.busType = kAux;
            bus.flags = 0;
            return kResultOk;
        }
        if (type == kAudio && dir == kOutput) {
            bus.mediaType = kAudio;
            bus.direction = kOutput;
            if (index == 0) {
                bus.channelCount = 2;
                copyAsciiTo16(bus.name, 128, "Main Stereo Out");
                bus.busType = kMain;
                bus.flags = BusInfo::kDefaultActive;
                return kResultOk;
            }
            if (index == 1) {
                bus.channelCount = 4;
                copyAsciiTo16(bus.name, 128, "Ambisonics FOA Out (ACN/SN3D)");
                bus.busType = kAux;
                bus.flags = 0;
                return kResultOk;
            }
            if (index == 2) {
                bus.channelCount = 9;
                copyAsciiTo16(bus.name, 128, "Ambisonics HOA2 Out (ACN/SN3D)");
                bus.busType = kAux;
                bus.flags = 0;
                return kResultOk;
            }
            return kInvalidArgument;
        }
        if (index != 0)
            return kInvalidArgument;
        if (type == kEvent && dir == kInput) {
            bus.mediaType = kEvent;
            bus.direction = kInput;
            bus.channelCount = 16;
            copyAsciiTo16(bus.name, 128, "MIDI In");
            bus.busType = kMain;
            bus.flags = BusInfo::kDefaultActive;
            return kResultOk;
        }
        if (type == kEvent && dir == kOutput) {
            bus.mediaType = kEvent;
            bus.direction = kOutput;
            bus.channelCount = 16;
            copyAsciiTo16(bus.name, 128, "MIDI / SysEx Out");
            bus.busType = kMain;
            bus.flags = BusInfo::kDefaultActive;
            return kResultOk;
        }
        return kInvalidArgument;
    }

    tresult VST3_API getRoutingInfo(RoutingInfo &inInfo, RoutingInfo &outInfo) override
    {
        (void)inInfo;
        (void)outInfo;
        return kNotImplemented;
    }

    tresult VST3_API activateBus(int32 type, int32 dir, int32 index, TBool state) override
    {
        (void)type;
        (void)dir;
        (void)index;
        (void)state;
        return kResultOk;
    }

    tresult VST3_API setActive(TBool state) override
    {
        if (!core_)
            return kNotInitialized;
        if (state)
            fl_daw_activate(core_, sampleRate_);
        else
            fl_daw_deactivate(core_);
        return kResultOk;
    }

    tresult VST3_API setState(IBStream *state) override
    {
        if (!core_ || !state)
            return kInvalidArgument;
        uint32 len = 0;
        int32 nread = 0;
        if (state->read(&len, sizeof(len), &nread) != kResultOk || nread != sizeof(len))
            return kInternalError;
        uint32 cap = fl_daw_state_max_bytes();
        if (len == 0 || len > cap)
            return kInvalidArgument;
        uint8 *buf = static_cast<uint8 *>(std::malloc(len));
        if (!buf)
            return kOutOfMemory;
        uint32 total = 0;
        while (total < len) {
            int32 got = 0;
            tresult rc = state->read(buf + total, static_cast<int32>(len - total), &got);
            if (rc != kResultOk || got <= 0)
                break;
            total += static_cast<uint32>(got);
        }
        int ok = (total == len) ? fl_daw_state_load_f11(core_, buf, len) : 0;
        std::free(buf);
        return ok ? kResultOk : kInternalError;
    }

    static bool streamWriteAll(IBStream *state, const void *data, uint32 len)
    {
        const uint8 *p = static_cast<const uint8 *>(data);
        uint32 total = 0u;
        while (total < len) {
            int32 w = 0;
            tresult r = state->write(const_cast<uint8 *>(p + total), static_cast<int32>(len - total), &w);
            if (r != kResultOk || w <= 0)
                return false;
            total += static_cast<uint32>(w);
        }
        return true;
    }

    tresult VST3_API getState(IBStream *state) override
    {
        if (!core_ || !state)
            return kInvalidArgument;
        uint32 cap = fl_daw_state_max_bytes();
        uint8 *buf = static_cast<uint8 *>(std::malloc(cap));
        if (!buf)
            return kOutOfMemory;
        uint32 len = fl_daw_state_save_f11(core_, buf, cap);
        if (len == 0) {
            std::free(buf);
            return kInternalError;
        }
        bool ok = streamWriteAll(state, &len, sizeof(len)) && streamWriteAll(state, buf, len);
        std::free(buf);
        return ok ? kResultOk : kInternalError;
    }

    /* ---- IAudioProcessor ---- */
    tresult VST3_API setBusArrangements(SpeakerArrangement *inputs, int32 numIns,
                                        SpeakerArrangement *outputs, int32 numOuts) override
    {
        if (numOuts >= 1 && numOuts <= 3 && outputs && outputs[0] == kStereo) {
            if (numOuts >= 2 && outputs[1] != kAmbiFOA && outputs[1] != 0)
                return kResultFalse;
            if (numOuts >= 3 && outputs[2] != kAmbiHOA2 && outputs[2] != 0)
                return kResultFalse;
            if (numIns == 0) {
                inChannels_ = 0;
                return kResultOk;
            }
            if (numIns == 1 && inputs && (inputs[0] == kStereo || inputs[0] == kSpeakerL)) {
                inChannels_ = (inputs[0] == kStereo) ? 2 : 1;
                return kResultOk;
            }
        }
        return kResultFalse;
    }

    tresult VST3_API getBusArrangement(int32 dir, int32 index, SpeakerArrangement &arr) override
    {
        if (dir == kOutput && index == 0) {
            arr = kStereo;
            return kResultOk;
        }
        if (dir == kOutput && index == 1) {
            arr = kAmbiFOA;
            return kResultOk;
        }
        if (dir == kOutput && index == 2) {
            arr = kAmbiHOA2;
            return kResultOk;
        }
        if (dir == kInput && index == 0) {
            arr = (inChannels_ == 1) ? kSpeakerL : kStereo;
            return kResultOk;
        }
        return kInvalidArgument;
    }

    tresult VST3_API canProcessSampleSize(int32 symbolicSampleSize) override
    {
        return (symbolicSampleSize == kSample32 || symbolicSampleSize == kSample64)
            ? kResultOk : kNotImplemented;
    }

    uint32 VST3_API getLatencySamples() override { return 0; }

    tresult VST3_API setupProcessing(ProcessSetup &setup) override
    {
        sampleRate_ = setup.sampleRate > 1000.0 ? setup.sampleRate : 44100.0;
        const size_t maxBlk = (setup.maxSamplesPerBlock > 0) ? static_cast<size_t>(setup.maxSamplesPerBlock) : 4096u;
        const size_t cap = maxBlk < 4096u ? 4096u : maxBlk;
        tmpInL_.assign(cap, 0.0f);
        tmpInR_.assign(cap, 0.0f);
        tmpOutL_.assign(cap, 0.0f);
        tmpOutR_.assign(cap, 0.0f);
        if (core_)
            fl_daw_activate(core_, sampleRate_);
        return kResultOk;
    }

    tresult VST3_API setProcessing(TBool state) override
    {
        if (core_ && !state)
            fl_daw_reset(core_);
        return kResultOk;
    }

    tresult VST3_API process(ProcessData &data) override
    {
        if (!core_)
            return kNotInitialized;

        if (data.processContext && (data.processContext->state & ProcessContext::kTempoValid)) {
            double tempo = data.processContext->tempo;
            if (!hasHostBpm_ || std::fabs(tempo - lastHostBpm_) > 0.05) {
                lastHostBpm_ = tempo;
                hasHostBpm_ = true;
                fl_daw_set_param(core_, FL_DAW_PARAM_BPM, tempo);
            }
        }

        if (data.inputParameterChanges) {
            int32 pc = data.inputParameterChanges->getParameterCount();
            for (int32 i = 0; i < pc; ++i) {
                IParamValueQueue *q = data.inputParameterChanges->getParameterData(i);
                if (!q) continue;
                int32 npts = q->getPointCount();
                if (npts <= 0) continue;
                int32 offset = 0;
                ParamValue val = 0.0;
                if (q->getPoint(npts - 1, offset, val) == kResultOk) {
                    ParamID pid = q->getParameterId();
                    if (pid < FL_DAW_PARAM_COUNT)
                        fl_daw_set_param(core_, pid, normalizedParamToPlain(pid, val));
                }
            }
        }

        if (data.inputEvents) {
            int32 ec = data.inputEvents->getEventCount();
            for (int32 i = 0; i < ec; ++i) {
                Event ev{};
                if (data.inputEvents->getEvent(i, ev) != kResultOk)
                    continue;
                switch (ev.type) {
                case Event::kNoteOnEvent: {
                    uint8 ch = static_cast<uint8>(ev.noteOn.channel & 15);
                    uint8 key = static_cast<uint8>(ev.noteOn.pitch & 127);
                    long vel = std::lround(ev.noteOn.velocity * 127.0f);
                    if (vel < 1) vel = 1;
                    if (vel > 127) vel = 127;
                    fl_daw_midi_msg(core_, static_cast<uint8>(0x90u | ch), key, static_cast<uint8>(vel));
                    break;
                }
                case Event::kNoteOffEvent: {
                    uint8 ch = static_cast<uint8>(ev.noteOff.channel & 15);
                    uint8 key = static_cast<uint8>(ev.noteOff.pitch & 127);
                    fl_daw_midi_msg(core_, static_cast<uint8>(0x80u | ch), key, 0);
                    break;
                }
                case Event::kPolyPressureEvent: {
                    uint8 ch = static_cast<uint8>(ev.polyPressure.channel & 15);
                    uint8 key = static_cast<uint8>(ev.polyPressure.pitch & 127);
                    long pr = std::lround(ev.polyPressure.pressure * 127.0f);
                    if (pr < 0) pr = 0;
                    if (pr > 127) pr = 127;
                    fl_daw_midi_msg(core_, static_cast<uint8>(0xA0u | ch), key, static_cast<uint8>(pr));
                    break;
                }
                case Event::kDataEvent: {
                    if (ev.data.type == DataEvent::kMidiSysEx && ev.data.bytes && ev.data.size > 0)
                        fl_daw_sysex_in(core_, ev.data.bytes, ev.data.size);
                    break;
                }
                case Event::kLegacyMIDICCOutEvent: {
                    uint8 ch = static_cast<uint8>(ev.midiCCOut.channel & 15);
                    uint8 cc = ev.midiCCOut.controlNumber;
                    uint8 val = static_cast<uint8>(ev.midiCCOut.value & 127);
                    fl_daw_midi_msg(core_, static_cast<uint8>(0xB0u | ch), cc, val);
                    break;
                }
                default:
                    break;
                }
            }
        }

        if (data.numInputs > 0 && data.inputs && data.inputs[0].numChannels > 0 && data.numSamples > 0) {
            uint32 ns = static_cast<uint32>(data.numSamples);
            int32 nch = data.inputs[0].numChannels;
            uint64 silentMask = (nch >= 64) ? ~0ULL : ((1ULL << nch) - 1ULL);
            if ((data.inputs[0].silenceFlags & silentMask) != silentMask) {
                if (data.symbolicSampleSize == kSample32 && data.inputs[0].channelBuffers32) {
                    const float *inL = data.inputs[0].channelBuffers32[0];
                    const float *inR = (nch >= 2 && data.inputs[0].channelBuffers32[1])
                                     ? data.inputs[0].channelBuffers32[1] : inL;
                    if (inL || inR)
                        fl_daw_push_audio_in_f32(core_, inL, inR, ns);
                } else if (data.symbolicSampleSize == kSample64 && data.inputs[0].channelBuffers64) {
                    const double *dL = data.inputs[0].channelBuffers64[0];
                    const double *dR = (nch >= 2 && data.inputs[0].channelBuffers64[1])
                                     ? data.inputs[0].channelBuffers64[1] : dL;
                    const uint32 cap = static_cast<uint32>(tmpInL_.size());
                    if (cap > 0u) {
                        uint32 off = 0u;
                        while (off < ns) {
                            const uint32 chunk = (ns - off < cap) ? (ns - off) : cap;
                            for (uint32 k = 0; k < chunk; ++k) {
                                tmpInL_[k] = dL ? static_cast<float>(dL[off + k]) : 0.0f;
                                tmpInR_[k] = dR ? static_cast<float>(dR[off + k]) : 0.0f;
                            }
                            fl_daw_push_audio_in_f32(core_, tmpInL_.data(), tmpInR_.data(), chunk);
                            off += chunk;
                        }
                    }
                }
            }
        }

        if (data.numOutputs > 0 && data.outputs && data.outputs[0].numChannels >= 2 && data.numSamples > 0) {
            uint32 ns = static_cast<uint32>(data.numSamples);
            if (data.symbolicSampleSize == kSample32 && data.outputs[0].channelBuffers32) {
                fl_daw_process(core_,
                               data.outputs[0].channelBuffers32[0],
                               data.outputs[0].channelBuffers32[1],
                               ns);
            } else if (data.symbolicSampleSize == kSample64 && data.outputs[0].channelBuffers64 &&
                       data.outputs[0].channelBuffers64[0] && data.outputs[0].channelBuffers64[1]) {
                const uint32 cap = static_cast<uint32>(tmpOutL_.size());
                if (cap > 0u) {
                    uint32 off = 0u;
                    while (off < ns) {
                        const uint32 chunk = (ns - off < cap) ? (ns - off) : cap;
                        fl_daw_process(core_, tmpOutL_.data(), tmpOutR_.data(), chunk);
                        for (uint32 k = 0; k < chunk; ++k) {
                            data.outputs[0].channelBuffers64[0][off + k] = static_cast<double>(tmpOutL_[k]);
                            data.outputs[0].channelBuffers64[1][off + k] = static_cast<double>(tmpOutR_[k]);
                        }
                        off += chunk;
                    }
                }
            }
            /* Optional Aux Bus 1: 4-channel FOA (ACN/SN3D) */
            if (data.numOutputs > 1 && data.outputs[1].numChannels >= 4) {
                if (data.symbolicSampleSize == kSample32 && data.outputs[1].channelBuffers32) {
                    fl_daw_get_foa_block(core_,
                                         data.outputs[1].channelBuffers32[0],
                                         data.outputs[1].channelBuffers32[1],
                                         data.outputs[1].channelBuffers32[2],
                                         data.outputs[1].channelBuffers32[3],
                                         ns);
                } else if (data.symbolicSampleSize == kSample64 && data.outputs[1].channelBuffers64 &&
                           ns <= static_cast<uint32>(tmpAmbi_[0].size())) {
                    fl_daw_get_foa_block(core_, tmpAmbi_[0].data(), tmpAmbi_[1].data(),
                                         tmpAmbi_[2].data(), tmpAmbi_[3].data(), ns);
                    for (int ch = 0; ch < 4; ++ch) {
                        double *dst = data.outputs[1].channelBuffers64[ch];
                        if (!dst) continue;
                        for (uint32 k = 0; k < ns; ++k) dst[k] = static_cast<double>(tmpAmbi_[ch][k]);
                    }
                }
            }
            /* Optional Aux Bus 2: 9-channel HOA2 (ACN/SN3D) */
            if (data.numOutputs > 2 && data.outputs[2].numChannels >= 9) {
                if (data.symbolicSampleSize == kSample32 && data.outputs[2].channelBuffers32) {
                    float *ch9[9];
                    for (int c9 = 0; c9 < 9; ++c9)
                        ch9[c9] = data.outputs[2].channelBuffers32[c9];
                    fl_daw_get_hoa2_block(core_, ch9, ns);
                } else if (data.symbolicSampleSize == kSample64 && data.outputs[2].channelBuffers64 &&
                           ns <= static_cast<uint32>(tmpAmbi_[0].size())) {
                    float *ch9[9];
                    for (int c9 = 0; c9 < 9; ++c9)
                        ch9[c9] = tmpAmbi_[c9].data();
                    fl_daw_get_hoa2_block(core_, ch9, ns);
                    for (int c9 = 0; c9 < 9; ++c9) {
                        double *dst = data.outputs[2].channelBuffers64[c9];
                        if (!dst) continue;
                        for (uint32 k = 0; k < ns; ++k) dst[k] = static_cast<double>(tmpAmbi_[c9][k]);
                    }
                }
            }
        }

        if (data.outputEvents) {
            sxTxCount_ = 0;
            uint32 sxLen = 0;
            while (sxTxCount_ < kMaxSxOut &&
                   (sxLen = fl_daw_pop_sysex(core_, sxTxBuf_[sxTxCount_], sizeof(sxTxBuf_[0]))) > 0u) {
                Event ev{};
                ev.busIndex = 0;
                ev.sampleOffset = 0;
                ev.type = Event::kDataEvent;
                ev.data.size = sxLen;
                ev.data.type = DataEvent::kMidiSysEx;
                ev.data.bytes = sxTxBuf_[sxTxCount_];
                data.outputEvents->addEvent(ev);
                sxTxCount_++;
            }
        }

        return kResultOk;
    }

    uint32 VST3_API getTailSamples() override { return kInfiniteTail; }

    /* ---- IEditController ---- */
    tresult VST3_API setComponentState(IBStream *state) override
    {
        return setState(state);
    }

    int32 VST3_API getParameterCount() override
    {
        return FL_DAW_PARAM_COUNT;
    }

    tresult VST3_API getParameterInfo(int32 paramIndex, ParameterInfo &info) override
    {
        if (paramIndex < 0 || paramIndex >= FL_DAW_PARAM_COUNT)
            return kInvalidArgument;
        std::memset(&info, 0, sizeof(info));
        double lo = 0.0, hi = 1.0, def = 0.0;
        fl_daw_param_bounds(static_cast<uint32>(paramIndex), &lo, &hi, &def);
        info.id = static_cast<ParamID>(paramIndex);
        copyAsciiTo16(info.title, 128, fl_daw_param_name(static_cast<uint32>(paramIndex)));
        copyAsciiTo16(info.shortTitle, 128, fl_daw_param_name(static_cast<uint32>(paramIndex)));
        info.stepCount = (paramIndex == FL_DAW_PARAM_TRACK || paramIndex == FL_DAW_PARAM_ENGINE || paramIndex == FL_DAW_PARAM_BPM)
            ? static_cast<int32>(hi - lo) : 0;
        info.defaultNormalizedValue = (hi > lo) ? (def - lo) / (hi - lo) : 0.0;
        info.flags = ParameterInfo::kCanAutomate;
        return kResultOk;
    }

    tresult VST3_API getParamStringByValue(ParamID id, ParamValue valueNormalized, String128 string) override
    {
        if (id >= FL_DAW_PARAM_COUNT)
            return kInvalidArgument;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.1f", normalizedParamToPlain(id, valueNormalized));
        copyAsciiTo16(string, 128, buf);
        return kResultOk;
    }

    tresult VST3_API getParamValueByString(ParamID id, char16 *string, ParamValue &valueNormalized) override
    {
        if (id >= FL_DAW_PARAM_COUNT || !string)
            return kInvalidArgument;
        char buf[64];
        size_t i = 0;
        for (; i + 1 < sizeof(buf) && string[i]; ++i)
            buf[i] = static_cast<char>(string[i] & 0x7Fu);
        buf[i] = '\0';
        valueNormalized = plainParamToNormalized(id, std::atof(buf));
        return kResultOk;
    }

    ParamValue VST3_API normalizedParamToPlain(ParamID id, ParamValue valueNormalized) override
    {
        double lo = 0.0, hi = 1.0, def = 0.0;
        fl_daw_param_bounds(id, &lo, &hi, &def);
        if (valueNormalized < 0.0) valueNormalized = 0.0;
        if (valueNormalized > 1.0) valueNormalized = 1.0;
        return lo + valueNormalized * (hi - lo);
    }

    ParamValue VST3_API plainParamToNormalized(ParamID id, ParamValue plainValue) override
    {
        double lo = 0.0, hi = 1.0, def = 0.0;
        fl_daw_param_bounds(id, &lo, &hi, &def);
        if (hi <= lo) return 0.0;
        double n = (plainValue - lo) / (hi - lo);
        if (n < 0.0) n = 0.0;
        if (n > 1.0) n = 1.0;
        return n;
    }

    ParamValue VST3_API getParamNormalized(ParamID id) override
    {
        if (!core_ || id >= FL_DAW_PARAM_COUNT)
            return 0.0;
        return plainParamToNormalized(id, fl_daw_get_param(core_, id));
    }

    tresult VST3_API setParamNormalized(ParamID id, ParamValue value) override
    {
        if (!core_ || id >= FL_DAW_PARAM_COUNT)
            return kInvalidArgument;
        fl_daw_set_param(core_, id, normalizedParamToPlain(id, value));
        return kResultOk;
    }

    tresult VST3_API setComponentHandler(IComponentHandler *handler) override
    {
        handler_ = handler;
        return kResultOk;
    }

    IPlugView *VST3_API createView(const char8 *name) override
    {
        if (!core_)
            return nullptr;
        if (!name || std::strcmp(name, "editor") == 0)
            return new FlVst3View(core_, static_cast<IComponent *>(this));
        return nullptr;
    }

    /* ---- IMidiMapping ---- */
    tresult VST3_API getMidiControllerAssignment(int32 busIndex, int16 channel,
                                                 CtrlNumber midiControllerNumber, ParamID &id) override
    {
        (void)channel;
        if (busIndex != 0)
            return kResultFalse;
        if (midiControllerNumber >= 56 && midiControllerNumber <= 63) {
            id = static_cast<ParamID>(FL_DAW_PARAM_MACRO0 + (midiControllerNumber - 56));
            return kResultOk;
        }
        return kResultFalse;
    }

private:
    static constexpr uint32 kMaxSxOut = 8;
    std::atomic<uint32> refCount_{1};
    uint32 initCount_{0};
    fl_daw_t *core_{nullptr};
    double sampleRate_{44100.0};
    double lastHostBpm_{120.0};
    bool hasHostBpm_{false};
    int32 inChannels_{2};
    IComponentHandler *handler_{nullptr};
    uint8 sxTxBuf_[kMaxSxOut][8192]{};
    uint32 sxTxCount_{0};
    std::vector<float> tmpInL_{std::vector<float>(4096, 0.0f)};
    std::vector<float> tmpInR_{std::vector<float>(4096, 0.0f)};
    std::vector<float> tmpOutL_{std::vector<float>(4096, 0.0f)};
    std::vector<float> tmpOutR_{std::vector<float>(4096, 0.0f)};
    std::vector<float> tmpAmbi_[9]{
        std::vector<float>(4096, 0.0f), std::vector<float>(4096, 0.0f), std::vector<float>(4096, 0.0f),
        std::vector<float>(4096, 0.0f), std::vector<float>(4096, 0.0f), std::vector<float>(4096, 0.0f),
        std::vector<float>(4096, 0.0f), std::vector<float>(4096, 0.0f), std::vector<float>(4096, 0.0f)
    };
};

class FlVst3Factory final : public IPluginFactory3 {
public:
    tresult VST3_API queryInterface(const TUID iid_, void **obj) override
    {
        if (!obj)
            return kInvalidArgument;
        if (uidEqual(iid_, FUnknown::iid) || uidEqual(iid_, IPluginFactory::iid) ||
            uidEqual(iid_, IPluginFactory2::iid) || uidEqual(iid_, IPluginFactory3::iid)) {
            *obj = static_cast<IPluginFactory3 *>(this);
            addRef();
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }

    uint32 VST3_API addRef() override { return 1; }
    uint32 VST3_API release() override { return 1; }

    tresult VST3_API getFactoryInfo(PFactoryInfo *info) override
    {
        if (!info)
            return kInvalidArgument;
        std::memset(info, 0, sizeof(*info));
        copyAsciiBounded(info->vendor, sizeof(info->vendor), "Hugelton Instruments / FrankenLucca Unleashed");
        copyAsciiBounded(info->url, sizeof(info->url), "https://cibernakaq.github.io/FrankenLucca/");
        copyAsciiBounded(info->email, sizeof(info->email), "dev@hugelton.org");
        info->flags = PFactoryInfo::kUnicode;
        return kResultOk;
    }

    int32 VST3_API countClasses() override { return 1; }

#ifndef FL_DAW_VERSION_STR
#define FL_DAW_VERSION_STR "5.70.0"
#endif

    tresult VST3_API getClassInfo(int32 index, PClassInfo *info) override
    {
        if (index != 0 || !info)
            return kInvalidArgument;
        std::memset(info, 0, sizeof(*info));
        std::memcpy(info->cid, kProcessorCID, sizeof(TUID));
        info->cardinality = 1;
        copyAsciiBounded(info->category, sizeof(info->category), "Audio Module Class");
        copyAsciiBounded(info->name, sizeof(info->name), "FrankenLucca Unleashed");
        return kResultOk;
    }

    tresult VST3_API getClassInfo2(int32 index, PClassInfo2 *info) override
    {
        if (index != 0 || !info)
            return kInvalidArgument;
        std::memset(info, 0, sizeof(*info));
        std::memcpy(info->cid, kProcessorCID, sizeof(TUID));
        info->cardinality = 1;
        copyAsciiBounded(info->category, sizeof(info->category), "Audio Module Class");
        copyAsciiBounded(info->name, sizeof(info->name), "FrankenLucca Unleashed");
        info->classFlags = 0u; /* single-component non-distributable */
        copyAsciiBounded(info->subCategories, sizeof(info->subCategories), "Instrument|Synth");
        copyAsciiBounded(info->vendor, sizeof(info->vendor), "Hugelton Instruments / Felucca Unleashed");
        copyAsciiBounded(info->version, sizeof(info->version), FL_DAW_VERSION_STR);
        copyAsciiBounded(info->sdkVersion, sizeof(info->sdkVersion), "VST 3.7.9");
        return kResultOk;
    }

    tresult VST3_API getClassInfoW(int32 index, PClassInfoW *info) override
    {
        if (index != 0 || !info)
            return kInvalidArgument;
        std::memset(info, 0, sizeof(*info));
        std::memcpy(info->cid, kProcessorCID, sizeof(TUID));
        info->cardinality = 1;
        copyAsciiBounded(info->category, sizeof(info->category), "Audio Module Class");
        copyAsciiTo16(info->name, PClassInfo::kNameSize, "FrankenLucca Unleashed");
        info->classFlags = 0u;
        copyAsciiBounded(info->subCategories, sizeof(info->subCategories), "Instrument|Synth");
        copyAsciiTo16(info->vendor, PClassInfo2::kVendorSize, "Hugelton Instruments / Felucca Unleashed");
        copyAsciiTo16(info->version, PClassInfo2::kVersionSize, FL_DAW_VERSION_STR);
        copyAsciiTo16(info->sdkVersion, PClassInfo2::kVersionSize, "VST 3.7.9");
        return kResultOk;
    }

    tresult VST3_API setHostContext(FUnknown *context) override
    {
        (void)context;
        return kResultOk;
    }

    tresult VST3_API createInstance(const char8 *cid, const char8 *iid_, void **obj) override
    {
        if (!cid || !iid_ || !obj)
            return kInvalidArgument;
        *obj = nullptr;
        if (std::memcmp(cid, kProcessorCID, sizeof(TUID)) != 0)
            return kNoInterface;
        FlVst3Plugin *plug = new FlVst3Plugin();
        tresult rc = plug->queryInterface(reinterpret_cast<const int8 *>(iid_), obj);
        plug->release();
        return rc;
    }
};

static FlVst3Factory g_vst3Factory;

} /* namespace */

VST3_EXPORT vst3::IPluginFactory *VST3_API GetPluginFactory()
{
    return &g_vst3Factory;
}

#if defined(_WIN32) || defined(__CYGWIN__)
VST3_EXPORT bool VST3_API InitDll() { return true; }
VST3_EXPORT bool VST3_API ExitDll() { return true; }
#else
VST3_EXPORT bool ModuleEntry(void *sharedLibraryHandle)
{
    (void)sharedLibraryHandle;
    return true;
}
VST3_EXPORT bool ModuleExit() { return true; }
#endif
