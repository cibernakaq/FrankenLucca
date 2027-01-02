/* SPDX-License-Identifier: GPL-3.0-only
 * LV2 plugin wrapper for FrankenLucca Unleashed (Windows & Linux x86_64/aarch64). */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "lv2_abi.h"
#include "fl_daw_core.h"
#include "fl_daw_gui.h"

#define FL_LV2_URI       "https://hugelton.org/plugins/frankenlucca"
#define FL_LV2_UI_URI    "https://hugelton.org/plugins/frankenlucca#ui"
#define FL_LV2_STATE_KEY "https://hugelton.org/plugins/frankenlucca#state"

enum {
    PORT_OUT_L = 0,
    PORT_OUT_R = 1,
    PORT_MIDI_IN = 2,
    PORT_MIDI_OUT = 3,
    PORT_MACRO_0 = 4,
    PORT_MACRO_7 = 11,
    PORT_TRACK = 12,
    PORT_ENGINE = 13,
    PORT_MASTER = 14,
    PORT_IN_L = 15,
    PORT_IN_R = 16,
    PORT_FOA_W = 17,
    PORT_FOA_Y = 18,
    PORT_FOA_Z = 19,
    PORT_FOA_X = 20,
    PORT_HOA_V = 21,
    PORT_HOA_T = 22,
    PORT_HOA_R = 23,
    PORT_HOA_S = 24,
    PORT_HOA_U = 25,
    PORT_COUNT = 26
};

typedef struct {
    fl_daw_t               *core;
    double                  sample_rate;
    float                  *out_l;
    float                  *out_r;
    float                  *out_ambi[9];
    const float            *in_l;
    const float            *in_r;
    const LV2_Atom_Sequence *midi_in;
    LV2_Atom_Sequence      *midi_out;
    const float            *ctrl[11]; /* 8 macros + track + engine + master */
    float                   last_ctrl[11];
    int                     ctrl_init[11];
    const LV2_URID_Map     *urid_map;
    LV2_URID                urid_midi_event;
    LV2_URID                urid_atom_seq;
    LV2_URID                urid_atom_chunk;
    LV2_URID                urid_state_key;
    uint8_t                 sx_buf[8192];
} fl_lv2_t;

static LV2_Handle fl_lv2_instantiate(const LV2_Descriptor *desc, double sample_rate,
                                     const char *bundle_path, const LV2_Feature *const *features)
{
    fl_lv2_t *inst;
    (void)desc;
    (void)bundle_path;
    inst = (fl_lv2_t *)calloc(1, sizeof *inst);
    if (!inst)
        return NULL;
    inst->sample_rate = sample_rate;
    if (features) {
        for (int i = 0; features[i]; i++) {
            if (strcmp(features[i]->URI, LV2_URID__map) == 0)
                inst->urid_map = (const LV2_URID_Map *)features[i]->data;
        }
    }
    if (inst->urid_map && inst->urid_map->map) {
        inst->urid_midi_event = inst->urid_map->map(inst->urid_map->handle, LV2_MIDI__MidiEvent);
        inst->urid_atom_seq   = inst->urid_map->map(inst->urid_map->handle, LV2_ATOM__Sequence);
        inst->urid_atom_chunk = inst->urid_map->map(inst->urid_map->handle, LV2_ATOM__Chunk);
        inst->urid_state_key  = inst->urid_map->map(inst->urid_map->handle, FL_LV2_STATE_KEY);
    }
    inst->core = fl_daw_create(sample_rate);
    if (!inst->core) {
        free(inst);
        return NULL;
    }
    return inst;
}

static void fl_lv2_connect_port(LV2_Handle handle, uint32_t port, void *data)
{
    fl_lv2_t *inst = (fl_lv2_t *)handle;
    if (!inst)
        return;
    switch (port) {
    case PORT_OUT_L:    inst->out_l = (float *)data; break;
    case PORT_OUT_R:    inst->out_r = (float *)data; break;
    case PORT_IN_L:     inst->in_l  = (const float *)data; break;
    case PORT_IN_R:     inst->in_r  = (const float *)data; break;
    case PORT_MIDI_IN:  inst->midi_in = (const LV2_Atom_Sequence *)data; break;
    case PORT_MIDI_OUT: inst->midi_out = (LV2_Atom_Sequence *)data; break;
    default:
        if (port >= PORT_FOA_W && port <= PORT_HOA_U)
            inst->out_ambi[port - PORT_FOA_W] = (float *)data;
        else if (port >= PORT_MACRO_0 && port <= PORT_MASTER)
            inst->ctrl[port - PORT_MACRO_0] = (const float *)data;
        break;
    }
}

static void fl_lv2_activate(LV2_Handle handle)
{
    fl_lv2_t *inst = (fl_lv2_t *)handle;
    if (inst && inst->core)
        fl_daw_activate(inst->core, inst->sample_rate);
}

static void fl_lv2_run(LV2_Handle handle, uint32_t sample_count)
{
    fl_lv2_t *inst = (fl_lv2_t *)handle;
    uint32_t i;
    if (!inst || !inst->core)
        return;

    /* Apply control ports only when changed so MIDI CC/SysEx state is preserved */
    for (i = 0; i < 11u; i++) {
        if (!inst->ctrl[i])
            continue;
        float v = *inst->ctrl[i];
        if (!inst->ctrl_init[i]) {
            inst->ctrl_init[i] = 1;
            inst->last_ctrl[i] = v;
            continue;
        }
        if (fabsf(v - inst->last_ctrl[i]) > 1e-5f) {
            inst->last_ctrl[i] = v;
            if (i < 8u)
                fl_daw_set_param(inst->core, i, (double)v);
            else if (i == 8u)
                fl_daw_set_param(inst->core, FL_DAW_PARAM_TRACK, (double)v);
            else if (i == 9u)
                fl_daw_set_param(inst->core, FL_DAW_PARAM_ENGINE, (double)v);
            else
                fl_daw_set_param(inst->core, FL_DAW_PARAM_MASTER, (double)v * 1023.0);
        }
    }

    /* Process incoming MIDI & SysEx Atom sequence */
    if (inst->midi_in && inst->midi_in->atom.size >= sizeof(LV2_Atom_Sequence_Body)) {
        LV2_ATOM_SEQUENCE_FOREACH(inst->midi_in, ev) {
            if (inst->urid_midi_event == 0u || ev->body.type == inst->urid_midi_event) {
                const uint8_t *msg = (const uint8_t *)(ev + 1);
                uint32_t sz = ev->body.size;
                if (sz > 0u && msg[0] == 0xF0u) {
                    fl_daw_sysex_in(inst->core, msg, sz);
                } else if (sz >= 1u) {
                    uint8_t d1 = sz > 1u ? msg[1] : 0u;
                    uint8_t d2 = sz > 2u ? msg[2] : 0u;
                    fl_daw_midi_msg(inst->core, msg[0], d1, d2);
                }
            }
        }
    }

    if ((inst->in_l || inst->in_r) && sample_count > 0u)
        fl_daw_push_audio_in_f32(inst->core, inst->in_l, inst->in_r ? inst->in_r : inst->in_l, sample_count);

    if (inst->out_l && inst->out_r && sample_count > 0u)
        fl_daw_process(inst->core, inst->out_l, inst->out_r, sample_count);
    if (sample_count > 0u) {
        int any_ambi = 0;
        for (i = 0; i < 9u; i++) if (inst->out_ambi[i]) { any_ambi = 1; break; }
        if (any_ambi)
            fl_daw_get_hoa2_block(inst->core, inst->out_ambi, sample_count);
    }

    /* Emit outgoing SysEx replies to midi_out Atom sequence if host provided buffer */
    if (inst->midi_out && inst->urid_atom_seq && inst->urid_midi_event) {
        uint32_t cap = inst->midi_out->atom.size;
        if (cap >= sizeof(LV2_Atom_Sequence_Body)) {
            uint8_t *base = (uint8_t *)&inst->midi_out->body;
            uint32_t pos = sizeof(LV2_Atom_Sequence_Body);
            uint32_t sx_len;
            inst->midi_out->atom.type = inst->urid_atom_seq;
            inst->midi_out->body.unit = 0;
            inst->midi_out->body.pad = 0;
            while (fl_daw_peek_sysex_len(inst->core) > 0u) {
                uint32_t peek = fl_daw_peek_sysex_len(inst->core);
                if (peek == 0u || peek > sizeof inst->sx_buf)
                    break;
                uint32_t need = (uint32_t)sizeof(LV2_Atom_Event) + lv2_atom_pad_size(peek);
                if (pos > cap || need > cap - pos)
                    break;
                sx_len = fl_daw_pop_sysex(inst->core, inst->sx_buf, sizeof inst->sx_buf);
                if (sx_len == 0u)
                    break;
                LV2_Atom_Event *aev = (LV2_Atom_Event *)(base + pos);
                aev->time.frames = 0;
                aev->body.size = sx_len;
                aev->body.type = inst->urid_midi_event;
                memcpy(aev + 1, inst->sx_buf, sx_len);
                pos += need;
            }
            inst->midi_out->atom.size = pos;
        }
    }
}

static void fl_lv2_deactivate(LV2_Handle handle)
{
    fl_lv2_t *inst = (fl_lv2_t *)handle;
    if (inst && inst->core)
        fl_daw_deactivate(inst->core);
}

static void fl_lv2_cleanup(LV2_Handle handle)
{
    fl_lv2_t *inst = (fl_lv2_t *)handle;
    if (!inst)
        return;
    if (inst->core)
        fl_daw_destroy(inst->core);
    free(inst);
}

static LV2_State_Status fl_lv2_state_save(LV2_Handle handle,
                                          LV2_State_Store_Function store,
                                          LV2_State_Handle state_handle,
                                          uint32_t flags,
                                          const LV2_Feature *const *features)
{
    fl_lv2_t *inst = (fl_lv2_t *)handle;
    uint32_t cap, len;
    uint8_t *buf;
    LV2_State_Status st;
    (void)flags;
    (void)features;
    if (!inst || !inst->core || !store || !inst->urid_state_key || !inst->urid_atom_chunk)
        return LV2_STATE_ERR_NO_FEATURE;
    cap = fl_daw_state_max_bytes();
    buf = (uint8_t *)malloc(cap);
    if (!buf)
        return LV2_STATE_ERR_UNKNOWN;
    len = fl_daw_state_save_f11(inst->core, buf, cap);
    if (len == 0u) {
        free(buf);
        return LV2_STATE_ERR_UNKNOWN;
    }
    st = store(state_handle, inst->urid_state_key, buf, len, inst->urid_atom_chunk,
               LV2_STATE_IS_POD | LV2_STATE_IS_PORTABLE);
    free(buf);
    return st;
}

static LV2_State_Status fl_lv2_state_restore(LV2_Handle handle,
                                             LV2_State_Retrieve_Function retrieve,
                                             LV2_State_Handle state_handle,
                                             uint32_t flags,
                                             const LV2_Feature *const *features)
{
    fl_lv2_t *inst = (fl_lv2_t *)handle;
    size_t sz = 0;
    uint32_t type = 0, rflags = 0;
    const void *data;
    (void)flags;
    (void)features;
    if (!inst || !inst->core || !retrieve || !inst->urid_state_key)
        return LV2_STATE_ERR_NO_FEATURE;
    data = retrieve(state_handle, inst->urid_state_key, &sz, &type, &rflags);
    if (!data || sz == 0u)
        return LV2_STATE_ERR_NO_PROPERTY;
    return fl_daw_state_load_f11(inst->core, (const uint8_t *)data, (uint32_t)sz)
        ? LV2_STATE_SUCCESS : LV2_STATE_ERR_UNKNOWN;
}

static const LV2_State_Interface g_lv2_state = {
    fl_lv2_state_save,
    fl_lv2_state_restore
};

static const void *fl_lv2_extension_data(const char *uri)
{
    if (uri && strcmp(uri, LV2_STATE__interface) == 0)
        return &g_lv2_state;
    return NULL;
}

static const LV2_Descriptor g_lv2_desc = {
    FL_LV2_URI,
    fl_lv2_instantiate,
    fl_lv2_connect_port,
    fl_lv2_activate,
    fl_lv2_run,
    fl_lv2_deactivate,
    fl_lv2_cleanup,
    fl_lv2_extension_data
};

LV2_SYMBOL_EXPORT const LV2_Descriptor *lv2_descriptor(uint32_t index)
{
    return index == 0u ? &g_lv2_desc : NULL;
}

/* ============================================================================
 *  LV2 UI Descriptor (frankenlucca_ui -> WindowsUI / X11UI)
 * ============================================================================ */
typedef struct {
    fl_daw_t            *core;
    fl_daw_gui_t        *gui;
    LV2UI_Write_Function write_fn;
    LV2UI_Controller     controller;
    const LV2UI_Resize  *resize_feat;
} fl_lv2_ui_t;

static void fl_lv2_ui_param_cb(void *user, uint32_t param_id, double value)
{
    fl_lv2_ui_t *ui = (fl_lv2_ui_t *)user;
    if (!ui || !ui->write_fn)
        return;
    float fv = (float)value;
    uint32_t port = PORT_COUNT;
    if (param_id <= FL_DAW_PARAM_MACRO7) {
        port = PORT_MACRO_0 + param_id;
    } else if (param_id == FL_DAW_PARAM_TRACK) {
        port = PORT_TRACK;
    } else if (param_id == FL_DAW_PARAM_ENGINE) {
        port = PORT_ENGINE;
    } else if (param_id == FL_DAW_PARAM_MASTER) {
        port = PORT_MASTER;
        fv = (float)(value / 1023.0);
    }
    if (port < PORT_COUNT)
        ui->write_fn(ui->controller, port, sizeof(float), 0u, &fv);
}

static LV2UI_Handle fl_lv2_ui_instantiate(const LV2UI_Descriptor *descriptor,
                                          const char *plugin_uri,
                                          const char *bundle_path,
                                          LV2UI_Write_Function write_function,
                                          LV2UI_Controller controller,
                                          LV2UI_Widget *widget,
                                          const LV2_Feature *const *features)
{
    fl_lv2_ui_t *ui;
    void *parent = NULL;
    fl_lv2_t *plug = NULL;
    const LV2UI_Resize *resize = NULL;
    int w = FL_DAW_GUI_CANONICAL_W, h = FL_DAW_GUI_CANONICAL_H;
    (void)descriptor;
    (void)plugin_uri;
    (void)bundle_path;

    if (features) {
        for (int i = 0; features[i]; i++) {
            if (strcmp(features[i]->URI, LV2_UI__parent) == 0)
                parent = features[i]->data;
            else if (strcmp(features[i]->URI, LV2_INSTANCE_ACCESS_URI) == 0)
                plug = (fl_lv2_t *)features[i]->data;
            else if (strcmp(features[i]->URI, LV2_UI__resize) == 0)
                resize = (const LV2UI_Resize *)features[i]->data;
        }
    }

    fl_daw_t *core = (plug && plug->core) ? plug->core : fl_daw_active_singleton();
    if (!core)
        return NULL;

    ui = (fl_lv2_ui_t *)calloc(1, sizeof *ui);
    if (!ui)
        return NULL;
    ui->core = core;
    ui->write_fn = write_function;
    ui->controller = controller;
    ui->resize_feat = resize;
    ui->gui = fl_daw_gui_create(core);
    if (!ui->gui) {
        free(ui);
        return NULL;
    }
    fl_daw_gui_set_param_cb(ui->gui, fl_lv2_ui_param_cb, ui);
    fl_daw_gui_get_preferred_size(ui->gui, &w, &h);
    if (resize && resize->ui_resize)
        resize->ui_resize(resize->handle, w, h);

    if (parent) {
#if defined(_WIN32)
        (void)fl_daw_gui_attach_win32(ui->gui, parent);
#elif defined(__linux__)
        (void)fl_daw_gui_attach_x11(ui->gui, (uintptr_t)parent);
#endif
        fl_daw_gui_set_size(ui->gui, w, h);
        fl_daw_gui_set_visible(ui->gui, 1);
    }
    if (widget)
        *widget = fl_daw_gui_native_handle(ui->gui);
    return ui;
}

static void fl_lv2_ui_cleanup(LV2UI_Handle handle)
{
    fl_lv2_ui_t *ui = (fl_lv2_ui_t *)handle;
    if (!ui) return;
    if (ui->gui)
        fl_daw_gui_destroy(ui->gui);
    free(ui);
}

static void fl_lv2_ui_port_event(LV2UI_Handle handle,
                                 uint32_t port_index,
                                 uint32_t buffer_size,
                                 uint32_t format,
                                 const void *buffer)
{
    (void)handle;
    (void)port_index;
    (void)buffer_size;
    (void)format;
    (void)buffer;
}

static int fl_lv2_ui_idle(LV2UI_Handle handle)
{
    fl_lv2_ui_t *ui = (fl_lv2_ui_t *)handle;
    if (ui && ui->gui && ui->core && fl_daw_active_singleton() == ui->core)
        fl_daw_gui_tick(ui->gui);
    return 0;
}

static const LV2UI_Idle_Interface g_lv2_ui_idle = {
    fl_lv2_ui_idle
};

static const void *fl_lv2_ui_extension_data(const char *uri)
{
    if (uri && strcmp(uri, LV2_UI__idleInterface) == 0)
        return &g_lv2_ui_idle;
    return NULL;
}

static const LV2UI_Descriptor g_lv2_ui_desc = {
    FL_LV2_UI_URI,
    fl_lv2_ui_instantiate,
    fl_lv2_ui_cleanup,
    fl_lv2_ui_port_event,
    fl_lv2_ui_extension_data
};

LV2_SYMBOL_EXPORT const LV2UI_Descriptor *lv2ui_descriptor(uint32_t index)
{
    return index == 0u ? &g_lv2_ui_desc : NULL;
}
