/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Felucca Unleashed Contributors
 *
 * Thin compatibility shim forwarding to the isolated pure C11 kernel in
 * firmware/src/fl_orig/fl_orig_wdf.h.
 */
#ifndef UNLEASHED_ROOT_VAPRO_WDF_H
#define UNLEASHED_ROOT_VAPRO_WDF_H

#include "../fl_orig/fl_orig_wdf.h"

#ifndef UL_VAPRO_PI
#define UL_VAPRO_PI FLM_PI
#endif

#define ul_vp_clampf      fl_vp_clampf
#define ul_vp_flushf      fl_vp_flushf
#define ul_vp_tanhf       fl_vp_tanhf
#define ul_vp_tanh_d      fl_vp_tanh_d
#define ul_vp_asym_clip_d fl_vp_asym_clip_d

typedef fl_tpt_smooth_t ul_tpt_smooth_t;
#define ul_tpt_smooth_G    fl_tpt_smooth_G
#define ul_tpt_smooth_snap fl_tpt_smooth_snap
#define ul_tpt_smooth_step fl_tpt_smooth_step

#define ul_nr2_ladder_tick fl_nr2_ladder_tick
#define ul_nr2_diode_tick  fl_nr2_diode_tick
#define ul_nr2_k35_tick    fl_nr2_k35_tick
#define ul_nr2_sem_tick    fl_nr2_sem_tick

typedef fl_vicanek_bq_t ul_vicanek_bq_t;
#define ul_vicanek_poles     fl_vicanek_poles
#define ul_vicanek_solve_num fl_vicanek_solve_num
#define ul_vicanek_peaking   fl_vicanek_peaking
#define ul_vicanek_lowpass   fl_vicanek_lowpass
#define ul_vicanek_shelf     fl_vicanek_shelf

#endif /* UNLEASHED_ROOT_VAPRO_WDF_H */
