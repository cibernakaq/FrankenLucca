/* SPDX-License-Identifier: GPL-3.0-only */
/* P600 imported programs flash store (OBJ_P600, A/B 0x88000 / 0x89000) and
 * /data/p600/<name>.syx binary SysEx file bridge via fs1_ul.c. */
#define P6ST_STORE 1
_Static_assert(sizeof(p6st_t) <= ST_SINGLE_MAX, "P600 imports fit a single flash sector");
static uint8_t p6st_ok = 1u;

/* Decode raw binary .syx file buffer (one or more F0 ... F7 messages) into P600 import bank. */
static int p600_fs_load(const uint8_t *buf, uint32_t len)
{
    uint32_t i = 0, loaded = 0;
    int32_t first_dest = -1;
    while (i < len) {
        uint32_t end, s;
        while (i < len && buf[i] != 0xF0u)
            i++;
        if (i >= len)
            break;
        i++;
        end = i;
        while (end < len && buf[end] != 0xF7u)
            end++;
        if (end > i) {
            s = p600_sysex(buf + i, end - i);
            if ((s & 0xF00u) == P6SX_KEPT) {
                if (first_dest < 0)
                    first_dest = (int32_t)(s & 0xFFu);
                loaded++;
            }
        }
        i = end < len ? end + 1u : len;
    }
    if (!loaded)
        return 0;
    if (first_dest >= 0) {
        if (TSEL->eng_req % NENGINES != ENGI_P600)
            set_engine(ENGI_P600);
        apply_preset((uint32_t)first_dest);
    }
    return 1;
}

/* Export selected P600 track patch as a standard 37-byte Sequential Prophet-600 SysEx file. */
static uint32_t p600_fs_export(uint8_t *buf, uint32_t cap)
{
    static p6imp_t m;
    uint32_t prog;
    if (cap < 37u || TSEL->eng_req % NENGINES != ENGI_P600)
        return 0;
    prog = TSEL->preset < 100u ? TSEL->preset : 0u;
    p6_from_track(TSEL, &m);
    buf[0] = 0xF0u;
    p6_to_sci(&m, prog, buf + 1u);
    buf[36] = 0xF7u;
    return 37u;
}

static void p600_boot(void)
{
    int n;
    uint32_t i;
    p6st_ok = 1u;
    n = st_load(OBJ_P600, &p6st, sizeof p6st);
    if (p6st.magic == P6ST_MAGIC && p6st.n == P6_NIMP &&
        ((p6st.ver == 2u && n == (int)sizeof p6st) || (p6st.ver == 1u && n == (int)P6ST_V1_LEN))) {
        for (i = 0; i < P6_NIMP; i++) {
            p6_imp[i].name[15] = 0;
            if (p6_imp[i].dest > 254u || p6_imp[i].used > 1u)
                p6_imp[i].used = 0;
            if (p6st.ver == 1u)
                p6st.x2[i] = P6X2_NEUTRAL;
        }
        p6st.ver = 2u;
    } else {
        memset(&p6st, 0, sizeof p6st);
    }
    p6_booted = 1;
    p6_dirty = 0;
    fs1_p600_load_fn = p600_fs_load;
    fs1_p600_export_fn = p600_fs_export;
    p600_apply();
}

static void p600_store_poll(void)
{
    if (!p6_dirty || fm1_ms - p6_dirty_ms < 1500u || song.playing || !p6st_ok)
        return;
    p6_dirty = 0;
    p6st.magic = P6ST_MAGIC;
    p6st.ver = 2u;
    p6st.n = P6_NIMP;
    if (st_save(OBJ_P600, &p6st, sizeof p6st))
        ui_message("P600: NOT SAVED");
}
