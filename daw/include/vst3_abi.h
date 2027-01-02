/* SPDX-License-Identifier: GPL-3.0-only
 * Clean-room Steinberg VST3 COM binary ABI header for FrankenLucca Unleashed.
 * Implements exact C++ COM vtable layouts, TUID byte ordering (Windows COM vs Linux),
 * and standard VST3 interface IIDs with zero external SDK dependencies. */
#pragma once

#include <cstdint>
#include <cstring>

#if defined(_WIN32) || defined(__CYGWIN__)
#  define VST3_COM_COMPATIBLE 1
#  define VST3_API __stdcall
#  define VST3_EXPORT extern "C" __declspec(dllexport)
#else
#  define VST3_COM_COMPATIBLE 0
#  define VST3_API
#  define VST3_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace vst3 {

using int8 = int8_t;
using uint8 = uint8_t;
using int16 = int16_t;
using uint16 = uint16_t;
using int32 = int32_t;
using uint32 = uint32_t;
using int64 = int64_t;
using uint64 = uint64_t;
using TBool = uint8_t;
using char8 = char;
using char16 = char16_t;
using tresult = int32_t;
using ParamID = uint32_t;
using ParamValue = double;
using CtrlNumber = int16_t;
using Sample32 = float;
using Sample64 = double;
using SpeakerArrangement = uint64_t;
using TUID = int8_t[16];

#if VST3_COM_COMPATIBLE
enum : tresult {
    kNoInterface = static_cast<tresult>(0x80004002L),
    kResultOk = static_cast<tresult>(0x00000000L),
    kResultTrue = kResultOk,
    kResultFalse = static_cast<tresult>(0x00000001L),
    kInvalidArgument = static_cast<tresult>(0x80070057L),
    kNotImplemented = static_cast<tresult>(0x80004001L),
    kInternalError = static_cast<tresult>(0x80004005L),
    kNotInitialized = static_cast<tresult>(0x8000FFFFL),
    kOutOfMemory = static_cast<tresult>(0x8007000EL)
};
#else
enum : tresult {
    kNoInterface = -1,
    kResultOk = 0,
    kResultTrue = kResultOk,
    kResultFalse = 1,
    kInvalidArgument = 2,
    kNotImplemented = 3,
    kInternalError = 4,
    kNotInitialized = 5,
    kOutOfMemory = 6
};
#endif

#if VST3_COM_COMPATIBLE
#  define VST3_INLINE_UID(l1, l2, l3, l4) { \
    static_cast<int8_t>((static_cast<uint32_t>(l1) & 0x000000FFu)),       \
    static_cast<int8_t>((static_cast<uint32_t>(l1) & 0x0000FF00u) >> 8),  \
    static_cast<int8_t>((static_cast<uint32_t>(l1) & 0x00FF0000u) >> 16), \
    static_cast<int8_t>((static_cast<uint32_t>(l1) & 0xFF000000u) >> 24), \
    static_cast<int8_t>((static_cast<uint32_t>(l2) & 0x00FF0000u) >> 16), \
    static_cast<int8_t>((static_cast<uint32_t>(l2) & 0xFF000000u) >> 24), \
    static_cast<int8_t>((static_cast<uint32_t>(l2) & 0x000000FFu)),       \
    static_cast<int8_t>((static_cast<uint32_t>(l2) & 0x0000FF00u) >> 8),  \
    static_cast<int8_t>((static_cast<uint32_t>(l3) & 0xFF000000u) >> 24), \
    static_cast<int8_t>((static_cast<uint32_t>(l3) & 0x00FF0000u) >> 16), \
    static_cast<int8_t>((static_cast<uint32_t>(l3) & 0x0000FF00u) >> 8),  \
    static_cast<int8_t>((static_cast<uint32_t>(l3) & 0x000000FFu)),       \
    static_cast<int8_t>((static_cast<uint32_t>(l4) & 0xFF000000u) >> 24), \
    static_cast<int8_t>((static_cast<uint32_t>(l4) & 0x00FF0000u) >> 16), \
    static_cast<int8_t>((static_cast<uint32_t>(l4) & 0x0000FF00u) >> 8),  \
    static_cast<int8_t>((static_cast<uint32_t>(l4) & 0x000000FFu))        \
}
#else
#  define VST3_INLINE_UID(l1, l2, l3, l4) { \
    static_cast<int8_t>((static_cast<uint32_t>(l1) & 0xFF000000u) >> 24), \
    static_cast<int8_t>((static_cast<uint32_t>(l1) & 0x00FF0000u) >> 16), \
    static_cast<int8_t>((static_cast<uint32_t>(l1) & 0x0000FF00u) >> 8),  \
    static_cast<int8_t>((static_cast<uint32_t>(l1) & 0x000000FFu)),       \
    static_cast<int8_t>((static_cast<uint32_t>(l2) & 0xFF000000u) >> 24), \
    static_cast<int8_t>((static_cast<uint32_t>(l2) & 0x00FF0000u) >> 16), \
    static_cast<int8_t>((static_cast<uint32_t>(l2) & 0x0000FF00u) >> 8),  \
    static_cast<int8_t>((static_cast<uint32_t>(l2) & 0x000000FFu)),       \
    static_cast<int8_t>((static_cast<uint32_t>(l3) & 0xFF000000u) >> 24), \
    static_cast<int8_t>((static_cast<uint32_t>(l3) & 0x00FF0000u) >> 16), \
    static_cast<int8_t>((static_cast<uint32_t>(l3) & 0x0000FF00u) >> 8),  \
    static_cast<int8_t>((static_cast<uint32_t>(l3) & 0x000000FFu)),       \
    static_cast<int8_t>((static_cast<uint32_t>(l4) & 0xFF000000u) >> 24), \
    static_cast<int8_t>((static_cast<uint32_t>(l4) & 0x00FF0000u) >> 16), \
    static_cast<int8_t>((static_cast<uint32_t>(l4) & 0x0000FF00u) >> 8),  \
    static_cast<int8_t>((static_cast<uint32_t>(l4) & 0x000000FFu))        \
}
#endif

inline bool uidEqual(const TUID a, const TUID b) {
    return std::memcmp(a, b, sizeof(TUID)) == 0;
}

/* ---------- FUnknown ---------- */
struct FUnknown {
    virtual tresult VST3_API queryInterface(const TUID _iid, void **obj) = 0;
    virtual uint32 VST3_API addRef() = 0;
    virtual uint32 VST3_API release() = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x00000000, 0x00000000, 0xC0000000, 0x00000046);
};

/* ---------- IPluginBase ---------- */
struct IPluginBase : public FUnknown {
    virtual tresult VST3_API initialize(FUnknown *context) = 0;
    virtual tresult VST3_API terminate() = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x22888DDB, 0x156E45AE, 0x8358B348, 0x08190625);
};

/* ---------- IPluginFactory / 2 / 3 ---------- */
struct PFactoryInfo {
    enum FactoryFlags {
        kNoFlags = 0,
        kClassesDiscardable = 1 << 0,
        kLicenseCheck = 1 << 1,
        kComponentNonDiscardable = 1 << 3,
        kUnicode = 1 << 4
    };
    enum { kURLSize = 256, kEmailSize = 128, kNameSize = 64 };
    char8 vendor[kNameSize];
    char8 url[kURLSize];
    char8 email[kEmailSize];
    int32 flags;
};

struct PClassInfo {
    enum ClassCardinality { kManyInstances = 0x7FFFFFFF };
    enum { kCategorySize = 32, kNameSize = 64 };
    TUID cid;
    int32 cardinality;
    char8 category[kCategorySize];
    char8 name[kNameSize];
};

struct PClassInfo2 {
    enum { kVendorSize = 64, kVersionSize = 64, kSubCategoriesSize = 128 };
    TUID cid;
    int32 cardinality;
    char8 category[PClassInfo::kCategorySize];
    char8 name[PClassInfo::kNameSize];
    uint32 classFlags;
    char8 subCategories[kSubCategoriesSize];
    char8 vendor[kVendorSize];
    char8 version[kVersionSize];
    char8 sdkVersion[kVersionSize];
};

struct PClassInfoW {
    TUID cid;
    int32 cardinality;
    char8 category[PClassInfo::kCategorySize];
    char16 name[PClassInfo::kNameSize];
    uint32 classFlags;
    char8 subCategories[PClassInfo2::kSubCategoriesSize];
    char16 vendor[PClassInfo2::kVendorSize];
    char16 version[PClassInfo2::kVersionSize];
    char16 sdkVersion[PClassInfo2::kVersionSize];
};

struct IPluginFactory : public FUnknown {
    virtual tresult VST3_API getFactoryInfo(PFactoryInfo *info) = 0;
    virtual int32 VST3_API countClasses() = 0;
    virtual tresult VST3_API getClassInfo(int32 index, PClassInfo *info) = 0;
    virtual tresult VST3_API createInstance(const char8 *cid, const char8 *iid_, void **obj) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x7A4D811C, 0x52114A1F, 0xAED9D2EE, 0x0B43BF9F);
};

struct IPluginFactory2 : public IPluginFactory {
    virtual tresult VST3_API getClassInfo2(int32 index, PClassInfo2 *info) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x0007B650, 0xF24B4C0B, 0xA464EDB9, 0xF00B2ABB);
};

struct IPluginFactory3 : public IPluginFactory2 {
    virtual tresult VST3_API getClassInfoW(int32 index, PClassInfoW *info) = 0;
    virtual tresult VST3_API setHostContext(FUnknown *context) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x4555A2AB, 0xC1234E57, 0x9B122910, 0x36878931);
};

/* ---------- IBStream ---------- */
struct IBStream : public FUnknown {
    enum IStreamSeekMode { kIBSeekSet = 0, kIBSeekCur, kIBSeekEnd };
    virtual tresult VST3_API read(void *buffer, int32 numBytes, int32 *numBytesRead = nullptr) = 0;
    virtual tresult VST3_API write(void *buffer, int32 numBytes, int32 *numBytesWritten = nullptr) = 0;
    virtual tresult VST3_API seek(int64 pos, int32 mode, int64 *result = nullptr) = 0;
    virtual tresult VST3_API tell(int64 *pos) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0xC3BF6EA2, 0x30994752, 0x9B6BF990, 0x1EE33E9B);
};

/* ---------- IComponent ---------- */
using String128 = char16_t[128];

enum MediaTypes : int32 { kAudio = 0, kEvent, kNumMediaTypes };
enum BusDirections : int32 { kInput = 0, kOutput };
enum BusTypes : int32 { kMain = 0, kAux };
enum IoModes : int32 { kSimple = 0, kAdvanced, kOfflineProcessing };

struct BusInfo {
    enum BusFlags { kDefaultActive = 1 << 0, kIsControlVoltage = 1 << 1 };
    int32 mediaType;
    int32 direction;
    int32 channelCount;
    String128 name;
    int32 busType;
    uint32 flags;
};

struct RoutingInfo {
    int32 mediaType;
    int32 busIndex;
    int32 channel;
};

struct IComponent : public IPluginBase {
    virtual tresult VST3_API getControllerClassId(TUID classId) = 0;
    virtual tresult VST3_API setIoMode(int32 mode) = 0;
    virtual int32 VST3_API getBusCount(int32 type, int32 dir) = 0;
    virtual tresult VST3_API getBusInfo(int32 type, int32 dir, int32 index, BusInfo &bus) = 0;
    virtual tresult VST3_API getRoutingInfo(RoutingInfo &inInfo, RoutingInfo &outInfo) = 0;
    virtual tresult VST3_API activateBus(int32 type, int32 dir, int32 index, TBool state) = 0;
    virtual tresult VST3_API setActive(TBool state) = 0;
    virtual tresult VST3_API setState(IBStream *state) = 0;
    virtual tresult VST3_API getState(IBStream *state) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0xE831FF31, 0xF2D54301, 0x928EBBEE, 0x25697802);
};

/* ---------- IAudioProcessor ---------- */
enum SymbolicSampleSizes : int32 { kSample32 = 0, kSample64 };
enum ProcessModes : int32 { kRealtime = 0, kPrefetch, kOffline };
enum : SpeakerArrangement {
    kSpeakerL = 1ULL << 0,
    kSpeakerR = 1ULL << 1,
    kStereo = kSpeakerL | kSpeakerR,
    kAmbiFOA = (1ULL << 20) | (1ULL << 21) | (1ULL << 22) | (1ULL << 23),
    kAmbiHOA2 = (1ULL << 20) | (1ULL << 21) | (1ULL << 22) | (1ULL << 23) |
                (1ULL << 24) | (1ULL << 25) | (1ULL << 26) | (1ULL << 27) | (1ULL << 28)
};
enum : uint32 { kNoTail = 0, kInfiniteTail = 0xFFFFFFFFu };

struct ProcessSetup {
    int32 processMode;
    int32 symbolicSampleSize;
    int32 maxSamplesPerBlock;
    Sample64 sampleRate;
};

struct AudioBusBuffers {
    int32 numChannels;
    uint64 silenceFlags;
    union {
        Sample32 **channelBuffers32;
        Sample64 **channelBuffers64;
    };
};

struct IParamValueQueue : public FUnknown {
    virtual ParamID VST3_API getParameterId() = 0;
    virtual int32 VST3_API getPointCount() = 0;
    virtual tresult VST3_API getPoint(int32 index, int32 &sampleOffset, ParamValue &value) = 0;
    virtual tresult VST3_API addPoint(int32 sampleOffset, ParamValue value, int32 &index) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x01263A18, 0xED074F6F, 0x98C9D356, 0x4686F9BA);
};

struct IParameterChanges : public FUnknown {
    virtual int32 VST3_API getParameterCount() = 0;
    virtual IParamValueQueue *VST3_API getParameterData(int32 index) = 0;
    virtual IParamValueQueue *VST3_API addParameterData(const ParamID &id, int32 &index) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0xA4779663, 0x0BB64A56, 0xB44384A8, 0x466FEB9D);
};

struct NoteOnEvent {
    int16 channel;
    int16 pitch;
    float tuning;
    float velocity;
    int32 length;
    int32 noteId;
};

struct NoteOffEvent {
    int16 channel;
    int16 pitch;
    float velocity;
    int32 noteId;
    float tuning;
};

struct DataEvent {
    enum DataTypes { kMidiSysEx = 0 };
    uint32 size;
    uint32 type;
    const uint8 *bytes;
};

struct PolyPressureEvent {
    int16 channel;
    int16 pitch;
    float pressure;
    int32 noteId;
};

struct NoteExpressionValueEvent {
    uint32 typeId;
    int32 noteId;
    ParamValue value;
};

struct NoteExpressionTextEvent {
    uint32 typeId;
    int32 noteId;
    uint32 textLen;
    const char16 *text;
};

struct ChordEvent {
    int16 root;
    int16 bassNote;
    int16 mask;
    uint16 textLen;
    const char16 *text;
};

struct ScaleEvent {
    int16 root;
    int16 mask;
    uint16 textLen;
    const char16 *text;
};

struct LegacyMIDICCOutEvent {
    uint8 controlNumber;
    int8 channel;
    int8 value;
    int8 value2;
};

struct Event {
    enum EventFlags { kIsLive = 1 << 0, kUserReserved1 = 1 << 14, kUserReserved2 = 1 << 15 };
    enum EventTypes {
        kNoteOnEvent = 0,
        kNoteOffEvent = 1,
        kDataEvent = 2,
        kPolyPressureEvent = 3,
        kNoteExpressionValueEvent = 4,
        kNoteExpressionTextEvent = 5,
        kChordEvent = 6,
        kScaleEvent = 7,
        kLegacyMIDICCOutEvent = 65535
    };
    int32 busIndex;
    int32 sampleOffset;
    double ppqPosition;
    uint16 flags;
    uint16 type;
    union {
        NoteOnEvent noteOn;
        NoteOffEvent noteOff;
        DataEvent data;
        PolyPressureEvent polyPressure;
        NoteExpressionValueEvent noteExpressionValue;
        NoteExpressionTextEvent noteExpressionText;
        ChordEvent chord;
        ScaleEvent scale;
        LegacyMIDICCOutEvent midiCCOut;
    };
};

struct IEventList : public FUnknown {
    virtual int32 VST3_API getEventCount() = 0;
    virtual tresult VST3_API getEvent(int32 index, Event &e) = 0;
    virtual tresult VST3_API addEvent(Event &e) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x3A2C4214, 0x346349FE, 0xB2C4F397, 0xB9695A44);
};

struct FrameRate {
    uint32 framesPerSecond;
    uint32 flags;
};

struct Chord {
    uint8 keyNote;
    uint8 rootNote;
    int16 chordMask;
};

struct ProcessContext {
    enum StatesAndFlags {
        kPlaying = 1 << 1,
        kCycleActive = 1 << 2,
        kRecording = 1 << 3,
        kTempoValid = 1 << 10,
        kTimeSigValid = 1 << 13
    };
    uint32 state;
    double sampleRate;
    int64 projectTimeSamples;
    int64 systemTime;
    int64 continousTimeSamples;
    double projectTimeMusic;
    double barPositionMusic;
    double cycleStartMusic;
    double cycleEndMusic;
    double tempo;
    int32 timeSigNumerator;
    int32 timeSigDenominator;
    Chord chord;
    int32 smpteOffsetSubframes;
    FrameRate frameRate;
    int32 samplesToNextClock;
};

struct ProcessData {
    int32 processMode;
    int32 symbolicSampleSize;
    int32 numSamples;
    int32 numInputs;
    int32 numOutputs;
    AudioBusBuffers *inputs;
    AudioBusBuffers *outputs;
    IParameterChanges *inputParameterChanges;
    IParameterChanges *outputParameterChanges;
    IEventList *inputEvents;
    IEventList *outputEvents;
    ProcessContext *processContext;
};

struct IAudioProcessor : public FUnknown {
    virtual tresult VST3_API setBusArrangements(SpeakerArrangement *inputs, int32 numIns,
                                                SpeakerArrangement *outputs, int32 numOuts) = 0;
    virtual tresult VST3_API getBusArrangement(int32 dir, int32 index, SpeakerArrangement &arr) = 0;
    virtual tresult VST3_API canProcessSampleSize(int32 symbolicSampleSize) = 0;
    virtual uint32 VST3_API getLatencySamples() = 0;
    virtual tresult VST3_API setupProcessing(ProcessSetup &setup) = 0;
    virtual tresult VST3_API setProcessing(TBool state) = 0;
    virtual tresult VST3_API process(ProcessData &data) = 0;
    virtual uint32 VST3_API getTailSamples() = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x42043F99, 0xB7DA453C, 0xA569E79D, 0x9AAEC33D);
};

/* ---------- IEditController & IMidiMapping ---------- */
struct ParameterInfo {
    enum ParameterFlags {
        kNoFlags = 0,
        kCanAutomate = 1 << 0,
        kIsReadOnly = 1 << 1,
        kIsWrapAround = 1 << 2,
        kIsList = 1 << 3,
        kIsProgramChange = 1 << 15,
        kIsBypass = 1 << 16
    };
    ParamID id;
    String128 title;
    String128 shortTitle;
    String128 units;
    int32 stepCount;
    ParamValue defaultNormalizedValue;
    int32 unitId;
    int32 flags;
};

struct IComponentHandler : public FUnknown {
    virtual tresult VST3_API beginEdit(ParamID id) = 0;
    virtual tresult VST3_API performEdit(ParamID id, ParamValue valueNormalized) = 0;
    virtual tresult VST3_API endEdit(ParamID id) = 0;
    virtual tresult VST3_API restartComponent(int32 flags) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x93A0BEA3, 0x0BD045DB, 0x8E890B0C, 0xC1E46AC6);
};

/* ---------- IPlugView / IPlugFrame / ContentScaleSupport ---------- */
using FIDString = const char8 *;
static constexpr FIDString kPlatformTypeHWND = "HWND";
static constexpr FIDString kPlatformTypeX11EmbedWindowID = "X11EmbedWindowID";

struct ViewRect {
    int32 left{0};
    int32 top{0};
    int32 right{0};
    int32 bottom{0};
    int32 getWidth() const { return right - left; }
    int32 getHeight() const { return bottom - top; }
};

struct IPlugView;

struct IPlugFrame : public FUnknown {
    virtual tresult VST3_API resizeView(IPlugView *view, ViewRect *newSize) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x367FAF01, 0xAFA94693, 0x8D4AD2A0, 0x16887F4D);
};

struct IPlugView : public FUnknown {
    virtual tresult VST3_API isPlatformTypeSupported(FIDString type) = 0;
    virtual tresult VST3_API attached(void *parent, FIDString type) = 0;
    virtual tresult VST3_API removed() = 0;
    virtual tresult VST3_API onWheel(float distance) = 0;
    virtual tresult VST3_API onKeyDown(char16 key, int16 keyCode, int16 modifiers) = 0;
    virtual tresult VST3_API onKeyUp(char16 key, int16 keyCode, int16 modifiers) = 0;
    virtual tresult VST3_API getSize(ViewRect *size) = 0;
    virtual tresult VST3_API onSize(ViewRect *newSize) = 0;
    virtual tresult VST3_API onFocus(TBool state) = 0;
    virtual tresult VST3_API setFrame(IPlugFrame *frame) = 0;
    virtual tresult VST3_API canResize() = 0;
    virtual tresult VST3_API checkSizeConstraint(ViewRect *rect) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x5BC32507, 0xD06049EA, 0xA6151B52, 0x2B755B29);
};

struct IPlugViewContentScaleSupport : public FUnknown {
    using ScaleFactor = float;
    virtual tresult VST3_API setContentScaleFactor(ScaleFactor factor) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x65ED9690, 0x8AC44525, 0x8AADEF7A, 0x72EA703F);
};

struct IEditController : public IPluginBase {
    virtual tresult VST3_API setComponentState(IBStream *state) = 0;
    virtual tresult VST3_API setState(IBStream *state) = 0;
    virtual tresult VST3_API getState(IBStream *state) = 0;
    virtual int32 VST3_API getParameterCount() = 0;
    virtual tresult VST3_API getParameterInfo(int32 paramIndex, ParameterInfo &info) = 0;
    virtual tresult VST3_API getParamStringByValue(ParamID id, ParamValue valueNormalized, String128 string) = 0;
    virtual tresult VST3_API getParamValueByString(ParamID id, char16 *string, ParamValue &valueNormalized) = 0;
    virtual ParamValue VST3_API normalizedParamToPlain(ParamID id, ParamValue valueNormalized) = 0;
    virtual ParamValue VST3_API plainParamToNormalized(ParamID id, ParamValue plainValue) = 0;
    virtual ParamValue VST3_API getParamNormalized(ParamID id) = 0;
    virtual tresult VST3_API setParamNormalized(ParamID id, ParamValue value) = 0;
    virtual tresult VST3_API setComponentHandler(IComponentHandler *handler) = 0;
    virtual IPlugView *VST3_API createView(const char8 *name) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0xDCD7BBE3, 0x7742448D, 0xA874AACC, 0x979C759E);
};

struct IMidiMapping : public FUnknown {
    virtual tresult VST3_API getMidiControllerAssignment(int32 busIndex, int16 channel,
                                                         CtrlNumber midiControllerNumber, ParamID &id) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0xDF0FF9F7, 0x49B74669, 0xB63AB732, 0x7ADBF5E5);
};

/* Clean-room Steinberg::Linux IRunLoop / ITimerHandler for Linux VST3 GUI ticks. */
struct ITimerHandler : public FUnknown {
    virtual void VST3_API onTimer() = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x10BDD94F, 0x41424774, 0x821FAD8F, 0xECA72CA9);
};

struct IRunLoop : public FUnknown {
    virtual tresult VST3_API registerEventHandler(void *handler, int fd) = 0;
    virtual tresult VST3_API unregisterEventHandler(void *handler) = 0;
    virtual tresult VST3_API registerTimer(ITimerHandler *handler, uint64_t milliseconds) = 0;
    virtual tresult VST3_API unregisterTimer(ITimerHandler *handler) = 0;
    static constexpr TUID iid = VST3_INLINE_UID(0x18C35366, 0x97764F1A, 0x9B5B8385, 0x7A871389);
};

} /* namespace vst3 */

VST3_EXPORT vst3::IPluginFactory *VST3_API GetPluginFactory();
