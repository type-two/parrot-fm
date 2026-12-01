/* SPDX-License-Identifier: MPL-2.0 */
/* PARROT's engine (parrot.c, its own -O2 unit): the memory the phrases live in, teaching (recording from the
 * computer's USB audio or from the parrot's own output), the voices that repeat a phrase across the keys, the
 * "cheek" that makes it repeat wrongly, the built-in squawk, and the routine (a 32-step pattern).
 *
 * Words: a PERCH is a slot holding one phrase; the AGE a phrase was taught at is its sample rate and bit depth;
 * HEAD / TAIL / SWING are its start, end and loop point; SEEDS are its slices; the WINDOW is USB audio in and
 * the MIRROR is the parrot's own output. docs/MANUAL.md has the whole list.
 *
 * Who runs what: pr_render (and everything it calls) runs in the audio interrupt. The pr_* calls below it run in
 * the main loop; they talk to the interrupt through a small queue (notes) and single flags (teach, hold). */
#pragma once
#include <stdint.h>
#include "guest.h"

#define PR_NPERCH 4u
#define PR_SECTOR 4096u
#define PR_SECTORS 68u
#define PR_ARENA (PR_SECTORS * PR_SECTOR)   /* 278,528 bytes of phrase memory, shared by the perches */
#define PR_NAGE 5u
#define PR_NVOICE 8u
#define PR_NSEED 16u
#define PR_STEPS 32u                     /* the routine: two bars of sixteenths */
#define PR_POLY 4u                       /* notes a step can hold */
#define PR_ROOT 60                       /* the key that repeats a phrase as it was heard: C4 */
#define PR_PREROLL 64u                   /* samples kept from just before the sound arrived */

/* what an age stores: every DIV-th frame of 44.1 kHz, in 16 or 8 bits */
typedef struct {
    const char *name;
    uint8_t div, bytes;
} pr_age_t;
extern const pr_age_t PR_AGE[PR_NAGE];

enum { PF_SWING = 1, PF_UPSIDE = 2, PF_WHOLE = 4, PF_PECK = 8 };
enum { PR_SEEDS_4, PR_SEEDS_8, PR_SEEDS_16, PR_SEEDS_EAR, PR_NSEEDS };

typedef struct {
    uint32_t off;                        /* bytes into the arena (even) */
    uint32_t len;                        /* samples; 0: the perch is empty */
    uint32_t head, tail, swing;          /* samples: plays [head, tail), the swing loops [swing, tail) */
    uint32_t onset[PR_NSEED];            /* where sounds begin, found when it was taught */
    uint8_t n_onset, age, gen, flags;    /* gen: 1 heard at the window, n + 1 learnt from a generation n */
    uint8_t seeds, rsv[3];
} pr_perch_t;

typedef struct {
    uint8_t note, vel, gate;             /* note 0: nothing; gate in steps */
} pr_ev_t;

/* everything that is kept (the store's settings object holds this whole; the perch table is also written beside
 * the phrases in flash, and that copy is the one loaded with them) */
#define PR_MAGIC 0x50524F54u             /* "PROT" */
typedef struct {
    uint32_t magic;
    int8_t octave;
    uint8_t perch, age, cheek;           /* cheek 0..100 */
    uint8_t ear, cover, rsv[2];          /* ear: 0 the window, 1 the mirror */
    uint16_t bpm, rsv2;
    pr_perch_t p[PR_NPERCH];
    pr_ev_t rt[PR_STEPS][PR_POLY];
    uint8_t guest;                       /* PR_GUEST_*: who is visiting */
    uint8_t rsv3[3];
    uint8_t gv[PR_NGUEST][PR_GUEST_VALS];   /* each visitor's kind, knobs and switch (guest.h GV_*) */
} pr_set_t;
extern pr_set_t pr_set;
extern uint8_t pr_arena[PR_ARENA];

enum { PR_IDLE, PR_ARMED, PR_REC, PR_DONE };
enum { PR_EAR_WINDOW, PR_EAR_MIRROR };

/* what the screen reads (written by the interrupt) */
typedef struct {
    volatile uint8_t teach;              /* PR_* */
    volatile uint8_t teach_perch;
    volatile uint32_t teach_n, teach_max;   /* samples taken, and the most there is room for */
    volatile float in_level;             /* what the ear hears now, 0..1 (peak, falling) */
    volatile float out_level;            /* what the parrot says now */
    volatile uint8_t voices;             /* voices sounding */
    volatile uint8_t squawking;          /* the built-in voice, or a visitor's */
    volatile int32_t play_pos;           /* the newest voice's place in its phrase, samples; -1 none */
    volatile uint8_t play_perch;
    volatile uint8_t running, learning, ext;   /* the routine; ext: following MIDI clock */
    volatile int8_t step;                /* -1 before the first */
    volatile uint16_t ext_bpm;
    volatile uint8_t usb;                /* the computer is sending audio (not silence) */
} pr_state_t;
extern pr_state_t pr_st;

void pr_init(void);
void pr_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void pr_panic(void);

/* main loop */
void pr_note(int32_t note, uint32_t vel);          /* vel 0: off. From the keys (the interrupt reads MIDI itself) */
uint32_t pr_bytes_used(void);
uint32_t pr_room_samples(uint32_t age);            /* how many samples of this age still fit */
uint32_t pr_rate(uint32_t age);                    /* its sample rate, Hz */
void pr_forget(uint32_t perch);                    /* empty a perch and close the gap it leaves */
int pr_teach(uint32_t perch, uint32_t ear, uint32_t age);   /* listen: 0 = listening; -1 no room */
void pr_teach_stop(void);                          /* stop listening (keeps what was heard, if anything) */
int pr_teach_poll(void);                           /* 1 once: a phrase was just learnt (the perch is filled in) */
uint32_t pr_seed_count(const pr_perch_t *p);
uint32_t pr_seed_at(const pr_perch_t *p, uint32_t i);   /* where seed i starts, samples */
int32_t pr_peek(const pr_perch_t *p, uint32_t i);  /* sample i as 16 bits (for the picture) */
void pr_routine_run(int on);
void pr_routine_learn(int on);
void pr_routine_forget(void);
void pr_guest_defaults(void);                       /* every visitor as it first arrives */
void pr_guest_apply(void);                          /* main loop: pr_set.guest or its values changed */
void pr_hold(int on);                              /* 1: the interrupt leaves the memory alone and is silent */
uint32_t pr_sum(const uint8_t *p, uint32_t n);     /* a checksum for what is kept in flash */
