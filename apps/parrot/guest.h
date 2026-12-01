/* SPDX-License-Identifier: MPL-2.0 */
/* PARROT's visitors: another animal's voice that the keys play, in place of the parrot's own squawk, on a perch with
 * no phrase. Its sound joins the parrot's before the cheek, so it is heard like anything else and the mirror hears
 * it too: that is how the parrot learns from it.
 *
 * A visitor is one row of PR_GUEST (parrot.c) and one file (guest_dog.c). To add another (a cat): write
 * guest_cat.c with a pr_guest_t, add its row and an enum below, and draw it in app.c's visitor(). Nothing else
 * changes: the panel, what is kept and the checks go through this table. */
#pragma once
#include <stdint.h>

enum { PR_GUEST_NONE, PR_GUEST_DOG, PR_NGUEST };
#define PR_GUEST_KNOBS 3u
#define PR_GUEST_VALS 8u                 /* bytes kept for each visitor: its kind, three knobs, a switch, three spare */
enum { GV_KIND, GV_K1, GV_K2, GV_K3, GV_SWITCH };

typedef struct {                         /* what the drawn visitor shows (0 when it has nothing to say) */
    float mouth, level, bark, howl, wag, breath;
} pr_guest_look_t;

typedef struct {
    const char *name;                    /* "DOG" */
    uint8_t nkind;
    const char *const *kind;             /* its kinds, by name ("HOUND") */
    struct {
        const char *name;                /* a knob's word ("GROWL") */
        uint8_t max, def;
    } knob[PR_GUEST_KNOBS];
    const char *sw, *sw_off, *sw_on;     /* its switch ("PANTING", "NO", "YES") */
    uint8_t def_kind, def_sw;
    void (*init)(void);
    void (*set)(const uint8_t *v);       /* main loop: the PR_GUEST_VALS bytes changed */
    /* audio interrupt */
    void (*on)(int32_t note, uint32_t vel);
    void (*off)(int32_t note);
    void (*run)(float *out, uint32_t n); /* adds n mono samples */
    int (*awake)(void);                  /* it is making a sound, or about to */
    void (*panic)(void);
    void (*look)(pr_guest_look_t *l);    /* main loop */
} pr_guest_t;

extern const pr_guest_t *const PR_GUEST[PR_NGUEST];   /* [PR_GUEST_NONE] is 0 */
extern const pr_guest_t pr_guest_dog;
