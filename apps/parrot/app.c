/* SPDX-License-Identifier: MPL-2.0 */
/* PARROT: the panel, the screen and what is kept (parrot.c is the engine; parrot.h has the words). Part of the unity
 * build (device/unity.c, host/plat_host.c), after the platform: gfx.c and announce.c are in scope.
 *
 * The panel:
 *   REC teach      SAVE cracker (keep everything)   HOME hold: forget this perch   GLO cage cover
 *   FX ear: window / mirror     SEL keys: sing / peck     ENV seeds: 4, 8, 16, by ear
 *   LFO upside down     EDIT swing     ARP breath: held / whole     SEQ learn the routine (hold: forget it)
 *   PLAY routine     OCT- OCT+ octave
 *   SELECT perch   ALGO wingbeat   PRESET age   K1 head   K2 tail   K3 swing   K4 cheek */
#include "fastmath.h"
#include "parrot.h"

static uint8_t set_dirty;                /* something changed since the last cracker: SAVE is lit */
static const char *const EAR_NAME[2] = {"WINDOW", "MIRROR"};
static const char *const SEEDS_NAME[PR_NSEEDS] = {"4", "8", "16", "BY EAR"};

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { pr_render(lr, n, master_q12); }
void app_panic(void) { pr_panic(); }

/* ------------------------------------------------------------------- kept --- */
/* A cracker keeps everything: the settings and the routine in the store, the phrases in the flash's data area. One
 * sector holds what is on the perches (keep_t), the PR_SECTORS after it are the phrase memory as it is in RAM. The
 * head sector is erased first and written last, so a cracker cut short leaves the perches empty, never wrong. */
#define KEEP_HEAD PLAT_DATA_LO
#define KEEP_DATA (PLAT_DATA_LO + PR_SECTOR)
#define KEEP_MAGIC 0x4B454550u           /* "KEEP" */
typedef struct {
    uint32_t magic, used, sum;           /* bytes of phrase memory in use, and their checksum */
    pr_perch_t p[PR_NPERCH];
    uint32_t hsum;                       /* of everything before it */
} keep_t;

static struct {
    uint8_t on, failed;
    uint32_t i, n;                       /* the sector in hand, of how many */
} ck;

static void perch_defaults(void)
{
    memset(pr_set.p, 0, sizeof pr_set.p);
}

static void settings_defaults(void)
{
    memset(&pr_set, 0, sizeof pr_set);
    pr_set.magic = PR_MAGIC;
    pr_set.age = 1;
    pr_set.bpm = 120;
    pr_guest_defaults();
}

static int perch_ok(const pr_perch_t *p, uint32_t used)
{
    uint32_t i;
    if (!p->len)
        return 1;
    if (p->age >= PR_NAGE || (p->off & 1u) || p->off > used || p->len * PR_AGE[p->age].bytes > used - p->off)
        return 0;
    if (p->tail > p->len || p->head + 1u >= p->tail || p->swing >= p->tail || p->n_onset > PR_NSEED ||
        p->seeds >= PR_NSEEDS)
        return 0;
    for (i = 0; i < p->n_onset; i++)
        if (p->onset[i] >= p->len)
            return 0;
    return 1;
}

static void kept_load(void)              /* the settings, then the phrases if a whole cracker is there */
{
    const keep_t *k = (const keep_t *)(const void *)plat_data(KEEP_HEAD);
    const uint8_t *d = plat_data(KEEP_DATA);
    uint32_t i, ok;
    if (plat_store_load(OBJ_SETTINGS, &pr_set, sizeof pr_set) != (int)sizeof pr_set || pr_set.magic != PR_MAGIC ||
        pr_set.octave < -2 || pr_set.octave > 2 || pr_set.perch >= PR_NPERCH || pr_set.age >= PR_NAGE ||
        pr_set.cheek > 100u || pr_set.ear > 1u || pr_set.cover > 1u || pr_set.bpm < 40u || pr_set.bpm > 240u)
        settings_defaults();
    for (i = 1, ok = pr_set.guest < PR_NGUEST; ok && i < PR_NGUEST; i++) {   /* the visitors' values, each within its own */
        const pr_guest_t *g = PR_GUEST[i];
        ok = pr_set.gv[i][GV_KIND] < g->nkind && pr_set.gv[i][GV_SWITCH] <= 1u && pr_set.gv[i][GV_K1] <= g->knob[0].max &&
             pr_set.gv[i][GV_K2] <= g->knob[1].max && pr_set.gv[i][GV_K3] <= g->knob[2].max;
    }
    if (!ok)
        pr_guest_defaults();
    perch_defaults();
    ok = k && d && k->magic == KEEP_MAGIC && k->used <= PR_ARENA &&
         k->hsum == pr_sum((const uint8_t *)k, sizeof *k - 4u) && k->sum == pr_sum(d, k->used);
    for (i = 0; ok && i < PR_NPERCH; i++)
        ok = perch_ok(&k->p[i], k->used);
    if (ok) {
        memcpy(pr_arena, d, k->used);
        memcpy(pr_set.p, k->p, sizeof pr_set.p);
    }
}

void app_init(void)
{
    pr_init();
    kept_load();
    pr_guest_apply();
    plat_usb_audio_route(1);                 /* the computer's audio comes to the render: the window */
    plat_usb_audio_full(1);                  /* what a computer records is at full level, whatever MASTER says */
}

/* --------------------------------------------------------------------- UI --- */
#define HEAR_N 240u
static struct {
    char msg[2][24];                     /* a short message over the header */
    uint32_t msg_until;
    uint32_t keys, btn;                  /* held at the last input */
    uint32_t held_t[NB];                 /* when a button went down (0: not held, or its hold already acted) */
    uint32_t confirm_until;              /* REC on a perch that knows a phrase: again within this replaces it */
    uint8_t d_head, d_info, d_wave, d_foot, d_bird;   /* what needs drawing again */
    uint8_t wave_for;                    /* the perch wv_* were made for (0xFF none) */
    uint8_t was_teach, mirror_to, teach_age;
    int8_t wv_lo[240], wv_hi[240];       /* the phrase's picture: each column's lowest and highest, +-24 */
    uint8_t hear[HEAR_N];                /* what it heard lately, while it listens */
    uint32_t hear_w, hear_t;
    uint32_t anim_t, blink_t;
    uint8_t blink;
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static uint32_t text_len(const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
}

static void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void secs_text(uint32_t samples, uint32_t rate, char *b)   /* "3.16 S" */
{
    uint32_t cs = samples / rate * 100u + samples % rate * 100u / rate;
    char t[12];
    int_text((int32_t)(cs / 100u), b);
    text_cat(b, ".");
    t[0] = (char)('0' + cs / 10u % 10u);
    t[1] = (char)('0' + cs % 10u);
    t[2] = 0;
    text_cat(b, t);
    text_cat(b, " S");
}

static const char *cheek_word(uint32_t c)
{
    return c == 0u ? "FAITHFUL" : c <= 25u ? "WOBBLY" : c <= 50u ? "CHEEKY" : c <= 75u ? "RUDE" : "FERAL";
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.d_head = 1;
    if (ann_on()) {                          /* and to a screen reader (announce.c, fm1-reader) */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static pr_perch_t *cur(void) { return &pr_set.p[pr_set.perch % PR_NPERCH]; }

static void perch_text(uint32_t i, char *t)  /* "2 EMPTY", "2 YOUNG 3.16 S" */
{
    const pr_perch_t *p = &pr_set.p[i];
    char s[16];
    int_text((int32_t)i + 1, t);
    if (!p->len) {
        text_cat(t, " EMPTY");
        return;
    }
    text_cat(t, " ");
    text_cat(t, PR_AGE[p->age].name);
    text_cat(t, " ");
    secs_text(p->len, pr_rate(p->age), s);
    text_cat(t, s);
}

static const pr_guest_t *visitor_now(void) { return PR_GUEST[pr_set.guest % PR_NGUEST]; }
static const char *visitor_kind(void)        /* "HOUND"; 0 when nobody is visiting */
{
    const pr_guest_t *g = visitor_now();
    return g ? g->kind[pr_set.gv[pr_set.guest][GV_KIND] % g->nkind] : 0;
}

/* a screen reader that has just started listening (or asks) hears the whole screen */
static void speak(void)
{
    char t[136], n[16];
    if (ann_on() && ann_where()) {
        t[0] = 0;
        text_cat(t, APP_NAME ". PERCH ");
        perch_text(pr_set.perch, n);
        text_cat(t, n);
        text_cat(t, ". AGE ");
        text_cat(t, PR_AGE[pr_set.age].name);
        text_cat(t, ". EAR ");
        text_cat(t, EAR_NAME[pr_set.ear]);
        text_cat(t, ". CHEEK ");
        int_text(pr_set.cheek, n);
        text_cat(t, n);
        if (visitor_now()) {
            text_cat(t, ". VISITOR ");
            text_cat(t, visitor_kind());
        }
        if (pr_set.cover)
            text_cat(t, ". COVERED");
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

static void all_dirty(void) { ui.d_head = ui.d_info = ui.d_wave = ui.d_foot = ui.d_bird = 1; }

static void changed(void)                    /* a setting changed */
{
    set_dirty = 1;
    ui.d_info = ui.d_wave = ui.d_foot = 1;
}

/* the phrase's picture: each of 240 columns' lowest and highest sample */
static void wave_make(void)
{
    const pr_perch_t *p = cur();
    uint32_t x;
    ui.wave_for = pr_set.perch;
    for (x = 0; x < 240u; x++) {
        uint32_t a = (uint32_t)((float)p->len * (float)x * (1.0f / 240.0f));
        uint32_t b = (uint32_t)((float)p->len * (float)(x + 1u) * (1.0f / 240.0f)), st = (b - a) / 48u + 1u, i;
        int32_t lo = 0, hi = 0;
        for (i = a; i < b; i += st) {
            int32_t v = pr_peek(p, i);
            if (v < lo)
                lo = v;
            if (v > hi)
                hi = v;
        }
        ui.wv_lo[x] = (int8_t)(lo * 24 / 32768);
        ui.wv_hi[x] = (int8_t)(hi * 24 / 32768);
    }
    ui.d_wave = 1;
}

/* ----------------------------------------------------------------- cracker --- */
static void cracker_start(void)
{
    if (ck.on)
        return;
    if (pr_st.teach != PR_IDLE) {
        app_say("STILL", "LISTENING");
        return;
    }
    pr_routine_run(0);
    pr_hold(1);                              /* silence: the flash stops everything for each sector */
    ck.on = 1;
    ck.failed = 0;
    ck.i = 0;
    ck.n = (pr_bytes_used() + PR_SECTOR - 1u) / PR_SECTOR;
    if (plat_data_erase(KEEP_HEAD))
        ck.failed = 1;
    app_say("CRACKER", "");
}

static void cracker_step(void)               /* one sector a frame, so the screen can show it going down */
{
    keep_t k;
    uint32_t off, j;
    if (!ck.failed && ck.i < ck.n) {
        const uint8_t *f = plat_data(KEEP_DATA + ck.i * PR_SECTOR);
        const uint8_t *r = pr_arena + ck.i * PR_SECTOR;
        if (!f || memcmp(f, r, PR_SECTOR)) {     /* (a sector the flash already has is left alone) */
            off = KEEP_DATA + ck.i * PR_SECTOR;
            if (plat_data_erase(off))
                ck.failed = 1;
            for (j = 0; !ck.failed && j < PR_SECTOR; j += 256u)
                if (plat_data_write(off + j, r + j, 256u))
                    ck.failed = 1;
            f = plat_data(off);              /* read it back: a cracker is only eaten if the flash really has it */
            if (!f || memcmp(f, r, PR_SECTOR))
                ck.failed = 1;
        }
        ck.i++;
        ui.d_head = 1;
        return;
    }
    if (!ck.failed) {
        memset(&k, 0, sizeof k);
        k.magic = KEEP_MAGIC;
        k.used = pr_bytes_used();
        k.sum = pr_sum(pr_arena, k.used);
        memcpy(k.p, pr_set.p, sizeof k.p);
        k.hsum = pr_sum((const uint8_t *)&k, sizeof k - 4u);
        if (plat_data_write(KEEP_HEAD, &k, sizeof k) || !plat_data(KEEP_HEAD) ||
            memcmp(plat_data(KEEP_HEAD), &k, sizeof k) || plat_store_save(OBJ_SETTINGS, &pr_set, sizeof pr_set))
            ck.failed = 1;
    }
    ck.on = 0;
    pr_hold(0);
    if (ck.failed) {
        app_say("CRACKER", "DROPPED");
    } else {
        set_dirty = 0;
        app_say("CRACKER", "EATEN");
    }
    all_dirty();
}

/* ------------------------------------------------------------------- input --- */
static void octave_step(int32_t d)
{
    int32_t o = clamp(pr_set.octave + d, -2, 2);
    char t[4];
    if (o == pr_set.octave)
        return;
    pr_panic();                              /* a key held across the change would not find its note off */
    pr_set.octave = (int8_t)o;
    t[0] = o < 0 ? '-' : '+';
    t[1] = (char)('0' + (o < 0 ? -o : o));
    t[2] = 0;
    changed();
    app_say("OCTAVE", t);
}

static void teach_button(void)
{
    uint32_t i, to = pr_set.perch;
    char t[24];
    if (pr_st.teach == PR_ARMED || pr_st.teach == PR_REC) {
        pr_teach_stop();
        return;
    }
    if (pr_st.teach != PR_IDLE)
        return;
    if (pr_set.ear == PR_EAR_MIRROR) {       /* from itself: onto the next empty perch, this one keeps playing */
        for (i = 1; i < PR_NPERCH; i++)
            if (!pr_set.p[(pr_set.perch + i) % PR_NPERCH].len)
                break;
        if (i == PR_NPERCH) {
            app_say("NO EMPTY", "PERCH");
            return;
        }
        to = (pr_set.perch + i) % PR_NPERCH;
    } else if (pr_set.p[to].len && plat_ms() >= ui.confirm_until) {
        ui.confirm_until = plat_ms() + 2500u;
        app_say("REC AGAIN", "REPLACES IT");
        return;
    }
    ui.confirm_until = 0;
    if (pr_teach(to, pr_set.ear, pr_set.age)) {
        app_say("NO ROOM", "LEFT");
        return;
    }
    ui.mirror_to = (uint8_t)to;
    ui.teach_age = pr_set.age;
    memset(ui.hear, 0, sizeof ui.hear);
    ui.wave_for = 0xFF;
    int_text((int32_t)to + 1, t);
    app_say(pr_set.ear ? "MIRROR TO PERCH" : "LISTENING ON", t);
    all_dirty();
}

static void point_turn(uint32_t which, int32_t e)   /* 0 head, 1 tail, 2 swing */
{
    pr_perch_t *p = cur();
    int32_t step = (int32_t)(p->len / 200u), v;
    char t[16];
    if (!p->len && visitor_now()) {          /* a perch with no phrase: the three knobs are the visitor's */
        const pr_guest_t *g = visitor_now();
        uint8_t *gv = &pr_set.gv[pr_set.guest][GV_K1 + which];
        *gv = (uint8_t)clamp((int32_t)*gv + e, 0, g->knob[which].max);
        pr_guest_apply();
        changed();
        ui.d_bird = 1;
        int_text(*gv, t);
        app_say(g->knob[which].name, t);
        return;
    }
    if (!p->len) {
        app_say("PERCH", "EMPTY");
        return;
    }
    if (step < 1)
        step = 1;
    if (which == 0) {
        v = clamp((int32_t)p->head + e * step, 0, (int32_t)p->tail - 16);
        p->head = (uint32_t)(v < 0 ? 0 : v);
        if (p->swing < p->head)
            p->swing = p->head;
        secs_text(p->head, pr_rate(p->age), t);
        app_say("HEAD", t);
    } else if (which == 1) {
        v = clamp((int32_t)p->tail + e * step, (int32_t)p->head + 16, (int32_t)p->len);
        if (v > (int32_t)p->len)
            v = (int32_t)p->len;
        if ((uint32_t)v > p->head + 1u)
            p->tail = (uint32_t)v;
        if (p->swing >= p->tail)
            p->swing = p->tail - 1u;
        secs_text(p->tail, pr_rate(p->age), t);
        app_say("TAIL", t);
    } else {
        v = clamp((int32_t)p->swing + e * step, (int32_t)p->head, (int32_t)p->tail - 16);
        p->swing = (uint32_t)(v < (int32_t)p->head ? (int32_t)p->head : v);
        p->flags |= PF_SWING;
        secs_text(p->swing, pr_rate(p->age), t);
        app_say("SWING", t);
    }
    changed();
}

static void flag_toggle(uint32_t f, const char *name, const char *off, const char *on)
{
    pr_perch_t *p = cur();
    if (!p->len) {
        app_say("PERCH", "EMPTY");
        return;
    }
    p->flags ^= (uint8_t)f;
    changed();
    app_say(name, p->flags & f ? on : off);
}

static void button(uint32_t k)
{
    pr_perch_t *p = cur();
    char t[24];
    switch (k) {
    case B_OCTDN:
        octave_step(-1);
        break;
    case B_OCTUP:
        octave_step(1);
        break;
    case B_REC:
        teach_button();
        break;
    case B_SAVE:
        cracker_start();
        break;
    case B_FX:
        pr_set.ear ^= 1u;
        changed();
        app_say("EAR", EAR_NAME[pr_set.ear]);
        break;
    case B_GLO:
        pr_set.cover ^= 1u;
        changed();
        ui.d_bird = 1;
        app_say("CAGE COVER", pr_set.cover ? "ON" : "OFF");
        break;
    case B_SEL:
        if (!p->len) {                       /* a perch with no phrase: who comes to visit */
            pr_set.guest = (uint8_t)((pr_set.guest + 1u) % PR_NGUEST);
            pr_guest_apply();
            changed();
            ui.d_bird = 1;
            app_say("VISITOR", visitor_now() ? visitor_kind() : "NOBODY");
            break;
        }
        flag_toggle(PF_PECK, "KEYS", "SING", "PECK");
        break;
    case B_LFO:
        flag_toggle(PF_UPSIDE, "HANGING", "UPRIGHT", "UPSIDE DOWN");
        break;
    case B_EDIT:
        flag_toggle(PF_SWING, "SWING", "OFF", "ON");
        break;
    case B_ARP:
        if (!p->len && visitor_now()) {      /* the visitor's switch */
            const pr_guest_t *g = visitor_now();
            uint8_t *sw = &pr_set.gv[pr_set.guest][GV_SWITCH];
            *sw ^= 1u;
            pr_guest_apply();
            changed();
            app_say(g->sw, *sw ? g->sw_on : g->sw_off);
            break;
        }
        flag_toggle(PF_WHOLE, "BREATH", "HELD", "WHOLE");
        break;
    case B_ENV:
        if (!p->len && visitor_now()) {      /* the visitor's kind */
            const pr_guest_t *g = visitor_now();
            uint8_t *kind = &pr_set.gv[pr_set.guest][GV_KIND];
            *kind = (uint8_t)((*kind + 1u) % g->nkind);
            pr_guest_apply();
            changed();
            ui.d_bird = 1;
            app_say(g->name, visitor_kind());
            break;
        }
        if (!p->len) {
            app_say("PERCH", "EMPTY");
            break;
        }
        p->seeds = (uint8_t)((p->seeds + 1u) % PR_NSEEDS);
        changed();
        t[0] = 0;
        if (p->seeds == PR_SEEDS_EAR) {
            int_text((int32_t)pr_seed_count(p), t);
            text_cat(t, " ");
        }
        text_cat(t, SEEDS_NAME[p->seeds]);
        app_say("SEEDS", t);
        break;
    case B_PLAY:
        pr_routine_run(!pr_st.running);
        app_say("ROUTINE", pr_st.running ? "STOP" : "GO");
        ui.d_foot = 1;
        break;
    case B_SEQ:
    case B_HOME:
        ui.held_t[k] = plat_ms();            /* a press acts when let go; held a second does something bigger */
        break;
    default:
        break;
    }
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms();
    int32_t e;
    char t[24];
    touch_poll();                            /* the sensed keys' presses, velocities and pressure */
    keys = touch_keys();
    if (ck.on) {                             /* a cracker is going down: hands off */
        for (k = 0; k < NE; k++)
            (void)plat_enc((int)k);
        ui.keys = keys;
        ui.btn = btn;
        return;
    }
    for (k = 0; k < NKEYS; k++) {            /* key 0 is F3 (MIDI 53) */
        uint32_t bit = 1u << k, v;
        int32_t note = 53 + (int32_t)k + 12 * pr_set.octave;
        if ((keys & bit) && !(ui.keys & bit)) {
            v = touch_vel(k);
            pr_note(note, v ? v : 1u);
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | v << 24, TO_USB | TO_BLE);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            pr_note(note, 0);
            plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)note << 16, TO_USB | TO_BLE);
        }
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit))
            button(k);
    }
    for (k = 0; k < NB; k++) {               /* SEQ and HOME: a press, or held a second */
        if (!ui.held_t[k])
            continue;
        if (btn >> k & 1u) {
            if (now - ui.held_t[k] < 1000u)
                continue;
            ui.held_t[k] = 0;
            if (k == B_SEQ) {
                pr_routine_forget();
                pr_routine_learn(0);
                changed();
                app_say("ROUTINE", "FORGOTTEN");
            } else if (cur()->len && pr_st.teach == PR_IDLE) {
                int_text(pr_set.perch + 1, t);
                pr_forget(pr_set.perch);
                ui.wave_for = 0xFF;
                changed();
                all_dirty();
                app_say("FORGOTTEN", t);
            }
        } else {
            ui.held_t[k] = 0;
            if (k == B_SEQ) {
                pr_routine_learn(!pr_st.learning);
                app_say("ROUTINE", pr_st.learning ? "KEPT" : "LEARNING");
                ui.d_foot = 1;
            } else {
                app_say("HOLD HOME", "TO FORGET");
            }
        }
    }
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0)
            continue;
        switch (k) {
        case EN_SELECT:
            if (pr_st.teach != PR_IDLE)
                break;
            pr_set.perch = (uint8_t)clamp((int32_t)pr_set.perch + e, 0, (int32_t)PR_NPERCH - 1);
            ui.wave_for = 0xFF;
            changed();
            perch_text(pr_set.perch, t);
            app_say("PERCH", t);
            break;
        case EN_ALGO:
            pr_set.bpm = (uint16_t)clamp((int32_t)pr_set.bpm + e, 40, 240);
            changed();
            int_text(pr_set.bpm, t);
            app_say(pr_st.ext ? "FLOCK LEADS" : "WINGBEAT", t);
            break;
        case EN_PRESET:
            pr_set.age = (uint8_t)clamp((int32_t)pr_set.age + e, 0, (int32_t)PR_NAGE - 1);
            changed();
            t[0] = 0;
            text_cat(t, PR_AGE[pr_set.age].name);
            text_cat(t, " ");
            secs_text(pr_room_samples(pr_set.age), pr_rate(pr_set.age), t + text_len(t));
            app_say("AGE", t);
            break;
        case EN_K1:
        case EN_K2:
        case EN_K3:
            point_turn(k - EN_K1, e);
            break;
        default:
            pr_set.cheek = (uint8_t)clamp((int32_t)pr_set.cheek + 2 * e, 0, 100);
            changed();
            int_text(pr_set.cheek, t);
            text_cat(t, " ");
            text_cat(t, cheek_word(pr_set.cheek));
            app_say("CHEEK", t);
            break;
        }
    }
    ui.keys = keys;
    ui.btn = btn;
}

static void lights(void)
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS;
    const pr_perch_t *p = cur();
    uint32_t now = plat_ms(), b = 0, dimk = 0, i, n;
    if (pr_st.teach == PR_REC || (pr_st.teach == PR_ARMED && (now >> 8 & 1u)))
        b |= 1u << B_REC;
    if (pr_st.running)
        b |= 1u << B_PLAY;
    if (pr_st.learning)
        b |= 1u << B_SEQ;
    if (set_dirty && !ck.on)
        b |= 1u << B_SAVE;
    if (pr_set.cover)
        b |= 1u << B_GLO;
    if (pr_set.ear)
        b |= 1u << B_FX;
    if (p->flags & PF_PECK)
        b |= 1u << B_SEL;
    if (p->flags & PF_UPSIDE)
        b |= 1u << B_LFO;
    if (p->flags & PF_SWING)
        b |= 1u << B_EDIT;
    if (p->flags & PF_WHOLE)
        b |= 1u << B_ARP;
    if (p->len && (p->flags & PF_PECK)) {    /* pecking: the white keys that hold a seed glow */
        n = pr_seed_count(p);
        for (i = 0; i < 16u && i < n; i++)
            dimk |= 1u << WK[i];
    }
    plat_lights(b, ui.keys, ~b & ((1u << NB) - 1u), dimk, 1);
}

void app_input_only(void)
{
    input();
    lights();
}

/* ----------------------------------------------------------------- drawing --- */
#define P_GREEN RGB(70, 190, 90)
#define P_GREEN_D RGB(30, 130, 70)
#define P_BELLY RGB(150, 228, 120)
#define P_HEAD RGB(86, 205, 100)
#define P_FACE RGB(245, 240, 225)
#define P_BEAK RGB(250, 185, 40)
#define P_BEAK_D RGB(70, 60, 60)
#define P_CREST RGB(250, 225, 70)
#define P_RED RGB(225, 65, 55)
#define P_BLUE RGB(50, 120, 225)
#define P_WOOD RGB(150, 100, 55)
#define P_WOOD_D RGB(95, 62, 35)
#define P_FOOT RGB(150, 150, 160)
#define P_CLOTH RGB(52, 48, 110)
#define P_CLOTH_D RGB(36, 33, 80)

static void fill_ellipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, uint16_t c)
{
    int32_t dy;
    for (dy = -ry; dy <= ry; dy++) {
        float f = 1.0f - (float)(dy * dy) / (float)(ry * ry + 1);
        int32_t w = (int32_t)((float)rx * fm_sqrtf(f < 0.0f ? 0.0f : f) + 0.5f);
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}

static void fill_tri(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint16_t c)
{
    int32_t y, t;
#define SWAP(a, b) (t = a, a = b, b = t)
    if (y1 < y0) {
        SWAP(x0, x1);
        SWAP(y0, y1);
    }
    if (y2 < y0) {
        SWAP(x0, x2);
        SWAP(y0, y2);
    }
    if (y2 < y1) {
        SWAP(x1, x2);
        SWAP(y1, y2);
    }
#undef SWAP
    for (y = y0; y <= y2; y++) {
        int32_t xa = y2 == y0 ? x0 : x0 + (x2 - x0) * (y - y0) / (y2 - y0), xb;
        if (y < y1)
            xb = x0 + (x1 - x0) * (y - y0) / (y1 - y0);
        else
            xb = y2 == y1 ? x1 : x1 + (x2 - x1) * (y - y1) / (y2 - y1);
        if (xb < xa) {
            t = xa;
            xa = xb;
            xb = t;
        }
        cv_rect(xa, y, xb - xa + 1, 1, c);
    }
}

/* a point of the head, turned by the tilt about the head's centre */
static float hd_s, hd_c;
static int32_t hd_x, hd_y;
static int32_t hx(int32_t dx, int32_t dy) { return hd_x + (int32_t)((float)dx * hd_c - (float)dy * hd_s); }
static int32_t hy(int32_t dx, int32_t dy) { return hd_y + (int32_t)((float)dx * hd_s + (float)dy * hd_c); }

/* a visitor beside the perch, in the canvas's bottom right corner, looking up at the parrot. The dog: four kinds,
 * told apart by size, coat and ears; its mouth opens as it speaks, its head goes back for a howl, a bark has
 * three strokes in front of it, its tail wags */
static void visitor(void)
{
    static const struct {
        uint16_t coat, ear, muzzle;
        uint8_t size, pointy;
    } DOG[4] = {
        {RGB(236, 230, 214), RGB(150, 100, 60), RGB(236, 230, 214), 82, 1},   /* terrier: small, white, ears up */
        {RGB(214, 138, 58), RGB(140, 80, 36), RGB(240, 234, 220), 92, 1},     /* collie: tan with a white muzzle */
        {RGB(168, 108, 62), RGB(96, 58, 34), RGB(196, 140, 92), 100, 0},      /* hound: brown, long ears */
        {RGB(204, 164, 104), RGB(120, 90, 60), RGB(74, 54, 44), 112, 0},      /* mastiff: big, fawn, a dark muzzle */
    };
    const pr_guest_t *g = visitor_now();
    pr_guest_look_t l;
    int32_t s, up, open, wag, k;
    if (!g)
        return;
    g->look(&l);
    k = pr_set.gv[pr_set.guest][GV_KIND] & 3;
    s = DOG[k].size;
#define VX(x) (104 + ((x) - 104) * s / 100)
#define VY(y) (118 + ((y) - 118) * s / 100)
#define VR(r) ((r) * s / 100)
    up = (int32_t)(fm_clampf(l.howl * 1.6f, 0.0f, 1.0f) * 9.0f) + (l.bark > 0.3f ? 2 : 0);          /* the head goes back to howl */
    open = (int32_t)(fm_clampf(l.mouth * l.level, 0.0f, 1.0f) * 6.0f);
    wag = (int32_t)(l.wag * (l.level > 0.02f ? 5.0f : 2.0f));
    fill_tri(VX(111), VY(112), VX(114), VY(108), VX(118) + wag / 2, VY(96) - (wag < 0 ? -wag : wag) / 2, DOG[k].coat);
    fill_ellipse(VX(105), VY(100), VR(9), VR(15), DOG[k].coat);       /* sitting up */
    fill_ellipse(VX(109), VY(111), VR(9), VR(7), DOG[k].coat);
    cv_rect(VX(97), VY(103), VR(3) + 1, 118 - VY(103), DOG[k].coat);  /* front legs */
    cv_rect(VX(102), VY(105), VR(3) + 1, 118 - VY(105), DOG[k].ear);
    cv_rect(VX(95), 116, VR(5) + 1, 2, DOG[k].coat);
    fill_ellipse(VX(99), VY(80) - up / 3, VR(9), VR(8), DOG[k].coat); /* the head, the muzzle towards the parrot */
    fill_tri(VX(87), VY(86) - up, VX(95), VY(86) - up / 2, VX(90), VY(88) - up + open, C_BLACK);
    if (l.breath > 0.02f)
        cv_rect(VX(89), VY(87) - up, 3, 3 + open, RGB(240, 120, 140));  /* panting: its tongue */
    fill_ellipse(VX(91), VY(83) - up, VR(6), VR(4), DOG[k].muzzle);
    cv_rect(VX(85), VY(81) - up, 3, 2, C_BLACK);
    cv_rect(VX(97), VY(78) - up / 3, 2, 2, C_BLACK);
    if (DOG[k].pointy)
        fill_tri(VX(101), VY(74) - up / 3, VX(107), VY(76) - up / 3, VX(106), VY(65) - up / 3, DOG[k].ear);
    else
        fill_ellipse(VX(105), VY(84) - up / 3, VR(4), VR(8), DOG[k].ear);
    if (l.bark > 0.3f) {                     /* a bark */
        cv_line(VX(84), VY(76) - up, VX(80), VY(69) - up, C_WHITE);
        cv_line(VX(88), VY(74) - up, VX(88), VY(66) - up, C_WHITE);
        cv_line(VX(92), VY(72) - up, VX(96), VY(65) - up, C_WHITE);
    }
#undef VX
#undef VY
#undef VR
}

/* the parrot, 120 x 120: tilt in radians (its head), bob in pixels (down), open 0..1 (its beak), crest 0..1 */
static void bird_draw(float tilt, int32_t bob, float open, float crest, int listening)
{
    int32_t by = bob, gap = (int32_t)(open * 9.0f), cr = (int32_t)(crest * 7.0f), i;
    cv_begin(120, 120, C_BLACK);
    /* tail feathers, behind the perch */
    fill_tri(40, 82 + by, 54, 80 + by, 24, 118, P_BLUE);
    fill_tri(44, 84 + by, 58, 82 + by, 34, 119, P_RED);
    fill_tri(50, 84 + by, 60, 84 + by, 45, 116, P_CREST);
    /* the perch */
    cv_rect(4, 99, 112, 6, P_WOOD);
    cv_rect(4, 104, 112, 1, P_WOOD_D);
    cv_rect(2, 97, 4, 10, P_WOOD_D);
    cv_rect(114, 97, 4, 10, P_WOOD_D);
    if (pr_set.cover) {                      /* the cage cover: a cloth over everything above the perch */
        fill_ellipse(60, 30, 50, 26, P_CLOTH);
        cv_rect(10, 30, 101, 62, P_CLOTH);
        for (i = 0; i < 6; i++) {
            fill_tri(10 + i * 17, 92, 27 + i * 17, 92, 18 + i * 17, 100, P_CLOTH);
            cv_line(27 + i * 17, 26 + (i & 1) * 6, 25 + i * 17, 90, P_CLOTH_D);
        }
        cv_text(44, 40, &FONT_B, "Z", C_GRAY);
        cv_text(56, 30, &FONT_S, "Z", C_DIM);
        cv_text(66, 22, &FONT_XS, "Z", C_DIM);
        cv_rect(56, 96, 7, 5, P_FOOT);
        cv_rect(67, 96, 7, 5, P_FOOT);
        visitor();
        return;
    }
    /* body, belly, wing */
    fill_ellipse(60, 66 + by, 24, 31, P_GREEN);
    fill_ellipse(69, 70 + by, 12, 21, P_BELLY);
    fill_ellipse(48, 68 + by, 13, 24, P_GREEN_D);
    fill_tri(38, 82 + by, 56, 80 + by, 42, 100 + by, P_BLUE);
    cv_line(42, 58 + by, 52, 78 + by, P_GREEN);
    cv_line(46, 54 + by, 56, 74 + by, P_GREEN);
    /* feet on the perch */
    cv_rect(56, 95, 7, 6, P_FOOT);
    cv_rect(67, 95, 7, 6, P_FOOT);
    cv_rect(58, 95, 1, 6, C_BLACK);
    cv_rect(60, 95, 1, 6, C_BLACK);
    cv_rect(69, 95, 1, 6, C_BLACK);
    cv_rect(71, 95, 1, 6, C_BLACK);
    /* the head, turned by the tilt */
    hd_s = fm_sinf(tilt);
    hd_c = fm_cosf(tilt);
    hd_x = 66 + (int32_t)(tilt * 8.0f);
    hd_y = 32 + by;
    for (i = 0; i < 3; i++)                  /* the crest: three feathers that stand up when it is curious */
        fill_tri(hx(-10 + i * 6, -15), hy(-10 + i * 6, -15), hx(-3 + i * 6, -17), hy(-3 + i * 6, -17),
                 hx(-13 + i * 5 - cr, -22 - cr - i), hy(-13 + i * 5 - cr, -22 - cr - i), i == 1 ? P_RED : P_CREST);
    fill_ellipse(hd_x, hd_y, 19, 19, P_HEAD);
    /* the beak: the lower part drops as it speaks, the upper is a big hook */
    fill_tri(hx(12, 7), hy(12, 7), hx(23, 8), hy(23, 8), hx(15, 14 + gap), hy(15, 14 + gap), P_BEAK_D);
    fill_ellipse(hx(19, 1), hy(19, 1), 9, 8, P_BEAK);
    fill_tri(hx(14, 4), hy(14, 4), hx(28, 2), hy(28, 2), hx(24, 17), hy(24, 17), P_BEAK);
    fill_tri(hx(23, 11), hy(23, 11), hx(26, 10), hy(26, 10), hx(24, 17), hy(24, 17), P_BEAK_D);
    cv_rect(hx(17, -1), hy(17, -1), 2, 2, P_BEAK_D);
    /* the bare face and the eye */
    fill_ellipse(hx(5, -2), hy(5, -2), 8, 7, P_FACE);
    if (ui.blink) {
        cv_rect(hx(5, -2) - 3, hy(5, -2), 7, 2, C_BLACK);
    } else {
        fill_ellipse(hx(6, -3), hy(6, -3), 3, 3, C_BLACK);
        cv_rect(hx(6, -3), hy(6, -3) - 2, 2, 2, C_WHITE);
    }
    if (listening) {                         /* sound coming in from the right: three arcs, more of them when louder */
        int32_t n = 1 + (int32_t)(pr_st.in_level * 12.0f);
        for (i = 0; i < 3 && i < n; i++) {
            int32_t x = 103 + i * 6, h = 5 + i * 4;
            cv_line(x, 30 - h, x + 2, 30, C_HI);
            cv_line(x + 2, 30, x, 30 + h, C_HI);
        }
        if (pr_st.teach == PR_ARMED)
            cv_text(92, 2, &FONT_B, "?", C_WHITE);
    } else if (open > 0.05f) {               /* saying something: notes drift up from its beak */
        uint32_t ph = plat_ms() / 40u;
        for (i = 0; i < 2; i++) {
            int32_t k = (int32_t)((ph + (uint32_t)i * 13u) % 26u), x = 99 + i * 9 + (k & 4 ? 1 : 0), y = 44 - k;
            fill_ellipse(x, y + 8, 3, 2, i ? C_HI : C_WHITE);
            cv_rect(x + 2, y, 1, 8, i ? C_HI : C_WHITE);
            cv_rect(x + 2, y, 4, 2, i ? C_HI : C_WHITE);
        }
    }
    visitor();
}

static void bird(void)
{
    uint32_t now = plat_ms();
    float t = (float)(now & 0xFFFFu) * 0.001f, tilt = 0.0f, open = 0.0f, crest = 0.0f, beat;
    int32_t bob = 0;
    int listening = pr_st.teach == PR_ARMED || pr_st.teach == PR_REC;
    pr_guest_look_t gl;
    if (listening) {                         /* head on one side, then the other; all ears */
        tilt = pr_st.teach == PR_ARMED ? 0.38f * fm_sinf(t * 2.1f) : -0.34f + 0.05f * fm_sinf(t * 9.0f);
        crest = 1.0f;
    } else if (visitor_now() && !pr_st.voices && (visitor_now()->look(&gl), gl.level > 0.02f)) {
        tilt = 0.30f + 0.04f * fm_sinf(t * 7.0f);                /* the visitor speaks: it looks down at it, all ears */
        crest = 1.0f;
    } else if (pr_st.voices || pr_st.squawking || pr_st.running) {   /* bobbing in time as it repeats */
        beat = (float)(now % 60000u) * (float)(pr_st.ext && pr_st.ext_bpm ? pr_st.ext_bpm : pr_set.bpm) * (1.0f / 60000.0f);
        beat -= fm_floorf(beat);
        bob = (int32_t)(5.0f * (0.5f - fm_fabsf(beat - 0.5f)) * 2.0f);
        tilt = 0.10f * fm_sinf(beat * FM_TWO_PI);
        open = pr_st.voices || !visitor_now() ? pr_st.out_level * 3.0f : 0.0f;   /* (a visitor's voice is not its own) */
        if (open > 1.0f)
            open = 1.0f;
        crest = pr_st.squawking ? 1.0f : 0.3f;
    }
    bird_draw(tilt, bob, open, crest, listening);
    cv_blit(0, 26);
}

static void row(int32_t y, const char *label, const char *value, uint16_t c)
{
    cv_text(4, y, &FONT_XS, label, C_GRAY);
    cv_text(116 - text_w(&FONT_XS, value), y, &FONT_XS, value, c);
}

static void chip(int32_t x, int32_t y, int32_t w, const char *s, int on)
{
    cv_rect(x, y, w, 15, on ? C_HI : C_LINE);
    cv_text(x + (w - text_w(&FONT_T, s)) / 2, y + 2, &FONT_T, s, on ? C_BLACK : C_GRAY);
}

static void info(void)                       /* right of the parrot, 120 x 120 */
{
    const pr_perch_t *p = cur();
    char t[24], s[16];
    int32_t w;
    cv_begin(120, 120, C_BLACK);
    if (pr_st.teach == PR_ARMED || pr_st.teach == PR_REC) {
        uint32_t rate = pr_rate(ui.teach_age);
        cv_text(4, 2, &FONT_B, "LISTENING", C_WHITE);
        cv_text(4, 22, &FONT_XS, pr_set.ear ? "IN THE MIRROR" : "AT THE WINDOW", C_HI);
        cv_rect(4, 44, 112, 10, C_LINE);     /* how loud it is, and the line it must cross */
        w = (int32_t)(fm_sqrtf(pr_st.in_level > 1.0f ? 1.0f : pr_st.in_level) * 112.0f);
        cv_rect(4, 44, w, 10, pr_st.teach == PR_REC ? P_RED : C_HI);
        cv_rect(4 + 11, 42, 1, 14, C_WHITE);
        if (pr_st.teach == PR_ARMED) {
            cv_text(4, 62, &FONT_XS, "WAITING FOR", C_GRAY);
            cv_text(4, 78, &FONT_XS, "A SOUND", C_GRAY);
        } else {
            secs_text(pr_st.teach_n, rate, s);
            row(62, "HEARD", s, C_WHITE);
        }
        secs_text(pr_st.teach_max - pr_st.teach_n, rate, s);
        row(98, "ROOM", s, C_HI);
        cv_blit(120, 26);
        return;
    }
    row(0, "AGE", PR_AGE[pr_set.age].name, C_HI);
    row(17, "EAR", EAR_NAME[pr_set.ear], C_HI);
    int_text(pr_set.cheek, t);
    row(34, "CHEEK", t, C_HI);
    cv_rect(4, 50, 112, 4, C_LINE);
    cv_rect(4, 50, pr_set.cheek * 112 / 100, 4, pr_set.cheek > 75u ? P_RED : C_HI);
    if (pr_st.ext) {
        int_text(pr_st.ext_bpm, t);
        row(58, "FLOCK", t, C_WHITE);
    } else {
        int_text(pr_set.bpm, t);
        row(58, "WINGBEAT", t, C_HI);
    }
    t[0] = 0;
    if (!p->len) {
        text_cat(t, visitor_now() ? visitor_kind() : "SQUAWK");
    } else if (p->flags & PF_PECK) {
        text_cat(t, "PECK ");
        int_text((int32_t)pr_seed_count(p), s);
        text_cat(t, s);
        if (p->seeds == PR_SEEDS_EAR)
            text_cat(t, " EAR");
    } else {
        text_cat(t, "SING");
    }
    row(75, "KEYS", t, C_HI);
    if (!p->len && visitor_now()) {          /* the visitor's moods instead of the phrase's lamps */
        const pr_guest_t *g = visitor_now();
        const uint8_t *gv = pr_set.gv[pr_set.guest];
        chip(4, 100, 35, g->knob[0].name, gv[GV_K1]);
        chip(41, 100, 33, g->knob[1].name, gv[GV_K2]);
        chip(76, 100, 40, g->sw, gv[GV_SWITCH]);
        cv_blit(120, 26);
        return;
    }
    chip(4, 100, 36, "SWING", p->flags & PF_SWING);
    chip(42, 100, 38, "UPSIDE", p->flags & PF_UPSIDE);
    chip(82, 100, 34, p->flags & PF_WHOLE ? "WHOLE" : "HELD", p->flags & PF_WHOLE);
    cv_blit(120, 26);
}

static void header(void)
{
    char t[24];
    uint32_t now = plat_ms();
    cv_begin(240, 26, C_BLACK);
    if (ck.on) {                             /* a cracker going down, bite by bite */
        int32_t w = ck.n ? (int32_t)(ck.i * 150u / ck.n) : 150;
        cv_text(8, 5, &FONT_B, "CRACKER", C_WHITE);
        cv_rect(80, 7, 152, 12, P_BEAK);
        cv_rect(80, 7, w, 12, C_BLACK);
        cv_rect(80, 7, 152, 1, P_WOOD);
        cv_rect(80, 18, 152, 1, P_WOOD);
    } else if (now < ui.msg_until) {
        int32_t x = cv_text(8, 5, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 5, &FONT_B, ui.msg[1], C_HI);
    } else {
        const pr_perch_t *p = cur();
        int32_t x = cv_text(8, 5, &FONT_B, APP_NAME, C_WHITE);
        if (pr_st.usb)
            cv_text(x + 8, 9, &FONT_T, "WINDOW OPEN", C_HI);
        t[0] = 0;
        text_cat(t, "PERCH ");
        int_text(pr_set.perch + 1, t + 6);
        x = 232 - text_w(&FONT_B, t);
        cv_text(x, 5, &FONT_B, t, C_HI);
        if (p->len) {
            char g[12] = "GEN ";
            int_text(p->gen, g + 4);
            cv_text(x - 8 - text_w(&FONT_T, g), 9, &FONT_T, g, C_GRAY);
        }
    }
    cv_rect(0, 25, 240, 1, C_LINE);
    cv_blit(0, 0);
}

static void wave(void)                       /* the phrase: 240 x 52 */
{
    const pr_perch_t *p = cur();
    int32_t x, mid = 26;
    uint32_t i, n;
    cv_begin(240, 52, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    if (pr_st.teach == PR_ARMED || pr_st.teach == PR_REC) {      /* while it listens: what it has been hearing */
        for (x = 0; x < 80; x++) {           /* the newest at the right, four seconds across */
            int32_t h = ui.hear[(ui.hear_w + HEAR_N - 80u + (uint32_t)x) % HEAR_N];
            cv_rect(x * 3, mid - h, 2, 2 * h + 1, h > 3 ? (pr_st.teach == PR_REC ? P_RED : C_HI) : C_DIM);
        }
        cv_rect(0, mid - 3, 240, 1, C_LINE);  /* the line a sound must cross */
        cv_rect(0, mid + 3, 240, 1, C_LINE);
        cv_blit(0, 146);
        return;
    }
    if (!p->len) {
        char t[40];
        const char *l2 = "REC TEACHES IT A PHRASE";
        t[0] = 0;
        if (visitor_now()) {
            text_cat(t, "A ");
            text_cat(t, visitor_kind());
            text_cat(t, " IS VISITING");
            l2 = "THE KEYS ARE ITS VOICE";
        } else {
            text_cat(t, "THIS PERCH IS EMPTY");
        }
        cv_text((240 - text_w(&FONT_XS, t)) / 2, 10, &FONT_XS, t, visitor_now() ? C_HI : C_GRAY);
        cv_text((240 - text_w(&FONT_XS, l2)) / 2, 28, &FONT_XS, l2, C_DIM);
        cv_blit(0, 146);
        return;
    }
    if (ui.wave_for != pr_set.perch)
        wave_make();
    {
        int32_t xh = (int32_t)((float)p->head * 240.0f / (float)p->len);
        int32_t xt = (int32_t)((float)p->tail * 240.0f / (float)p->len), xs;
        for (x = 0; x < 240; x++) {
            int in = x >= xh && x < xt;
            cv_rect(x, mid - ui.wv_hi[x], 1, ui.wv_hi[x] - ui.wv_lo[x] + 1, in ? C_HI : C_DIM);
        }
        if (p->flags & PF_PECK) {            /* the seeds: where each white key starts */
            n = pr_seed_count(p);
            for (i = 0; i < n && i < PR_NSEED; i++) {
                xs = (int32_t)((float)pr_seed_at(p, i) * 240.0f / (float)p->len);
                cv_rect(xs, 3, 1, 46, C_AMB);
                cv_rect(xs, 3, 3, 3, C_AMB);
            }
        }
        cv_rect(xh, 2, 1, 49, C_WHITE);      /* head: a flag to the right; tail: to the left */
        fill_tri(xh, 2, xh + 6, 5, xh, 8, C_WHITE);
        if (xt > 239)
            xt = 239;
        cv_rect(xt, 2, 1, 49, C_WHITE);
        fill_tri(xt, 2, xt - 6, 5, xt, 8, C_WHITE);
        if ((p->flags & PF_SWING) && !(p->flags & PF_PECK)) {    /* the swing: a ring at the top, a bar under the loop */
            xs = (int32_t)((float)p->swing * 240.0f / (float)p->len);
            cv_rect(xs, 2, 1, 49, P_BEAK);
            cv_rect(xs, 48, xt - xs, 2, P_BEAK);
        }
        if (pr_st.play_pos >= 0 && pr_st.play_perch == pr_set.perch && pr_st.voices) {
            x = (int32_t)((float)pr_st.play_pos * 240.0f / (float)p->len);
            cv_rect(x, 2, 1, 49, P_RED);
        }
    }
    cv_blit(0, 146);
}

static void footer(void)                     /* the perches, the memory, the routine: 240 x 42 */
{
    uint32_t i, used = pr_bytes_used();
    char t[16];
    cv_begin(240, 42, C_BLACK);
    cv_rect(0, 0, 240, 1, C_LINE);
    for (i = 0; i < PR_NPERCH; i++) {
        const pr_perch_t *p = &pr_set.p[i];
        int32_t x = 4 + (int32_t)i * 45;
        int here = i == pr_set.perch, teach = pr_st.teach != PR_IDLE && pr_st.teach_perch == i;
        if (here)
            cv_rect(x, 3, 42, 26, C_LINE);
        cv_rect(x + 3, 21, 36, 3, teach ? P_RED : P_WOOD);
        int_text((int32_t)i + 1, t);
        cv_text(x + 3, 4, &FONT_T, t, here ? C_WHITE : C_GRAY);
        if (p->len) {                        /* someone sits here: a small bird, and how long its phrase is */
            fill_ellipse(x + 12, 16, 4, 5, here ? P_GREEN : P_GREEN_D);
            fill_ellipse(x + 14, 10, 3, 3, here ? P_HEAD : P_GREEN_D);
            cv_rect(x + 17, 10, 3, 2, P_BEAK);
            secs_text(p->len, pr_rate(p->age), t);
            t[text_len(t) - 2u] = 0;
            cv_text(x + 40 - text_w(&FONT_T, t), 4, &FONT_T, t, here ? C_HI : C_GRAY);
        }
    }
    cv_text(188, 3, &FONT_T, "MEMORY", C_GRAY);
    cv_rect(188, 16, 48, 5, C_LINE);
    cv_rect(188, 16, (int32_t)(used / (PR_ARENA / 48u)), 5, C_HI);
    int_text((int32_t)plat_cpu_pct(), t);
    text_cat(t, "%");
    cv_text(184, 22, &FONT_T, "EFFORT", C_DIM);
    cv_text(236 - text_w(&FONT_T, t), 22, &FONT_T, t, C_GRAY);
    for (i = 0; i < PR_STEPS; i++) {         /* the routine: a step with notes is lit, the step now is white */
        uint32_t k, has = 0;
        for (k = 0; k < PR_POLY; k++)
            has |= pr_set.rt[i][k].note;
        cv_rect(4 + (int32_t)i * 7 + (int32_t)(i / 4u) * 1, 34, 5, 5,
                (int32_t)i == pr_st.step && pr_st.running ? C_WHITE : has ? (pr_st.learning ? P_RED : C_HI) :
                i % 4u == 0u ? C_DIM : C_LINE);
    }
    cv_blit(0, 198);
}

void app_ui_init(void)
{
    touch_on(1);                             /* velocity and pressure: the keys' readings on */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    memset(&ui, 0, sizeof ui);
    ui.wave_for = 0xFF;
    all_dirty();
}

void app_frame(void)
{
    static uint32_t last_voices, last_step, last_usb, last_ext, last_cpu, cpu_t;
    uint32_t now = plat_ms(), moving;
    char t[16];
    input();
    lights();
    speak();
    if (ck.on)
        cracker_step();
    if (pr_teach_poll()) {                   /* a phrase was just learnt */
        if (pr_set.ear == PR_EAR_MIRROR || pr_st.teach_perch != pr_set.perch)
            pr_set.perch = pr_st.teach_perch;
        ui.wave_for = 0xFF;
        secs_text(cur()->len, pr_rate(cur()->age), t);
        app_say("LEARNT", t);
        set_dirty = 1;
        all_dirty();
    }
    if (ui.was_teach != pr_st.teach) {
        if (pr_st.teach == PR_IDLE && ui.was_teach == PR_ARMED)
            app_say("NEVER", "MIND");
        ui.was_teach = pr_st.teach;
        all_dirty();
    }
    moving = pr_st.teach == PR_ARMED || pr_st.teach == PR_REC || pr_st.voices || pr_st.squawking || pr_st.running;
    if (moving && now - ui.anim_t >= 66u) {  /* 15 pictures a second while something is going on */
        ui.anim_t = now;
        ui.d_bird = 1;
        if (pr_st.teach != PR_IDLE) {
            ui.d_info = 1;
            if (now - ui.hear_t >= 50u) {
                float l = fm_sqrtf(pr_st.in_level > 1.0f ? 1.0f : pr_st.in_level);
                ui.hear_t = now;
                ui.hear[ui.hear_w++ % HEAR_N] = (uint8_t)(l * 24.0f);
            }
            ui.d_wave = 1;
        } else if (pr_st.voices) {
            ui.d_wave = 1;
        }
    }
    if (!moving && !ui.blink && now - ui.blink_t > 4200u) {      /* at rest it blinks now and then */
        ui.blink = 1;
        ui.blink_t = now;
        ui.d_bird = 1;
    } else if (ui.blink && now - ui.blink_t > 160u) {
        ui.blink = 0;
        ui.blink_t = now;
        ui.d_bird = 1;
    }
    if ((uint32_t)(pr_st.voices | pr_st.squawking) != last_voices) {
        last_voices = (uint32_t)(pr_st.voices | pr_st.squawking);
        ui.d_bird = ui.d_wave = 1;
    }
    if ((uint32_t)(pr_st.step + 1) + pr_st.running * 64u + pr_st.learning * 128u != last_step) {
        last_step = (uint32_t)(pr_st.step + 1) + pr_st.running * 64u + pr_st.learning * 128u;
        ui.d_foot = 1;
    }
    if (pr_st.usb != last_usb) {
        last_usb = pr_st.usb;
        ui.d_head = 1;
    }
    if ((uint32_t)pr_st.ext * 1000u + pr_st.ext_bpm != last_ext) {
        last_ext = (uint32_t)pr_st.ext * 1000u + pr_st.ext_bpm;
        ui.d_info = 1;
    }
    if (now - cpu_t > 250u) {                /* the effort, four times a second */
        cpu_t = now;
        if (plat_cpu_pct() != last_cpu) {
            last_cpu = plat_cpu_pct();
            ui.d_foot = 1;
        }
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.d_head = 1;
    }
    if (ui.d_head) {
        ui.d_head = 0;
        header();
    }
    if (ui.d_bird) {
        ui.d_bird = 0;
        bird();
    }
    if (ui.d_info) {
        ui.d_info = 0;
        info();
    }
    if (ui.d_wave) {
        ui.d_wave = 0;
        wave();
    }
    if (ui.d_foot) {
        ui.d_foot = 0;
        footer();
    }
}

#ifdef PLAT_HOST
void app_host_reboot(void)                   /* a power cycle: RAM holds nothing */
{
    memset(pr_arena, 0, PR_ARENA);
    memset(&pr_set, 0, sizeof pr_set);
    memset(&ck, 0, sizeof ck);
    set_dirty = 0;
}

static int ms_of(uint32_t n, uint32_t rate) { return (int)((uint64_t)n * 1000u / rate); }
static int db10(float v) { return v < 1e-5f ? -1000 : (int)(200.0f * log10f(v)); }   /* tenths of a dB */

int app_expect(const char *what, int *got)
{
    const pr_perch_t *p = cur();
    uint32_t rate = pr_rate(p->age);
    if (!strcmp(what, "octave"))
        *got = pr_set.octave;
    else if (!strcmp(what, "perch"))             /* 1..4 */
        *got = pr_set.perch + 1;
    else if (!strcmp(what, "age"))               /* the age the next phrase is taught at, 0 CHICK .. 4 ANCIENT */
        *got = pr_set.age;
    else if (!strcmp(what, "page"))              /* this perch's phrase's age */
        *got = p->len ? p->age : -1;
    else if (!strcmp(what, "ear"))
        *got = pr_set.ear;
    else if (!strcmp(what, "cheek"))
        *got = pr_set.cheek;
    else if (!strcmp(what, "bpm"))
        *got = pr_set.bpm;
    else if (!strcmp(what, "cover"))
        *got = pr_set.cover;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "teach"))             /* 0 idle, 1 waiting for a sound, 2 listening */
        *got = pr_st.teach;
    else if (!strcmp(what, "voices"))
        *got = pr_st.voices;
    else if (!strcmp(what, "squawk"))
        *got = pr_st.squawking != 0;
    else if (!strcmp(what, "used"))              /* bytes of phrase memory in use */
        *got = (int)pr_bytes_used();
    else if (!strcmp(what, "room_ms"))           /* what still fits at the age set */
        *got = ms_of(pr_room_samples(pr_set.age), pr_rate(pr_set.age));
    else if (!strcmp(what, "len"))               /* this perch's phrase, samples */
        *got = (int)p->len;
    else if (!strcmp(what, "len_ms"))
        *got = ms_of(p->len, rate);
    else if (!strcmp(what, "head_ms"))
        *got = ms_of(p->head, rate);
    else if (!strcmp(what, "tail_ms"))
        *got = ms_of(p->tail, rate);
    else if (!strcmp(what, "swing_ms"))
        *got = ms_of(p->swing, rate);
    else if (!strcmp(what, "gen"))
        *got = p->gen;
    else if (!strcmp(what, "flags"))             /* 1 swing, 2 upside down, 4 whole, 8 peck */
        *got = p->flags;
    else if (!strcmp(what, "seeds"))             /* how many */
        *got = (int)pr_seed_count(p);
    else if (!strncmp(what, "seed_ms", 7))       /* seed_msN: where seed N starts */
        *got = ms_of(pr_seed_at(p, (uint32_t)atoi(what + 7)), rate);
    else if (!strcmp(what, "perches"))           /* how many know a phrase */
        *got = (pr_set.p[0].len != 0) + (pr_set.p[1].len != 0) + (pr_set.p[2].len != 0) + (pr_set.p[3].len != 0);
    else if (!strcmp(what, "running"))
        *got = pr_st.running;
    else if (!strcmp(what, "learning"))
        *got = pr_st.learning;
    else if (!strcmp(what, "step"))
        *got = pr_st.step;
    else if (!strcmp(what, "ext"))
        *got = pr_st.ext;
    else if (!strcmp(what, "ext_bpm"))
        *got = pr_st.ext_bpm;
    else if (!strcmp(what, "notes")) {           /* notes in the routine */
        uint32_t i, k, n = 0;
        for (i = 0; i < PR_STEPS; i++)
            for (k = 0; k < PR_POLY; k++)
                n += pr_set.rt[i][k].note != 0;
        *got = (int)n;
    } else if (!strncmp(what, "note_at", 7))     /* note_atN: the first note of step N (0 none) */
        *got = pr_set.rt[(uint32_t)atoi(what + 7) % PR_STEPS][0].note;
    else if (!strcmp(what, "in_db"))             /* what the ear hears, tenths of a dB (-1000: nothing) */
        *got = db10(pr_st.in_level);
    else if (!strcmp(what, "out_db"))
        *got = db10(pr_st.out_level);
    else if (!strcmp(what, "usb"))
        *got = pr_st.usb;
    else if (!strcmp(what, "visitor"))           /* 0 nobody, 1 the dog */
        *got = pr_set.guest;
    else if (!strcmp(what, "kind"))              /* the visitor's kind (the dog: 0 terrier .. 3 mastiff) */
        *got = pr_set.gv[pr_set.guest][GV_KIND];
    else if (!strncmp(what, "visitor_k", 9))     /* visitor_k1..3: its knobs; visitor_k4: its switch */
        *got = pr_set.gv[pr_set.guest][GV_K1 + (uint32_t)(atoi(what + 9) - 1) % 4u];
    else if (!strcmp(what, "cracker"))           /* a cracker is going down */
        *got = ck.on;
    else
        return 0;
    return 1;
}
#endif
