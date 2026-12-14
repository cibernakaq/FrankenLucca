/* SPDX-License-Identifier: ISC
 * Clean-room LV2 binary C ABI header for FrankenLucca Unleashed.
 * Covers Core LV2_Descriptor, URID Map/Unmap, Atom Sequence/MIDI, and State
 * compatible with Ardour, Carla, and Reaper on Windows and Linux (x86_64 / aarch64). */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) || defined(__CYGWIN__)
#  define LV2_SYMBOL_EXPORT __declspec(dllexport)
#else
#  define LV2_SYMBOL_EXPORT __attribute__((visibility("default")))
#endif

/* ---------- Standard LV2 URIs ---------- */
#define LV2_CORE_URI           "http://lv2plug.in/ns/lv2core"
#define LV2_URID__map          "http://lv2plug.in/ns/ext/urid#map"
#define LV2_URID__unmap        "http://lv2plug.in/ns/ext/urid#unmap"
#define LV2_ATOM__Atom         "http://lv2plug.in/ns/ext/atom#Atom"
#define LV2_ATOM__Chunk        "http://lv2plug.in/ns/ext/atom#Chunk"
#define LV2_ATOM__Sequence     "http://lv2plug.in/ns/ext/atom#Sequence"
#define LV2_ATOM__frameTime    "http://lv2plug.in/ns/ext/atom#frameTime"
#define LV2_MIDI__MidiEvent    "http://lv2plug.in/ns/ext/midi#MidiEvent"
#define LV2_STATE__interface   "http://lv2plug.in/ns/ext/state#interface"
#define LV2_STATE__StateChanged "http://lv2plug.in/ns/ext/state#StateChanged"
#define LV2_BUF_SIZE__boundedBlockLength "http://lv2plug.in/ns/ext/buf-size#boundedBlockLength"

/* ---------- Core LV2 Types ---------- */
typedef void *LV2_Handle;

typedef struct LV2_Feature {
    const char *URI;
    void *data;
} LV2_Feature;

typedef struct LV2_Descriptor {
    const char *URI;
    LV2_Handle (*instantiate)(const struct LV2_Descriptor *descriptor,
                              double sample_rate,
                              const char *bundle_path,
                              const LV2_Feature *const *features);
    void (*connect_port)(LV2_Handle instance, uint32_t port, void *data_location);
    void (*activate)(LV2_Handle instance);
    void (*run)(LV2_Handle instance, uint32_t sample_count);
    void (*deactivate)(LV2_Handle instance);
    void (*cleanup)(LV2_Handle instance);
    const void *(*extension_data)(const char *uri);
} LV2_Descriptor;

typedef const LV2_Descriptor *(*LV2_Descriptor_Function)(uint32_t index);

LV2_SYMBOL_EXPORT const LV2_Descriptor *lv2_descriptor(uint32_t index);

/* ---------- URID Extension ---------- */
typedef uint32_t LV2_URID;
typedef void *LV2_URID_Map_Handle;
typedef void *LV2_URID_Unmap_Handle;

typedef struct LV2_URID_Map {
    LV2_URID_Map_Handle handle;
    LV2_URID (*map)(LV2_URID_Map_Handle handle, const char *uri);
} LV2_URID_Map;

typedef struct LV2_URID_Unmap {
    LV2_URID_Unmap_Handle handle;
    const char *(*unmap)(LV2_URID_Unmap_Handle handle, LV2_URID urid);
} LV2_URID_Unmap;

/* ---------- Atom Extension ---------- */
typedef struct LV2_Atom {
    uint32_t size;
    uint32_t type;
} LV2_Atom;

typedef struct LV2_Atom_Sequence_Body {
    uint32_t unit;
    uint32_t pad;
} LV2_Atom_Sequence_Body;

typedef struct LV2_Atom_Sequence {
    LV2_Atom atom;
    LV2_Atom_Sequence_Body body;
} LV2_Atom_Sequence;

typedef struct LV2_Atom_Event {
    union {
        int64_t frames;
        double beats;
    } time;
    LV2_Atom body;
} LV2_Atom_Event;

static inline uint32_t lv2_atom_pad_size(uint32_t size) {
    return (size + 7u) & ~7u;
}

static inline LV2_Atom_Event *lv2_atom_sequence_begin(const LV2_Atom_Sequence_Body *body) {
    return (LV2_Atom_Event *)((const uint8_t *)body + sizeof(LV2_Atom_Sequence_Body));
}

static inline int lv2_atom_sequence_is_end(const LV2_Atom_Sequence_Body *body,
                                           uint32_t size,
                                           const LV2_Atom_Event *i) {
    return (const uint8_t *)i >= ((const uint8_t *)body + size);
}

static inline LV2_Atom_Event *lv2_atom_sequence_next(const LV2_Atom_Event *i) {
    return (LV2_Atom_Event *)((const uint8_t *)i + sizeof(LV2_Atom_Event) + lv2_atom_pad_size(i->body.size));
}

#define LV2_ATOM_SEQUENCE_FOREACH(seq, iter) \
    for (LV2_Atom_Event *(iter) = lv2_atom_sequence_begin(&(seq)->body); \
         !lv2_atom_sequence_is_end(&(seq)->body, (seq)->atom.size, (iter)); \
         (iter) = lv2_atom_sequence_next((iter)))

/* ---------- State Extension ---------- */
typedef void *LV2_State_Handle;

typedef enum {
    LV2_STATE_IS_POD = 1u << 0,
    LV2_STATE_IS_PORTABLE = 1u << 1,
    LV2_STATE_IS_NATIVE = 1u << 2
} LV2_State_Flags;

typedef enum {
    LV2_STATE_SUCCESS = 0,
    LV2_STATE_ERR_UNKNOWN = 1,
    LV2_STATE_ERR_BAD_TYPE = 2,
    LV2_STATE_ERR_BAD_FLAGS = 3,
    LV2_STATE_ERR_NO_FEATURE = 4,
    LV2_STATE_ERR_NO_PROPERTY = 5,
    LV2_STATE_ERR_NO_SPACE = 6
} LV2_State_Status;

typedef LV2_State_Status (*LV2_State_Store_Function)(
    LV2_State_Handle handle,
    uint32_t key,
    const void *value,
    size_t size,
    uint32_t type,
    uint32_t flags);

typedef const void *(*LV2_State_Retrieve_Function)(
    LV2_State_Handle handle,
    uint32_t key,
    size_t *size,
    uint32_t *type,
    uint32_t *flags);

typedef struct LV2_State_Interface {
    LV2_State_Status (*save)(LV2_Handle instance,
                             LV2_State_Store_Function store,
                             LV2_State_Handle handle,
                             uint32_t flags,
                             const LV2_Feature *const *features);
    LV2_State_Status (*restore)(LV2_Handle instance,
                                LV2_State_Retrieve_Function retrieve,
                                LV2_State_Handle handle,
                                uint32_t flags,
                                const LV2_Feature *const *features);
} LV2_State_Interface;

/* ---------- LV2 UI Extension ---------- */
#define LV2_UI_URI              "http://lv2plug.in/ns/extensions/ui"
#define LV2_UI__WindowsUI       LV2_UI_URI "#WindowsUI"
#define LV2_UI__X11UI           LV2_UI_URI "#X11UI"
#define LV2_UI__parent          LV2_UI_URI "#parent"
#define LV2_UI__resize          LV2_UI_URI "#resize"
#define LV2_UI__idleInterface   LV2_UI_URI "#idleInterface"
#define LV2_INSTANCE_ACCESS_URI "http://lv2plug.in/ns/ext/instance-access"

typedef void *LV2UI_Widget;
typedef void *LV2UI_Handle;
typedef void *LV2UI_Controller;
typedef void *LV2UI_Feature_Handle;

typedef void (*LV2UI_Write_Function)(
    LV2UI_Controller controller,
    uint32_t port_index,
    uint32_t buffer_size,
    uint32_t port_protocol,
    const void *buffer);

typedef struct LV2UI_Descriptor {
    const char *URI;
    LV2UI_Handle (*instantiate)(const struct LV2UI_Descriptor *descriptor,
                                const char *plugin_uri,
                                const char *bundle_path,
                                LV2UI_Write_Function write_function,
                                LV2UI_Controller controller,
                                LV2UI_Widget *widget,
                                const LV2_Feature *const *features);
    void (*cleanup)(LV2UI_Handle ui);
    void (*port_event)(LV2UI_Handle ui,
                       uint32_t port_index,
                       uint32_t buffer_size,
                       uint32_t format,
                       const void *buffer);
    const void *(*extension_data)(const char *uri);
} LV2UI_Descriptor;

typedef const LV2UI_Descriptor *(*LV2UI_Descriptor_Function)(uint32_t index);
LV2_SYMBOL_EXPORT const LV2UI_Descriptor *lv2ui_descriptor(uint32_t index);

typedef struct LV2UI_Idle_Interface {
    int (*idle)(LV2UI_Handle ui);
} LV2UI_Idle_Interface;

typedef struct LV2UI_Resize {
    LV2UI_Feature_Handle handle;
    int (*ui_resize)(LV2UI_Feature_Handle handle, int width, int height);
} LV2UI_Resize;

#ifdef __cplusplus
}
#endif
