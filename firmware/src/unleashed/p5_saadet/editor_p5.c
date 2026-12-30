/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Adapted for Felucca Unleashed (Editor Command 95 + raw Prophet-5 Rev 4 SysEx import). */
/* Command 95 (ED_P5):
 *   op 0: GET          [0, tr]            -> [1, rc, tr, raw_sysex_body...]
 *   op 1: PUT          [1, tr, body...]   -> [1, rc, tr]   (body = Prophet-5 SysEx without F0/F7)
 *   op 2: FIELD EDIT   [2, tr, off, val]  -> [2, rc, tr]   (sets p5s_patch[tr].raw[off] = val)
 *   op 3: SET NAME     [3, tr, ascii...]  -> [3, rc, tr]
 *   op 4: SEND DUMP    [4, tr]            -> [4, rc, tr]   (sends raw Prophet-5 SysEx dump)
 *
 * Raw Prophet-5 Rev 4 SysEx frames: F0 01 32/31 02/03 ... F7
 * Decoded directly into p5s_patch[song.sel] on the selected track. */
#define ED_P5 95u

static void p5s_accept_patch(uint32_t tr, const p5s_patch_t *patch)
{
    track_t *t = &trk[tr % NTRK];
    panic_req |= (uint8_t)(1u << (tr % NTRK));
    fm1_irq_off();
    p5s_patch[tr % NTRK] = *patch;
    p5s_ready[tr % NTRK] = 1;
    t->eng_req = ENGI_P5;
    t->preset = 0;
    t->user = 0;
    p5s_invalidate(tr);
    p5s_track_accept(t);
    p5s_sync_e_from_patch(t);
    fm1_irq_on();
    sync_reload = 1;
    ui.force = 1;
}

static int p5s_field_valid(uint32_t off, uint32_t val)
{
    if (off <= P5S_UNISON_DETUNE)
        return val <= 127u;
    if (off == P5S_BEND)
        return val <= 11u;
    if (off == P5S_RETRIGGER)
        return val <= 3u;
    return 0;
}

static void p5s_send_dump(uint32_t tr)
{
    uint8_t frame[P5S_FRAME_MAX];
    uint32_t size = p5s_patch_encode(p5s_patch_of(&trk[tr % NTRK]), frame, sizeof frame);
    if (size)
        ota_wire_send(frame, size);
}

static int ed_p5_handle(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t op, tr, rc, size = 0, j;
    p5s_patch_t patch;
    uint8_t frame[P5S_FRAME_MAX];
    if (cmd != ED_P5)
        return 0;
    op = n ? a[0] : 127u;
    tr = n > 1u ? a[1] : 127u;
    rc = (n < 2u || tr >= NTRK || op > 4u) ? 1u : 0u;
    if (!rc) {
        if (op == 0u) {
            if (n != 2u)
                rc = 1u;
            else
                size = p5s_patch_encode(p5s_patch_of(&trk[tr]), frame, sizeof frame);
        } else if (op == 1u) {
            if (n > sizeof frame || n < 6u) {
                rc = 1u;
            } else {
                frame[0] = 0xF0u;
                memcpy(frame + 1, a + 2, n - 2u);
                frame[n - 1u] = 0xF7u;
                if (!p5s_patch_decode(&patch, frame, n))
                    rc = 1u;
                else
                    p5s_accept_patch(tr, &patch);
            }
        } else if (op == 2u) {
            if (n != 4u || !p5s_field_valid(a[2], a[3]) || trk[tr].eng_req % NENGINES != ENGI_P5) {
                rc = 1u;
            } else {
                fm1_irq_off();
                p5s_patch_of(&trk[tr])->raw[a[2]] = a[3];
                p5s_invalidate(tr);
                p5s_sync_e_from_patch(&trk[tr]);
                if (a[2] == P5S_UNISON || a[2] == P5S_UNISON_DETUNE || a[2] == P5S_RETRIGGER)
                    p5s_track_accept(&trk[tr]);
                fm1_irq_on();
                ui.force = 1;
            }
        } else if (op == 3u) {
            if (n > 2u + P5S_NAME_LEN || n < 3u || trk[tr].eng_req % NENGINES != ENGI_P5) {
                rc = 1u;
            } else {
                for (j = 2u; !rc && j < n; j++)
                    if (a[j] < 32u || a[j] > 126u)
                        rc = 1u;
                if (!rc) {
                    patch = *p5s_patch_of(&trk[tr]);
                    memset(patch.raw + P5S_NAME, ' ', P5S_NAME_LEN);
                    memcpy(patch.raw + P5S_NAME, a + 2, n - 2u);
                    fm1_irq_off();
                    p5s_patch[tr] = patch;
                    fm1_irq_on();
                    ui.force = 1;
                }
            }
        } else {
            if (n != 2u)
                rc = 1u;
            else
                p5s_send_dump(tr);
        }
    }
    ed_b(op == 0u || op == 1u ? 1u : op);
    ed_b(rc);
    ed_b(tr);
    if (!rc && op == 0u)
        for (j = 1u; j + 1u < size; j++)
            ed_b(frame[j]);
    return 1;
}

/* Raw Sequential Prophet-5 Rev 4 SysEx: F0 01 32/31 02/03 ... F7 (body without F0/F7). */
static int p5s_native_frame(const uint8_t *body, uint32_t n)
{
    uint32_t tr = song.sel % NTRK;
    uint8_t frame[P5S_FRAME_MAX];
    p5s_patch_t patch;
    if (n < 3u || body[0] != 1u || (body[1] != 0x31u && body[1] != 0x32u))
        return 0;
    if (body[2] == 2u || body[2] == 3u) {
        if (n + 2u > sizeof frame)
            return 1;
        frame[0] = 0xF0u;
        memcpy(frame + 1, body, n);
        frame[n + 1u] = 0xF7u;
        if (p5s_patch_decode(&patch, frame, n + 2u)) {
            char nm[P5S_NAME_LEN + 1u];
            p5s_accept_patch(tr, &patch);
            p5s_patch_name(nm, &patch);
            ui_say("P5: ", nm[0] ? nm : "LOADED");
        } else {
            ui_message("INVALID PROPHET");
        }
        return 1;
    }
    if (body[2] == 6u && n == 3u) {
        p5s_send_dump(tr);
        return 1;
    }
    return 1;
}
