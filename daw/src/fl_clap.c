/* SPDX-License-Identifier: GPL-3.0-only
 * CLAP plugin wrapper for FrankenLucca Unleashed. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "clap_abi.h"
#include "fl_daw_core.h"
#include "fl_daw_gui.h"

#define FL_CLAP_ID "org.hugelton.frankenlucca"
#define FL_CLAP_MAX_SX_OUT 8u

#if defined(__linux__)
#ifndef CLAP_EXT_TIMER_SUPPORT
#define CLAP_EXT_TIMER_SUPPORT "clap.timer-support"
typedef uint32_t clap_id_timer;
typedef struct clap_plugin_timer_support {
    void (CLAP_ABI *on_timer)(const clap_plugin_t *plugin, clap_id_timer timer_id);
} clap_plugin_timer_support_t;
typedef struct clap_host_timer_support {
    bool (CLAP_ABI *register_timer)(const clap_host_t *host, uint32_t period_ms, clap_id_timer *timer_id);
    bool (CLAP_ABI *unregister_timer)(const clap_host_t *host, clap_id_timer timer_id);
} clap_host_timer_support_t;
#endif
#endif

typedef struct {
    clap_plugin_t     plugin;
    const clap_host_t *host;
    fl_daw_t          *core;
    fl_daw_gui_t      *gui;
    double            sample_rate;
    double            last_host_bpm;
    int               has_host_bpm;
    uint8_t           sx_tx_buf[FL_CLAP_MAX_SX_OUT][8192];
    uint32_t          gui_timer_id;
    int               gui_timer_active;
} fl_clap_t;

/* ---------- Audio Ports Extension ---------- */
static uint32_t CLAP_ABI fl_clap_audio_ports_count(const clap_plugin_t *plugin, bool is_input)
{
    (void)plugin;
    return is_input ? 1u : 3u; /* Outputs: 0=Stereo, 1=FOA 4ch, 2=HOA2 9ch */
}

static bool CLAP_ABI fl_clap_audio_ports_get(const clap_plugin_t *plugin, uint32_t index,
                                             bool is_input, clap_audio_port_info_t *info)
{
    (void)plugin;
    if (!info)
        return false;
    memset(info, 0, sizeof *info);
    if (is_input) {
        if (index != 0u) return false;
        info->id = 1;
        snprintf(info->name, sizeof info->name, "%s", "Sidechain / Audio In");
        info->flags = 0;
        info->channel_count = 2;
        info->port_type = CLAP_PORT_STEREO;
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
    if (index == 0u) {
        info->id = 0;
        snprintf(info->name, sizeof info->name, "%s", "Main Stereo Out");
        info->flags = CLAP_AUDIO_PORT_IS_MAIN;
        info->channel_count = 2;
        info->port_type = CLAP_PORT_STEREO;
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
    if (index == 1u) {
        info->id = 2;
        snprintf(info->name, sizeof info->name, "%s", "Ambisonics FOA Out (ACN/SN3D)");
        info->flags = 0;
        info->channel_count = 4;
        info->port_type = "ambisonic";
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
    if (index == 2u) {
        info->id = 3;
        snprintf(info->name, sizeof info->name, "%s", "Ambisonics HOA2 Out (ACN/SN3D)");
        info->flags = 0;
        info->channel_count = 9;
        info->port_type = "ambisonic";
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
    return false;
}

static const clap_plugin_audio_ports_t g_clap_audio_ports = {
    fl_clap_audio_ports_count,
    fl_clap_audio_ports_get
};

/* ---------- Note Ports Extension ---------- */
static uint32_t CLAP_ABI fl_clap_note_ports_count(const clap_plugin_t *plugin, bool is_input)
{
    (void)plugin;
    (void)is_input;
    return 1u;
}

static bool CLAP_ABI fl_clap_note_ports_get(const clap_plugin_t *plugin, uint32_t index,
                                            bool is_input, clap_note_port_info_t *info)
{
    (void)plugin;
    if (index != 0u || !info)
        return false;
    memset(info, 0, sizeof *info);
    info->id = is_input ? 0u : 1u;
    info->supported_dialects = is_input ? (CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI) : CLAP_NOTE_DIALECT_MIDI;
    info->preferred_dialect = CLAP_NOTE_DIALECT_MIDI;
    snprintf(info->name, sizeof info->name, "%s", is_input ? "MIDI In" : "MIDI / SysEx Out");
    return true;
}

static const clap_plugin_note_ports_t g_clap_note_ports = {
    fl_clap_note_ports_count,
    fl_clap_note_ports_get
};

/* ---------- Params Extension ---------- */
static uint32_t CLAP_ABI fl_clap_params_count(const clap_plugin_t *plugin)
{
    (void)plugin;
    return FL_DAW_PARAM_COUNT;
}

static bool CLAP_ABI fl_clap_params_info(const clap_plugin_t *plugin, uint32_t index, clap_param_info_t *info)
{
    double lo, hi, def;
    (void)plugin;
    if (index >= FL_DAW_PARAM_COUNT || !info)
        return false;
    memset(info, 0, sizeof *info);
    fl_daw_param_bounds(index, &lo, &hi, &def);
    info->id = index;
    info->flags = CLAP_PARAM_IS_AUTOMATABLE;
    if (index == FL_DAW_PARAM_TRACK || index == FL_DAW_PARAM_ENGINE || index == FL_DAW_PARAM_BPM)
        info->flags |= CLAP_PARAM_IS_STEPPED;
    snprintf(info->name, sizeof info->name, "%s", fl_daw_param_name(index));
    snprintf(info->module, sizeof info->module, "%s",
             index <= FL_DAW_PARAM_MACRO7 ? "Macros" : "System");
    info->min_value = lo;
    info->max_value = hi;
    info->default_value = def;
    return true;
}

static bool CLAP_ABI fl_clap_params_get_value(const clap_plugin_t *plugin, clap_id param_id, double *out_value)
{
    const fl_clap_t *inst = (const fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->core || param_id >= FL_DAW_PARAM_COUNT || !out_value)
        return false;
    *out_value = fl_daw_get_param(inst->core, param_id);
    return true;
}

static bool CLAP_ABI fl_clap_params_value_to_text(const clap_plugin_t *plugin, clap_id param_id,
                                                 double value, char *buf, uint32_t cap)
{
    (void)plugin;
    if (param_id >= FL_DAW_PARAM_COUNT || !buf || cap == 0u)
        return false;
    if (param_id == FL_DAW_PARAM_TRACK)
        snprintf(buf, cap, "Track %d", (int)llround(value) + 1);
    else
        snprintf(buf, cap, "%.1f", value);
    return true;
}

static bool CLAP_ABI fl_clap_params_text_to_value(const clap_plugin_t *plugin, clap_id param_id,
                                                 const char *text, double *out_value)
{
    (void)plugin;
    if (param_id >= FL_DAW_PARAM_COUNT || !text || !out_value)
        return false;
    *out_value = atof(text);
    return true;
}

static void fl_clap_handle_events(fl_clap_t *inst, const clap_input_events_t *in)
{
    uint32_t i, n;
    if (!in || !in->size || !in->get)
        return;
    n = in->size(in);
    for (i = 0; i < n; i++) {
        const clap_event_header_t *hdr = in->get(in, i);
        if (!hdr || hdr->space_id != CLAP_CORE_EVENT_SPACE_ID)
            continue;
        switch (hdr->type) {
        case CLAP_EVENT_NOTE_ON: {
            const clap_event_note_t *ne = (const clap_event_note_t *)hdr;
            uint8_t ch = (uint8_t)(ne->channel >= 0 ? (ne->channel & 15) : 0);
            uint8_t key = (uint8_t)(ne->key & 127);
            int32_t vel = (int32_t)llround(ne->velocity * 127.0);
            if (vel < 1) vel = 1;
            if (vel > 127) vel = 127;
            fl_daw_midi_msg(inst->core, (uint8_t)(0x90u | ch), key, (uint8_t)vel);
            break;
        }
        case CLAP_EVENT_NOTE_OFF: {
            const clap_event_note_t *ne = (const clap_event_note_t *)hdr;
            uint8_t ch = (uint8_t)(ne->channel >= 0 ? (ne->channel & 15) : 0);
            uint8_t key = (uint8_t)(ne->key & 127);
            fl_daw_midi_msg(inst->core, (uint8_t)(0x80u | ch), key, 0);
            break;
        }
        case CLAP_EVENT_PARAM_VALUE: {
            const clap_event_param_value_t *pv = (const clap_event_param_value_t *)hdr;
            fl_daw_set_param(inst->core, pv->param_id, pv->value);
            break;
        }
        case CLAP_EVENT_MIDI: {
            const clap_event_midi_t *me = (const clap_event_midi_t *)hdr;
            fl_daw_midi_msg(inst->core, me->data[0], me->data[1], me->data[2]);
            break;
        }
        case CLAP_EVENT_MIDI_SYSEX: {
            const clap_event_midi_sysex_t *sx = (const clap_event_midi_sysex_t *)hdr;
            fl_daw_sysex_in(inst->core, sx->buffer, sx->size);
            break;
        }
        case CLAP_EVENT_TRANSPORT: {
            const clap_event_transport_t *tr = (const clap_event_transport_t *)hdr;
            if (tr->flags & CLAP_TRANSPORT_HAS_TEMPO)
                fl_daw_set_param(inst->core, FL_DAW_PARAM_BPM, tr->tempo);
            break;
        }
        default:
            break;
        }
    }
}

static void CLAP_ABI fl_clap_params_flush(const clap_plugin_t *plugin,
                                          const clap_input_events_t *in,
                                          const clap_output_events_t *out)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    (void)out;
    if (inst && inst->core)
        fl_clap_handle_events(inst, in);
}

static const clap_plugin_params_t g_clap_params = {
    fl_clap_params_count,
    fl_clap_params_info,
    fl_clap_params_get_value,
    fl_clap_params_value_to_text,
    fl_clap_params_text_to_value,
    fl_clap_params_flush
};

/* ---------- State Extension ---------- */
static bool clap_write_all(const clap_ostream_t *stream, const void *data, uint64_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint64_t total = 0u;
    while (total < len) {
        int64_t w = stream->write(stream, p + total, len - total);
        if (w <= 0)
            return false;
        total += (uint64_t)w;
    }
    return true;
}

static bool CLAP_ABI fl_clap_state_save(const clap_plugin_t *plugin, const clap_ostream_t *stream)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    uint32_t cap, len;
    uint8_t *buf;
    if (!inst || !inst->core || !stream || !stream->write)
        return false;
    cap = fl_daw_state_max_bytes();
    buf = (uint8_t *)malloc(cap);
    if (!buf)
        return false;
    len = fl_daw_state_save_f11(inst->core, buf, cap);
    if (len == 0u) {
        free(buf);
        return false;
    }
    bool ok = clap_write_all(stream, &len, sizeof len) && clap_write_all(stream, buf, len);
    free(buf);
    return ok;
}

static bool CLAP_ABI fl_clap_state_load(const clap_plugin_t *plugin, const clap_istream_t *stream)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    uint32_t len = 0u, cap;
    uint8_t *buf;
    if (!inst || !inst->core || !stream || !stream->read)
        return false;
    if (stream->read(stream, &len, sizeof len) != (int64_t)sizeof len)
        return false;
    cap = fl_daw_state_max_bytes();
    if (len == 0u || len > cap)
        return false;
    buf = (uint8_t *)malloc(len);
    if (!buf)
        return false;
    uint32_t total = 0u;
    while (total < len) {
        int64_t r = stream->read(stream, buf + total, len - total);
        if (r <= 0)
            break;
        total += (uint32_t)r;
    }
    int ok = (total == len) ? fl_daw_state_load_f11(inst->core, buf, len) : 0;
    free(buf);
    return ok != 0;
}

static const clap_plugin_state_t g_clap_state = {
    fl_clap_state_save,
    fl_clap_state_load
};

/* ---------- GUI Extension (clap.gui) ---------- */
static bool CLAP_ABI fl_clap_gui_is_api_supported(const clap_plugin_t *plugin, const char *api, bool is_floating)
{
    (void)plugin;
    if (!api) return false;
#if defined(_WIN32)
    if (!is_floating && strcmp(api, CLAP_WINDOW_API_WIN32) == 0)
        return true;
#elif defined(__linux__)
    if (!is_floating && strcmp(api, CLAP_WINDOW_API_X11) == 0)
        return true;
#endif
    (void)is_floating;
    return false;
}

static bool CLAP_ABI fl_clap_gui_get_preferred_api(const clap_plugin_t *plugin, const char **api, bool *is_floating)
{
    (void)plugin;
    if (!api || !is_floating) return false;
#if defined(_WIN32)
    *api = CLAP_WINDOW_API_WIN32;
#else
    *api = CLAP_WINDOW_API_X11;
#endif
    *is_floating = false;
    return true;
}

static bool CLAP_ABI fl_clap_gui_create(const clap_plugin_t *plugin, const char *api, bool is_floating)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->core || !fl_clap_gui_is_api_supported(plugin, api, is_floating))
        return false;
    if (!inst->gui)
        inst->gui = fl_daw_gui_create(inst->core);
    return inst->gui != NULL;
}

static void CLAP_ABI fl_clap_gui_destroy(const clap_plugin_t *plugin)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->gui) return;
#if defined(__linux__)
    if (inst->gui_timer_active && inst->host && inst->host->get_extension) {
        const clap_host_timer_support_t *ts =
            (const clap_host_timer_support_t *)inst->host->get_extension(inst->host, CLAP_EXT_TIMER_SUPPORT);
        if (ts && ts->unregister_timer)
            ts->unregister_timer(inst->host, inst->gui_timer_id);
        inst->gui_timer_active = 0;
    }
#endif
    fl_daw_gui_destroy(inst->gui);
    inst->gui = NULL;
}

static bool CLAP_ABI fl_clap_gui_set_scale(const clap_plugin_t *plugin, double scale)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->gui) return false;
    fl_daw_gui_set_scale(inst->gui, scale);
    return true;
}

static bool CLAP_ABI fl_clap_gui_get_size(const clap_plugin_t *plugin, uint32_t *width, uint32_t *height)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    int w = FL_DAW_GUI_CANONICAL_W, h = FL_DAW_GUI_CANONICAL_H;
    if (!inst || !inst->gui || !width || !height) return false;
    fl_daw_gui_get_preferred_size(inst->gui, &w, &h);
    *width = (uint32_t)w;
    *height = (uint32_t)h;
    return true;
}

static bool CLAP_ABI fl_clap_gui_can_resize(const clap_plugin_t *plugin)
{
    (void)plugin;
    return true;
}

static bool CLAP_ABI fl_clap_gui_get_resize_hints(const clap_plugin_t *plugin, clap_gui_resize_hints_t *hints)
{
    (void)plugin;
    if (!hints) return false;
    hints->can_resize_horizontally = true;
    hints->can_resize_vertically = true;
    hints->preserve_aspect_ratio = true;
    hints->aspect_ratio_width = FL_DAW_GUI_CANONICAL_W;
    hints->aspect_ratio_height = FL_DAW_GUI_CANONICAL_H;
    return true;
}

static bool CLAP_ABI fl_clap_gui_adjust_size(const clap_plugin_t *plugin, uint32_t *width, uint32_t *height)
{
    (void)plugin;
    if (!width || !height) return false;
    uint32_t w = *width;
    if (w < 680u) w = 680u;
    if (w > 3840u) w = 3840u;
    *width = w;
    *height = (uint32_t)llround((double)w * (double)FL_DAW_GUI_CANONICAL_H / (double)FL_DAW_GUI_CANONICAL_W);
    return true;
}

static bool CLAP_ABI fl_clap_gui_set_size(const clap_plugin_t *plugin, uint32_t width, uint32_t height)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->gui) return false;
    fl_daw_gui_set_size(inst->gui, (int)width, (int)height);
    return true;
}

static bool CLAP_ABI fl_clap_gui_set_parent(const clap_plugin_t *plugin, const clap_window_t *window)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->gui || !window || !window->api) return false;
#if defined(_WIN32)
    if (strcmp(window->api, CLAP_WINDOW_API_WIN32) == 0)
        return fl_daw_gui_attach_win32(inst->gui, window->win32) != 0;
#elif defined(__linux__)
    if (strcmp(window->api, CLAP_WINDOW_API_X11) == 0)
        return fl_daw_gui_attach_x11(inst->gui, (uintptr_t)window->x11) != 0;
#endif
    return false;
}

static bool CLAP_ABI fl_clap_gui_set_transient(const clap_plugin_t *plugin, const clap_window_t *window)
{
    (void)plugin;
    (void)window;
    return true;
}

static void CLAP_ABI fl_clap_gui_suggest_title(const clap_plugin_t *plugin, const char *title)
{
    (void)plugin;
    (void)title;
}

static bool CLAP_ABI fl_clap_gui_show(const clap_plugin_t *plugin)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->gui) return false;
    fl_daw_gui_set_visible(inst->gui, 1);
#if defined(__linux__)
    if (!inst->gui_timer_active && inst->host && inst->host->get_extension) {
        const clap_host_timer_support_t *ts =
            (const clap_host_timer_support_t *)inst->host->get_extension(inst->host, CLAP_EXT_TIMER_SUPPORT);
        if (ts && ts->register_timer && ts->register_timer(inst->host, 33u, &inst->gui_timer_id))
            inst->gui_timer_active = 1;
    }
#endif
    return true;
}

static bool CLAP_ABI fl_clap_gui_hide(const clap_plugin_t *plugin)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->gui) return false;
#if defined(__linux__)
    if (inst->gui_timer_active && inst->host && inst->host->get_extension) {
        const clap_host_timer_support_t *ts =
            (const clap_host_timer_support_t *)inst->host->get_extension(inst->host, CLAP_EXT_TIMER_SUPPORT);
        if (ts && ts->unregister_timer)
            ts->unregister_timer(inst->host, inst->gui_timer_id);
        inst->gui_timer_active = 0;
    }
#endif
    fl_daw_gui_set_visible(inst->gui, 0);
    return true;
}

static const clap_plugin_gui_t g_clap_gui = {
    fl_clap_gui_is_api_supported,
    fl_clap_gui_get_preferred_api,
    fl_clap_gui_create,
    fl_clap_gui_destroy,
    fl_clap_gui_set_scale,
    fl_clap_gui_get_size,
    fl_clap_gui_can_resize,
    fl_clap_gui_get_resize_hints,
    fl_clap_gui_adjust_size,
    fl_clap_gui_set_size,
    fl_clap_gui_set_parent,
    fl_clap_gui_set_transient,
    fl_clap_gui_suggest_title,
    fl_clap_gui_show,
    fl_clap_gui_hide
};

/* ---------- Plugin Methods ---------- */
static bool CLAP_ABI fl_clap_init(const clap_plugin_t *plugin)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst)
        return false;
    inst->core = fl_daw_create(inst->sample_rate);
    return inst->core != NULL;
}

static void CLAP_ABI fl_clap_destroy(const clap_plugin_t *plugin)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst)
        return;
    if (inst->gui)
        fl_clap_gui_destroy(plugin);
    if (inst->core)
        fl_daw_destroy(inst->core);
    free(inst);
}

static bool CLAP_ABI fl_clap_activate(const clap_plugin_t *plugin, double sample_rate,
                                      uint32_t min_frames, uint32_t max_frames)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    (void)min_frames;
    (void)max_frames;
    if (!inst || !inst->core)
        return false;
    inst->sample_rate = sample_rate;
    fl_daw_activate(inst->core, sample_rate);
    return true;
}

static void CLAP_ABI fl_clap_deactivate(const clap_plugin_t *plugin)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (inst && inst->core)
        fl_daw_deactivate(inst->core);
}

static bool CLAP_ABI fl_clap_start_processing(const clap_plugin_t *plugin)
{
    (void)plugin;
    return true;
}

static void CLAP_ABI fl_clap_stop_processing(const clap_plugin_t *plugin)
{
    (void)plugin;
}

static void CLAP_ABI fl_clap_reset(const clap_plugin_t *plugin)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (inst && inst->core)
        fl_daw_reset(inst->core);
}

static clap_process_status CLAP_ABI fl_clap_process(const clap_plugin_t *plugin, const clap_process_t *proc)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (!inst || !inst->core || !proc)
        return CLAP_PROCESS_ERROR;
    if (proc->transport && (proc->transport->flags & CLAP_TRANSPORT_HAS_TEMPO)) {
        double t = proc->transport->tempo;
        if (!inst->has_host_bpm || fabs(t - inst->last_host_bpm) > 0.05) {
            inst->last_host_bpm = t;
            inst->has_host_bpm = 1;
            fl_daw_set_param(inst->core, FL_DAW_PARAM_BPM, t);
        }
    }
    fl_clap_handle_events(inst, proc->in_events);
    if (proc->audio_inputs_count > 0u && proc->audio_inputs &&
        proc->audio_inputs[0].channel_count > 0u && proc->audio_inputs[0].data32 &&
        proc->frames_count > 0u) {
        const float *in_l = proc->audio_inputs[0].data32[0];
        const float *in_r = (proc->audio_inputs[0].channel_count >= 2u)
                          ? proc->audio_inputs[0].data32[1] : in_l;
        if (in_l || in_r)
            fl_daw_push_audio_in_f32(inst->core, in_l, in_r, proc->frames_count);
    }
    if (proc->audio_outputs_count > 0u && proc->audio_outputs &&
        proc->audio_outputs[0].channel_count >= 2u && proc->audio_outputs[0].data32) {
        fl_daw_process(inst->core,
                       proc->audio_outputs[0].data32[0],
                       proc->audio_outputs[0].data32[1],
                       proc->frames_count);
    }
    if (proc->audio_outputs_count > 1u && proc->audio_outputs &&
        proc->audio_outputs[1].channel_count >= 4u && proc->audio_outputs[1].data32) {
        fl_daw_get_foa_block(inst->core,
                             proc->audio_outputs[1].data32[0],
                             proc->audio_outputs[1].data32[1],
                             proc->audio_outputs[1].data32[2],
                             proc->audio_outputs[1].data32[3],
                             proc->frames_count);
    }
    if (proc->audio_outputs_count > 2u && proc->audio_outputs &&
        proc->audio_outputs[2].channel_count >= 9u && proc->audio_outputs[2].data32) {
        float *ch9[9];
        uint32_t c9;
        for (c9 = 0u; c9 < 9u; c9++) ch9[c9] = proc->audio_outputs[2].data32[c9];
        fl_daw_get_hoa2_block(inst->core, ch9, proc->frames_count);
    }
    if (proc->out_events && proc->out_events->try_push) {
        uint32_t sx_len;
        uint32_t sx_idx = 0u;
        while (sx_idx < FL_CLAP_MAX_SX_OUT &&
               (sx_len = fl_daw_pop_sysex(inst->core, inst->sx_tx_buf[sx_idx], sizeof inst->sx_tx_buf[sx_idx])) > 0u) {
            clap_event_midi_sysex_t ev;
            memset(&ev, 0, sizeof ev);
            ev.header.size = sizeof ev;
            ev.header.time = 0;
            ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
            ev.header.type = CLAP_EVENT_MIDI_SYSEX;
            ev.port_index = 0;
            ev.buffer = inst->sx_tx_buf[sx_idx];
            ev.size = sx_len;
            (void)proc->out_events->try_push(proc->out_events, &ev.header);
            sx_idx++;
        }
    }
    return CLAP_PROCESS_CONTINUE;
}

#if defined(__linux__)
static void CLAP_ABI fl_clap_on_timer(const clap_plugin_t *plugin, clap_id_timer timer_id)
{
    fl_clap_t *inst = (fl_clap_t *)plugin->plugin_data;
    if (inst && inst->gui && inst->gui_timer_active && timer_id == inst->gui_timer_id)
        fl_daw_gui_tick(inst->gui);
}
static const clap_plugin_timer_support_t g_clap_timer_support = { fl_clap_on_timer };
#endif

static const void *CLAP_ABI fl_clap_get_extension(const clap_plugin_t *plugin, const char *id)
{
    (void)plugin;
    if (!id) return NULL;
    if (strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) return &g_clap_audio_ports;
    if (strcmp(id, CLAP_EXT_NOTE_PORTS) == 0)  return &g_clap_note_ports;
    if (strcmp(id, CLAP_EXT_PARAMS) == 0)      return &g_clap_params;
    if (strcmp(id, CLAP_EXT_STATE) == 0)       return &g_clap_state;
    if (strcmp(id, CLAP_EXT_GUI) == 0)         return &g_clap_gui;
#if defined(__linux__)
    if (strcmp(id, CLAP_EXT_TIMER_SUPPORT) == 0) return &g_clap_timer_support;
#endif
    return NULL;
}

static void CLAP_ABI fl_clap_on_main_thread(const clap_plugin_t *plugin) { (void)plugin; }

/* ---------- Descriptor & Factory ---------- */
static const char *const g_clap_features[] = {
    CLAP_PLUGIN_FEATURE_INSTRUMENT,
    CLAP_PLUGIN_FEATURE_SYNTHESIZER,
    CLAP_PLUGIN_FEATURE_STEREO,
    NULL
};

#ifndef FL_DAW_VERSION_STR
#define FL_DAW_VERSION_STR "5.70.0"
#endif

static const clap_plugin_descriptor_t g_clap_desc = {
    CLAP_VERSION_INIT,
    FL_CLAP_ID,
    "FrankenLucca Unleashed",
    "Hugelton Instruments / FrankenLucca Unleashed",
    "https://cibernakaq.github.io/FrankenLucca/",
    "https://github.com/cibernakaq/FrankenLucca",
    "",
    FL_DAW_VERSION_STR,
    "Multi-engine 4-part FM/VA/Physical/Wavetable workstation synthesizer",
    g_clap_features
};

static uint32_t CLAP_ABI fl_clap_factory_count(const clap_plugin_factory_t *factory)
{
    (void)factory;
    return 1u;
}

static const clap_plugin_descriptor_t *CLAP_ABI fl_clap_factory_desc(
    const clap_plugin_factory_t *factory, uint32_t index)
{
    (void)factory;
    return index == 0u ? &g_clap_desc : NULL;
}

static const clap_plugin_t *CLAP_ABI fl_clap_factory_create(
    const clap_plugin_factory_t *factory, const clap_host_t *host, const char *plugin_id)
{
    fl_clap_t *inst;
    (void)factory;
    if (!plugin_id || strcmp(plugin_id, FL_CLAP_ID) != 0)
        return NULL;
    inst = (fl_clap_t *)calloc(1, sizeof *inst);
    if (!inst)
        return NULL;
    inst->host = host;
    inst->sample_rate = 44100.0;
    inst->plugin.desc = &g_clap_desc;
    inst->plugin.plugin_data = inst;
    inst->plugin.init = fl_clap_init;
    inst->plugin.destroy = fl_clap_destroy;
    inst->plugin.activate = fl_clap_activate;
    inst->plugin.deactivate = fl_clap_deactivate;
    inst->plugin.start_processing = fl_clap_start_processing;
    inst->plugin.stop_processing = fl_clap_stop_processing;
    inst->plugin.reset = fl_clap_reset;
    inst->plugin.process = fl_clap_process;
    inst->plugin.get_extension = fl_clap_get_extension;
    inst->plugin.on_main_thread = fl_clap_on_main_thread;
    return &inst->plugin;
}

static const clap_plugin_factory_t g_clap_factory = {
    fl_clap_factory_count,
    fl_clap_factory_desc,
    fl_clap_factory_create
};

static bool CLAP_ABI fl_clap_entry_init(const char *plugin_path)
{
    (void)plugin_path;
    return true;
}

static void CLAP_ABI fl_clap_entry_deinit(void) {}

static const void *CLAP_ABI fl_clap_entry_get_factory(const char *factory_id)
{
    if (factory_id && strcmp(factory_id, CLAP_PLUGIN_FACTORY_ID) == 0)
        return &g_clap_factory;
    return NULL;
}

CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION_INIT,
    fl_clap_entry_init,
    fl_clap_entry_deinit,
    fl_clap_entry_get_factory
};
