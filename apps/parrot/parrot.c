/* SPDX-License-Identifier: MPL-2.0 */
/* PARROT's engine (parrot.h). Its own -O2 unit. Everything from pr_render down runs in the audio interrupt.
 *
 * Memory: the phrases are one block of PR_ARENA bytes in the pool, shared by the perches: a phrase is taught into
 * the free space at its end, and forgetting one closes the gap (pr_forget). Nothing here allocates. */
#include "parrot.h"
#include "plat.h"
#include "fastmath.h"

#define FS 44100.0f
#define THRESH 0.01f                     /* -40 dBFS: sound has arrived */
#define QUIET_S 1.5f                     /* this long below it and the parrot stops listening by itself */
#define KEEP_S 0.25f                     /* ... keeping this much after the last sound */

const pr_age_t PR_AGE[PR_NAGE] = {
    {"CHICK", 1, 2}, {"YOUNG", 2, 2}, {"GROWN", 2, 1}, {"OLD", 4, 1}, {"ANCIENT", 8, 1}};

const pr_guest_t *const PR_GUEST[PR_NGUEST] = {0, &pr_guest_dog};
static const pr_guest_t *guest;         /* who is visiting (0: nobody); read by the interrupt */

pr_set_t pr_set;
pr_state_t pr_st;
uint8_t pr_arena[PR_ARENA] PLAT_POOL;

/* (the chip's toolchain has no string.h for a unit of its own) */
static void zero(void *p, uint32_t n)
{
    uint8_t *d = p;
    while (n--)
        *d++ = 0;
}
static void copy_down(uint8_t *d, const uint8_t *s, uint32_t n)   /* to a lower address: forwards is safe */
{
    while (n--)
        *d++ = *s++;
}

static volatile uint8_t hold;            /* the main loop has the memory: silence, and no reads of it */
static uint32_t rng = 0x2F6E2B1u;
static inline uint32_t rnd(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}
static inline float rndf(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }   /* 0 .. 1 */

/* ------------------------------------------------------------- the phrases --- */
uint32_t pr_rate(uint32_t age) { return 44100u / PR_AGE[age % PR_NAGE].div; }

uint32_t pr_bytes_used(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < PR_NPERCH; i++)
        if (pr_set.p[i].len)
            n += (pr_set.p[i].len * PR_AGE[pr_set.p[i].age].bytes + 1u) & ~1u;
    return n;
}

uint32_t pr_room_samples(uint32_t age) { return (PR_ARENA - pr_bytes_used()) / PR_AGE[age % PR_NAGE].bytes; }

int32_t pr_peek(const pr_perch_t *p, uint32_t i)
{
    if (i >= p->len)
        return 0;
    if (PR_AGE[p->age].bytes == 2)
        return ((const int16_t *)(const void *)(pr_arena + p->off))[i];
    return (int32_t)((const int8_t *)(pr_arena + p->off))[i] * 256;
}

uint32_t pr_seed_count(const pr_perch_t *p)
{
    uint32_t i, n = 0;
    if (!p->len)
        return 0;
    if (p->seeds != PR_SEEDS_EAR)
        return 4u << p->seeds;
    for (i = 0; i < p->n_onset; i++)
        n += p->onset[i] >= p->head && p->onset[i] < p->tail;
    return n ? n : 1u;
}

uint32_t pr_seed_at(const pr_perch_t *p, uint32_t k)
{
    uint32_t i, n = 0;
    if (p->seeds != PR_SEEDS_EAR) {
        uint32_t cnt = 4u << p->seeds;
        if (k >= cnt)
            return p->tail;
        return p->head + (p->tail - p->head) * k / cnt;   /* (under 2^19 samples by 16: no overflow) */
    }
    for (i = 0; i < p->n_onset; i++)
        if (p->onset[i] >= p->head && p->onset[i] < p->tail && n++ == k)
            return p->onset[i];
    return k ? p->tail : p->head;
}

/* where sounds begin: a peak follower against a slow average of itself */
static void find_onsets(pr_perch_t *p)
{
    float rate = (float)pr_rate(p->age), fast = 0.0f, slow = 0.0f;
    float kf = 1.0f / (0.012f * rate), ks = 1.0f / (0.05f * rate);
    uint32_t i, gap = (uint32_t)(0.06f * rate), last = 0;
    p->n_onset = 0;
    for (i = 0; i < p->len && p->n_onset < PR_NSEED; i++) {
        float x = fm_fabsf((float)pr_peek(p, i) * (1.0f / 32768.0f));
        if (x > fast)
            fast = x;
        else
            fast += (x - fast) * kf;
        if (fast > 0.03f && fast > 3.0f * slow + 0.02f && (!p->n_onset || i - last >= gap)) {
            p->onset[p->n_onset++] = i;
            last = i;
        }
        slow += (fast - slow) * ks;
    }
}

/* ------------------------------------------------------------------ voices --- */
typedef struct {
    uint8_t on;                          /* 0 off, 1 held, 2 letting go */
    uint8_t note, rev, wide, loop, whole, st_left, perch;
    const uint8_t *base;
    int32_t pos, a, b, ls;               /* plays [a, b); the loop is [ls, b) */
    uint32_t frac, inc, inc_now, fade;
    float env, gain;
    float dr, dr_to;                     /* pitch drift, semitones */
    int32_t st_at, st_len;               /* a stutter: back to st_at after st_len samples, st_left times */
    uint32_t serial;
} voice_t;
static voice_t voice[PR_NVOICE];
static uint32_t serial;

/* the built-in voice: a sawtooth that swoops down onto its note, made rough, through two formants */
typedef struct {
    uint8_t on;                          /* 0, 1 held, 2 dying away */
    uint8_t note;
    float ph, f, k, am, env, gain, lo1, bd1, lo2, bd2;
    uint32_t left;                       /* a squawk of its own: samples until it dies away (0: while held) */
} squawk_t;
static squawk_t sq[2];                   /* 0: the keys on an empty perch; 1: the cheek's */

static void squawk_on(squawk_t *s, int32_t note, float gain, uint32_t len)
{
    s->f = 440.0f * fm_exp2f((float)(note - 69) * (1.0f / 12.0f)) * (1.0f / FS);
    s->k = 0.6f;
    s->gain = gain;
    s->note = (uint8_t)note;
    s->left = len;
    if (!s->on)
        s->ph = s->am = s->lo1 = s->bd1 = s->lo2 = s->bd2 = s->env = 0.0f;
    s->on = 1;
}

static void squawk_run(squawk_t *s, float *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        float saw, x, hi, am;
        if (s->on == 1) {
            s->env += (1.0f - s->env) * 0.01f;
            if (s->left && --s->left == 0)
                s->on = 2;
        } else {
            s->env *= 0.9993f;
            if (s->env < 0.001f) {
                s->on = 0;
                return;
            }
        }
        s->k *= 0.99925f;
        s->ph += s->f * (1.0f + s->k);
        if (s->ph >= 1.0f)
            s->ph -= 1.0f;
        s->am += 68.0f / FS;
        if (s->am >= 1.0f)
            s->am -= 1.0f;
        saw = 2.0f * s->ph - 1.0f;
        am = 0.55f + 0.9f * fm_fabsf(s->am - 0.5f);
        x = saw * am + (rndf() - 0.5f) * 0.25f;
        s->lo1 += 0.1636f * s->bd1;      /* 1150 Hz */
        hi = x - s->lo1 - 0.18f * s->bd1;
        s->bd1 += 0.1636f * hi;
        s->lo2 += 0.410f * s->bd2;       /* 2900 Hz */
        hi = x - s->lo2 - 0.22f * s->bd2;
        s->bd2 += 0.410f * hi;
        out[i] += (s->bd1 * 0.17f + s->bd2 * 0.10f + x * 0.06f) * s->env * s->gain;
    }
}

static int32_t white_of(int32_t note, int *black)   /* the white key's number counted from F3; black: the one above it */
{
    static const int8_t W[12] = {0, 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6};
    static const int8_t B[12] = {0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0};
    int32_t d = note - 53, o = d >= 0 ? d / 12 : -((11 - d) / 12), w = d - o * 12;
    *black = B[w];
    return o * 7 + W[w];
}

static void voice_off(int32_t note)
{
    uint32_t i;
    for (i = 0; i < PR_NVOICE; i++)
        if (voice[i].on == 1 && voice[i].note == note && (!voice[i].whole || voice[i].loop))
            voice[i].on = 2;
    if (sq[0].on == 1 && sq[0].note == note)
        sq[0].on = 2;
    if (guest)
        guest->off(note);
}

static void voice_on(int32_t note, uint32_t vel)
{
    const pr_perch_t *p = &pr_set.p[pr_set.perch % PR_NPERCH];
    float c = (float)pr_set.cheek * 0.01f, g = 0.25f + 0.75f * (float)vel * (1.0f / 127.0f), semis;
    voice_t *v = 0;
    uint32_t i, a, b;
    if (hold)
        return;
    if (c > 0.6f && rndf() < (c - 0.6f) * 2.5f)                 /* the cheek: a squawk of its own over the note */
        squawk_on(&sq[1], 67 + (int32_t)(rnd() % 12u), 0.5f + 1.2f * (c - 0.6f), 4000u + rnd() % 6000u);
    if (!p->len || p->tail <= p->head + 1u || p->tail > p->len) {   /* an empty perch: its own voice */
        if (guest)                           /* a visitor: its voice, not the parrot's */
            guest->on(note, vel);
        else
            squawk_on(&sq[0], note, g, 0);
        return;
    }
    for (i = 0; i < PR_NVOICE; i++)          /* the same note again takes over its voice's place in the queue */
        if (voice[i].on == 1 && voice[i].note == note)
            voice[i].on = 2;
    for (i = 0; i < PR_NVOICE; i++) {
        if (!voice[i].on) {
            v = &voice[i];
            break;
        }
        if (!v || voice[i].serial < v->serial)
            v = &voice[i];
    }
    a = p->head;
    b = p->tail;
    semis = (float)(note - PR_ROOT);
    if (p->flags & PF_PECK) {
        int black;
        int32_t n = (int32_t)pr_seed_count(p), k = white_of(note, &black) % n;
        if (k < 0)
            k += n;
        a = pr_seed_at(p, (uint32_t)k);
        b = k + 1 < n ? pr_seed_at(p, (uint32_t)k + 1u) : p->tail;
        semis = black ? 12.0f : 0.0f;
        if (b <= a + 1u)
            return;
    }
    v->on = 0;
    v->note = (uint8_t)note;
    v->perch = pr_set.perch;
    v->base = pr_arena + p->off;
    v->wide = PR_AGE[p->age].bytes == 2;
    v->rev = (p->flags & PF_UPSIDE) != 0;
    v->loop = (p->flags & PF_SWING) && !(p->flags & PF_PECK);
    v->whole = (p->flags & PF_WHOLE) != 0;
    v->a = (int32_t)a;
    v->b = (int32_t)b;
    v->ls = (int32_t)(p->swing < a ? a : p->swing >= b ? b - 1u : p->swing);
    v->pos = v->rev ? (int32_t)b - 1 : (int32_t)a;
    v->frac = 0;
    semis += (rndf() - 0.5f) * c * c;                            /* the cheek: each note a little off */
    v->inc = (uint32_t)(65536.0f * fm_exp2f(semis * (1.0f / 12.0f)) / (float)PR_AGE[p->age].div);
    if (v->inc < 16u)
        v->inc = 16u;
    v->inc_now = v->inc;
    v->fade = (v->inc >> 10) + 2u;                               /* the last 64 frames fall to nothing */
    v->env = 0.0f;
    v->gain = g;
    v->dr = v->dr_to = 0.0f;
    v->st_left = 0;
    v->serial = ++serial;
    v->on = 1;
}

static void voice_run(voice_t *v, float *out, uint32_t n)
{
    const int16_t *s16 = (const int16_t *)(const void *)v->base;
    const int8_t *s8 = (const int8_t *)v->base;
    const float scale = v->wide ? 1.0f / 32768.0f : 1.0f / 128.0f;
    const int32_t dir = v->rev ? -1 : 1;
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t i1 = v->pos + dir, left, x0, x1;
        uint32_t f;
        float x;
        if (v->on == 1)
            v->env += (1.0f - v->env) * 0.1f;
        else if ((v->env -= 1.0f / 350.0f) <= 0.0f) {
            v->on = 0;
            return;
        }
        if (i1 >= v->b)
            i1 = v->loop ? v->ls : v->pos;
        else if (i1 < (v->loop ? v->ls : v->a))
            i1 = v->loop ? v->b - 1 : v->pos;
        if (v->wide) {
            x0 = s16[v->pos];
            x1 = s16[i1];
        } else {
            x0 = s8[v->pos];
            x1 = s8[i1];
        }
        x = ((float)x0 + (float)(x1 - x0) * (float)v->frac * (1.0f / 65536.0f)) * scale;
        left = v->rev ? v->pos - v->a + 1 : v->b - v->pos;
        if (!v->loop && (uint32_t)left < v->fade)
            x *= (float)left / (float)v->fade;
        out[i] += x * v->env * v->gain;
        f = v->frac + v->inc_now;
        v->frac = f & 0xFFFFu;
        v->pos += dir * (int32_t)(f >> 16);
        if (v->st_left) {                                        /* a stutter: the same bit again */
            int32_t gone = (v->pos - v->st_at) * dir;
            if (gone >= v->st_len) {
                v->pos = v->st_at;
                v->st_left--;
            }
        }
        if (!v->rev && v->pos >= v->b) {
            if (!v->loop) {
                v->on = 0;
                return;
            }
            v->pos = v->ls + (v->pos - v->b) % (v->b - v->ls);
            v->st_left = 0;
        } else if (v->rev && v->pos < (v->loop ? v->ls : v->a)) {
            if (!v->loop) {
                v->on = 0;
                return;
            }
            v->pos = v->b - 1 - (v->ls - v->pos - 1) % (v->b - v->ls);
            v->st_left = 0;
        }
    }
}

/* once a block: the cheek's drift and stutters */
static void voices_block(float c)
{
    uint32_t i;
    for (i = 0; i < PR_NVOICE; i++) {
        voice_t *v = &voice[i];
        if (!v->on)
            continue;
        if (c > 0.0f) {
            if ((rnd() & 31u) == 0u)
                v->dr_to = (rndf() - 0.5f) * 3.0f * c * c;       /* up to a semitone and a half either way */
            v->dr += (v->dr_to - v->dr) * 0.06f;
            v->inc_now = (uint32_t)((float)v->inc * fm_exp2f(v->dr * (1.0f / 12.0f)));
            if (c > 0.4f && !v->st_left && rndf() < 0.012f * (c - 0.4f) * (1.0f / 0.6f)) {
                v->st_at = v->pos;
                v->st_len = (int32_t)(((float)v->inc * (1.0f / 65536.0f)) * FS * (0.03f + 0.09f * rndf())) + 2;
                v->st_left = (uint8_t)(2u + rnd() % 4u);
            }
        } else {
            v->inc_now = v->inc;
            v->st_left = 0;
        }
    }
}

/* ----------------------------------------------------------------- routine --- */
static struct {
    float to_tick;                       /* frames until the next step (its own clock) */
    uint32_t count;                      /* steps since it started */
    uint8_t clk;                         /* MIDI clocks since the last step */
    uint8_t skip[PR_STEPS];              /* notes just learnt a little early: not played again at their step */
    struct {
        uint8_t note, left;
    } gate[8];
    struct {
        uint8_t note, step, slot, on;
        float at;
    } open[8];                           /* notes being learnt, until they are let go */
    uint32_t ext_idle, ext_last, ext_n;
} rt;
static uint32_t frames;                 /* frames rendered since the start */
static volatile uint8_t rt_run_req = 0xFF, rt_learn_req = 0xFF, rt_forget_req;

static float step_frames(void)
{
    uint32_t bpm = pr_set.bpm < 40u ? 40u : pr_set.bpm > 240u ? 240u : pr_set.bpm;
    return FS * 15.0f / (float)bpm;
}

static void rt_stop(void)
{
    uint32_t i;
    for (i = 0; i < 8u; i++) {
        if (rt.gate[i].left)
            voice_off(rt.gate[i].note);
        rt.gate[i].left = 0;
        rt.open[i].on = 0;
    }
    pr_st.running = 0;
    pr_st.step = -1;
}

static void rt_start(void)
{
    rt_stop();
    pr_st.running = 1;
    rt.to_tick = 0.0f;
    rt.count = 0;
    rt.clk = 5;
    zero(rt.skip, sizeof rt.skip);
}

static void rt_tick(void)
{
    uint32_t i, s;
    pr_st.step = (int8_t)((pr_st.step + 1) % (int32_t)PR_STEPS);
    s = (uint32_t)pr_st.step;
    rt.count++;
    for (i = 0; i < 8u; i++)
        if (rt.gate[i].left && --rt.gate[i].left == 0)
            voice_off(rt.gate[i].note);
    for (i = 0; i < PR_POLY; i++) {
        pr_ev_t e = pr_set.rt[s][i];
        uint32_t g;
        if (!e.note || (rt.skip[s] >> i & 1u))
            continue;
        voice_on(e.note, e.vel);
        for (g = 0; g < 7u && rt.gate[g].left; g++)
            ;
        if (rt.gate[g].left)
            voice_off(rt.gate[g].note);
        rt.gate[g].note = e.note;
        rt.gate[g].left = e.gate ? e.gate : 1u;
    }
    rt.skip[s] = 0;
}

static float rt_frac(void)               /* how far through the step, 0 .. 1 */
{
    float f = pr_st.ext ? (float)rt.clk * (1.0f / 6.0f) : 1.0f - rt.to_tick / step_frames();
    return f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
}

static void rt_learn_on(int32_t note, uint32_t vel)
{
    float f;
    uint32_t s, i, slot = 0, late;
    if (!pr_st.running) {                /* the first note starts it */
        rt_start();
        if (!pr_st.ext) {
            rt_tick();
            rt.to_tick = step_frames();
        }
    }
    if (pr_st.step < 0)
        return;
    f = rt_frac();
    late = f >= 0.5f;
    s = ((uint32_t)pr_st.step + late) % PR_STEPS;
    for (i = 0; i < PR_POLY; i++)
        if (!pr_set.rt[s][i].note || pr_set.rt[s][i].note == note) {
            slot = i;
            break;
        }
    pr_set.rt[s][slot].note = (uint8_t)note;
    pr_set.rt[s][slot].vel = (uint8_t)vel;
    pr_set.rt[s][slot].gate = 1;
    if (late)
        rt.skip[s] |= (uint8_t)(1u << slot);
    for (i = 0; i < 7u && rt.open[i].on; i++)
        ;
    rt.open[i].on = 1;
    rt.open[i].note = (uint8_t)note;
    rt.open[i].step = (uint8_t)s;
    rt.open[i].slot = (uint8_t)slot;
    rt.open[i].at = (float)rt.count + (late ? 1.0f : 0.0f);
}

static void rt_learn_off(int32_t note)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        if (rt.open[i].on && rt.open[i].note == note) {
            int32_t g = (int32_t)((float)rt.count + rt_frac() - rt.open[i].at + 0.5f);
            pr_ev_t *e = &pr_set.rt[rt.open[i].step][rt.open[i].slot];
            if (e->note == note)
                e->gate = (uint8_t)(g < 1 ? 1 : g > (int32_t)PR_STEPS ? (int32_t)PR_STEPS : g);
            rt.open[i].on = 0;
        }
}

/* a note from a player (the keys, MIDI), not from the routine */
static void played(int32_t note, uint32_t vel)
{
    if (note < 1 || note > 127)
        return;
    if (vel) {
        voice_on(note, vel);
        if (pr_st.learning)
            rt_learn_on(note, vel);
    } else {
        voice_off(note);
        if (pr_st.learning)
            rt_learn_off(note);
    }
}

void pr_routine_run(int on) { rt_run_req = (uint8_t)(on != 0); }
void pr_routine_learn(int on) { rt_learn_req = (uint8_t)(on != 0); }
void pr_routine_forget(void) { rt_forget_req = 1; }

/* ------------------------------------------------------------ notes, MIDI --- */
#define NQ 32u
static volatile uint16_t nq[NQ];
static volatile uint32_t nq_w, nq_r;

void pr_note(int32_t note, uint32_t vel)
{
    if (nq_w - nq_r >= NQ)
        return;
    nq[nq_w % NQ] = (uint16_t)((uint32_t)(note & 127) << 8 | (vel & 127u));
    nq_w++;
}

static void events_in(void)
{
    uint32_t pkt;
    int port;
    if (rt_forget_req) {
        rt_forget_req = 0;
        rt_stop();
        zero(pr_set.rt, sizeof pr_set.rt);
    }
    if (rt_learn_req != 0xFFu) {
        pr_st.learning = rt_learn_req;
        rt_learn_req = 0xFF;
    }
    if (rt_run_req != 0xFFu) {
        if (rt_run_req)
            rt_start();
        else
            rt_stop();
        rt_run_req = 0xFF;
    }
    while (nq_r != nq_w) {
        uint32_t e = nq[nq_r % NQ];
        nq_r++;
        played((int32_t)(e >> 8), e & 127u);
    }
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        if (st == 0xF8u) {               /* clock: the flock sets the wingbeat */
            if (pr_st.ext && ++rt.ext_n >= 24u) {                /* a beat's worth: how fast the flock goes */
                uint32_t dt = frames - rt.ext_last;
                if (rt.ext_last && dt > 4000u)
                    pr_st.ext_bpm = (uint16_t)((60.0f * FS / (float)dt + (float)pr_st.ext_bpm) *
                                               (pr_st.ext_bpm ? 0.5f : 1.0f) + 0.5f);
                rt.ext_last = frames;
                rt.ext_n = 0;
            }
            pr_st.ext = 1;
            rt.ext_idle = 0;
            if (pr_st.running && ++rt.clk >= 6u) {
                rt.clk = 0;
                rt_tick();
            }
        } else if (st == 0xFAu) {        /* Start: in step with the clocks that follow */
            rt_start();
            pr_st.ext = 1;
            rt.ext_idle = 0;
        } else if (st == 0xFBu) {
            pr_st.running = 1;
        } else if (st == 0xFCu) {
            rt_stop();
        } else if ((st & 0xF0u) == 0x90u && d2) {
            played((int32_t)d1, d2);
        } else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u) {
            played((int32_t)d1, 0);
        } else if ((st & 0xF0u) == 0xB0u && d1 == 1u) {          /* the mod wheel is the cheek */
            pr_set.cheek = (uint8_t)(d2 * 100u / 127u);
        } else if ((st & 0xF0u) == 0xB0u && d1 >= 120u) {
            pr_panic();
        }
    }
}

/* ------------------------------------------------------------------- teach --- */
typedef struct {
    float b0, b1, b2, a1, a2, z1, z2;
} biquad_t;
static struct {
    volatile uint8_t stop_req;
    uint8_t ear, age, perch, div, bytes, phase;
    uint32_t off, quiet, last_loud;
    biquad_t lp[2];
    int16_t pre[PR_PREROLL];
    uint32_t pre_n;
} te;

static void lowpass(biquad_t *q, float fc, float Q)
{
    float k = fm_tanf(FM_PI * fc / FS), n = 1.0f / (1.0f + k / Q + k * k);
    q->b0 = k * k * n;
    q->b1 = 2.0f * q->b0;
    q->b2 = q->b0;
    q->a1 = 2.0f * (k * k - 1.0f) * n;
    q->a2 = (1.0f - k / Q + k * k) * n;
    q->z1 = q->z2 = 0.0f;
}
static inline float biquad(biquad_t *q, float x)
{
    float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static inline void te_store(uint32_t i, int32_t s16)
{
    if (te.bytes == 2)
        ((int16_t *)(void *)(pr_arena + te.off))[i] = (int16_t)s16;
    else
        ((int8_t *)(pr_arena + te.off))[i] = (int8_t)(s16 >> 8);
}

static void teach_run(const float *x, uint32_t n)
{
    uint32_t i, rate = pr_rate(te.age);
    float pk = pr_st.in_level * 0.97f;
    for (i = 0; i < n; i++) {
        float a = fm_fabsf(x[i]);
        if (a > pk)
            pk = a;
    }
    pr_st.in_level = pk;
    if (te.stop_req) {
        te.stop_req = 0;
        if (pr_st.teach == PR_ARMED)
            pr_st.teach = PR_IDLE;
        else if (pr_st.teach == PR_REC)
            pr_st.teach = PR_DONE;
    }
    if (pr_st.teach != PR_ARMED && pr_st.teach != PR_REC)
        return;
    for (i = 0; i < n; i++) {
        float y = x[i];
        int32_t s;
        int loud = fm_fabsf(y) > THRESH;
        if (te.div > 1)
            y = biquad(&te.lp[1], biquad(&te.lp[0], y));
        if (loud && pr_st.teach == PR_REC)
            te.last_loud = pr_st.teach_n;
        if (++te.phase < te.div && !(loud && pr_st.teach == PR_ARMED))   /* (the sound arrived: take this very frame) */
            continue;
        te.phase = 0;
        s = (int32_t)(y * 32767.0f);
        s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
        if (pr_st.teach == PR_ARMED) {
            if (!loud) {
                te.pre[te.pre_n++ % PR_PREROLL] = (int16_t)s;
                continue;
            }
            {   /* sound: what was just before it goes in first */
                uint32_t k, cnt = te.pre_n < PR_PREROLL ? te.pre_n : PR_PREROLL, m = 0;
                if (cnt + 2u > pr_st.teach_max)
                    cnt = 0;
                for (k = te.pre_n - cnt; k != te.pre_n; k++)
                    te_store(m++, te.pre[k % PR_PREROLL]);
                pr_st.teach_n = m;
                te.last_loud = m;
                pr_st.teach = PR_REC;
            }
        }
        te_store(pr_st.teach_n, s);
        if (++pr_st.teach_n >= pr_st.teach_max) {                /* no more room: what it has, less any quiet end */
            if (pr_st.teach_n > te.last_loud + (uint32_t)(KEEP_S * (float)rate))
                pr_st.teach_n = te.last_loud + (uint32_t)(KEEP_S * (float)rate);
            pr_st.teach = PR_DONE;
            return;
        }
        if (pr_st.teach_n - te.last_loud > (uint32_t)(QUIET_S * (float)rate)) {   /* it went quiet: enough */
            pr_st.teach_n = te.last_loud + (uint32_t)(KEEP_S * (float)rate);
            pr_st.teach = PR_DONE;
            return;
        }
    }
}

int pr_teach(uint32_t perch, uint32_t ear, uint32_t age)
{
    float fc;
    if (pr_st.teach != PR_IDLE || perch >= PR_NPERCH || age >= PR_NAGE)
        return -1;
    if (pr_set.p[perch].len)
        pr_forget(perch);
    if (pr_room_samples(age) < pr_rate(age) / 4u)                /* less than a quarter of a second left */
        return -1;
    te.ear = (uint8_t)ear;
    te.age = (uint8_t)age;
    te.perch = (uint8_t)perch;
    te.div = PR_AGE[age].div;
    te.bytes = PR_AGE[age].bytes;
    te.off = pr_bytes_used();
    te.phase = 0;
    te.pre_n = 0;
    te.stop_req = 0;
    fc = 0.42f * FS / (float)te.div;                             /* a fourth-order low-pass under the new rate's half */
    lowpass(&te.lp[0], fc, 0.5412f);
    lowpass(&te.lp[1], fc, 1.3066f);
    pr_st.teach_perch = (uint8_t)perch;
    pr_st.teach_n = 0;
    pr_st.teach_max = pr_room_samples(age);
    pr_st.teach = PR_ARMED;
    return 0;
}

void pr_teach_stop(void) { te.stop_req = 1; }

int pr_teach_poll(void)
{
    pr_perch_t np;
    uint32_t src, f;
    if (pr_st.teach != PR_DONE)
        return 0;
    src = pr_set.p[pr_set.perch % PR_NPERCH].len ? pr_set.p[pr_set.perch % PR_NPERCH].gen : 0u;
    zero(&np, sizeof np);
    if (pr_st.teach_n >= 16u) {
        np.off = te.off;
        np.len = pr_st.teach_n;
        np.age = te.age;
        np.tail = np.len;
        np.seeds = PR_SEEDS_EAR;
        np.gen = (uint8_t)(te.ear == PR_EAR_MIRROR ? (src < 99u ? src + 1u : 99u) : 1u);
        find_onsets(&np);
    }
    f = plat_lock();                     /* the interrupt never sees half a perch */
    pr_set.p[te.perch] = np;
    pr_st.teach = PR_IDLE;
    plat_unlock(f);
    return np.len != 0;
}

void pr_hold(int on)
{
    hold = (uint8_t)(on != 0);
    if (on)
        pr_panic();
}

void pr_forget(uint32_t perch)
{
    pr_perch_t *p = &pr_set.p[perch % PR_NPERCH];
    uint32_t i, bytes = (p->len * PR_AGE[p->age].bytes + 1u) & ~1u, end = pr_bytes_used(), was = hold;
    if (!p->len)
        return;
    pr_hold(1);                          /* (the interrupt cannot be part-way through a block here: one core) */
    copy_down(pr_arena + p->off, pr_arena + p->off + bytes, end - (p->off + bytes));
    for (i = 0; i < PR_NPERCH; i++)
        if (pr_set.p[i].len && pr_set.p[i].off > p->off)
            pr_set.p[i].off -= bytes;
    zero(p, sizeof *p);
    pr_hold((int)was);
}

uint32_t pr_sum(const uint8_t *p, uint32_t n)   /* Fletcher's, 16 bits each */
{
    uint32_t a = 1, b = 0, i;
    for (i = 0; i < n; i++) {
        a += p[i];
        b += a;
        if ((i & 0xFFFu) == 0xFFFu) {
            a %= 65521u;
            b %= 65521u;
        }
    }
    return (b % 65521u) << 16 | a % 65521u;
}

/* ------------------------------------------------------------------ render --- */
static float gain_now, cover_now = 1.0f, crush_held, crush_ph;

static void mix_run(float *bus, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < PR_NVOICE; i++)
        if (voice[i].on)
            voice_run(&voice[i], bus, n);
    if (sq[0].on)
        squawk_run(&sq[0], bus, n);
    if (sq[1].on)
        squawk_run(&sq[1], bus, n);
    if (guest && guest->awake())
        guest->run(bus, n);
}

void pr_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float bus[256], ear[256];
    const int32_t *in = plat_usb_audio_in();
    float c = (float)pr_set.cheek * 0.01f, gain = (float)master_q12 * (1.0f / 4096.0f), pk, cover;
    uint32_t i, done = 0, nv = 0;
    int32_t pos = -1;
    if (n > 256u)
        n = 256u;
    for (i = 0; i < n; i++)
        bus[i] = 0.0f;
    if (hold) {
        for (i = 0; i < 2u * n; i++)
            lr[i] = 0;
        pr_st.voices = 0;
        pr_st.out_level = 0.0f;
        return;
    }
    frames += n;
    events_in();
    if (pr_st.ext && (rt.ext_idle += n) > 22050u) {              /* the clock went away: its own wingbeat again */
        pr_st.ext = 0;
        pr_st.ext_bpm = 0;
        rt.ext_last = rt.ext_n = 0;
        rt.to_tick = 0.0f;
    }
    voices_block(c);
    while (done < n) {                   /* the block in pieces, cut where a step of the routine falls */
        uint32_t seg = n - done;
        if (pr_st.running && !pr_st.ext) {
            if (rt.to_tick <= 0.0f) {
                rt_tick();
                rt.to_tick += step_frames();
            }
            if ((float)seg > rt.to_tick)
                seg = (uint32_t)rt.to_tick + 1u;
            rt.to_tick -= (float)seg;
        }
        mix_run(bus + done, seg);
        done += seg;
    }
    if (c > 0.25f) {                     /* the cheek: dropped bits, then dropped frames */
        float q = fm_exp2f(15.0f - 12.0f * (c - 0.25f) * (1.0f / 0.75f)), iq = 1.0f / q;
        float per = c > 0.5f ? 1.0f + 22.0f * (c - 0.5f) : 1.0f;
        for (i = 0; i < n; i++) {
            float s = fm_floorf(bus[i] * q + 0.5f) * iq;
            if ((crush_ph += 1.0f) >= per) {
                crush_ph -= per;
                crush_held = s;
            }
            bus[i] = crush_held;
        }
    }
    pk = pr_st.out_level * 0.97f;
    for (i = 0; i < n; i++) {
        float s = bus[i];
        s = s > 1.0f ? 1.0f : s < -1.0f ? -1.0f : s;
        bus[i] = s;
        if (s > pk)
            pk = s;
        else if (-s > pk)
            pk = -s;
    }
    pr_st.out_level = pk;
    /* the ear: the window (the computer's audio) or the mirror (what the parrot just said, cage cover or not) */
    if (pr_st.teach == PR_ARMED || pr_st.teach == PR_REC ? te.ear == PR_EAR_WINDOW : pr_set.ear == PR_EAR_WINDOW) {
        for (i = 0; i < n; i++)
            ear[i] = in ? (float)(in[2u * i] / 2 + in[2u * i + 1u] / 2) * (1.0f / 8388608.0f) : 0.0f;
        teach_run(ear, n);
    } else {
        teach_run(bus, n);
    }
    if (in) {
        uint32_t any = 0;
        for (i = 0; i < 2u * n; i += 16u)
            any |= (uint32_t)in[i];
        pr_st.usb = any != 0u;
    } else {
        pr_st.usb = 0;
    }
    cover = pr_set.cover ? 0.0f : 1.0f;
    for (i = 0; i < n; i++) {
        float s;
        gain_now += (gain - gain_now) * 0.004f;
        cover_now += (cover - cover_now) * 0.004f;
        s = bus[i] * cover_now * gain_now * 8300000.0f;
        lr[2u * i] = (int32_t)s + (in ? (int32_t)((float)in[2u * i] * gain_now) : 0);
        lr[2u * i + 1u] = (int32_t)s + (in ? (int32_t)((float)in[2u * i + 1u] * gain_now) : 0);
    }
    for (i = 0; i < PR_NVOICE; i++)
        if (voice[i].on) {
            nv++;
            if (pos < 0 || voice[i].serial == serial) {
                pos = voice[i].pos;
                pr_st.play_perch = voice[i].perch;
            }
        }
    pr_st.voices = (uint8_t)nv;
    pr_st.squawking = (uint8_t)(sq[0].on | sq[1].on | (guest && guest->awake() ? 1 : 0));
    pr_st.play_pos = pos;
}

void pr_panic(void)
{
    uint32_t i;
    for (i = 0; i < PR_NVOICE; i++)
        voice[i].on = 0;
    sq[0].on = sq[1].on = 0;
    for (i = 0; i < 8u; i++)
        rt.gate[i].left = 0;
    if (guest)
        guest->panic();
}

void pr_guest_defaults(void)
{
    uint32_t g, k;
    pr_set.guest = PR_GUEST_NONE;
    zero(pr_set.gv, sizeof pr_set.gv);
    for (g = 1; g < PR_NGUEST; g++) {
        pr_set.gv[g][GV_KIND] = PR_GUEST[g]->def_kind;
        pr_set.gv[g][GV_SWITCH] = PR_GUEST[g]->def_sw;
        for (k = 0; k < PR_GUEST_KNOBS; k++)
            pr_set.gv[g][GV_K1 + k] = PR_GUEST[g]->knob[k].def;
    }
}

void pr_guest_apply(void)
{
    const pr_guest_t *g = PR_GUEST[pr_set.guest % PR_NGUEST];
    uint32_t f;
    if (g)
        g->set(pr_set.gv[pr_set.guest]);
    if (g == guest)
        return;
    f = plat_lock();                     /* the interrupt never has one visitor's note in another's hands */
    if (guest)
        guest->panic();
    guest = g;
    plat_unlock(f);
}

void pr_init(void)
{
    uint32_t g;
    for (g = 1; g < PR_NGUEST; g++)
        PR_GUEST[g]->init();
    guest = 0;
    zero(voice, sizeof voice);
    zero(&rt, sizeof rt);
    zero(&pr_st, sizeof pr_st);
    pr_st.step = -1;
    pr_st.play_pos = -1;
    hold = 0;
    rng = 0x2F6E2B1u;
}
