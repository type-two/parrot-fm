/* SPDX-License-Identifier: MPL-2.0 */
/* The dog that visits the parrot (guest.h): lib/dogvoice's voice, played as apps/dog plays it from the keys. One
 * voice; the last key wins. A key pressed while another is held is howled to; a hard press is a bark. Its own -O2
 * unit. */
#include "guest.h"
#include "dog_voice.h"

#define BARK_VEL 112u                    /* a key or a MIDI note at least this hard is a bark */

static const char *const KIND[NBREED] = {"TERRIER", "COLLIE", "HOUND", "MASTIFF"};
static uint8_t held[8], nheld, wake;

static void dog_init(void)
{
    dv_init();
    nheld = 0;
    wake = 0;
}

static void dog_set(const uint8_t *v)
{
    /* the dog as apps/dog starts it; the parrot's panel reaches its breed, growl, whine, howl and panting */
    dv_params_t p = {BREED_HOUND, 8, 5, 4, 0, 7, 10, 12, 9, 0, 0, 0};
    p.breed = (uint8_t)(v[GV_KIND] % NBREED);
    p.growl = v[GV_K1] > DV_MAX ? DV_MAX : v[GV_K1];
    p.whine = v[GV_K2] > DV_MAX ? DV_MAX : v[GV_K2];
    p.lead = v[GV_K3] > DV_MAX ? DV_MAX : v[GV_K3];
    p.pant = v[GV_SWITCH] ? 10 : 0;
    dv_set(&p);
}

static void dog_on(int32_t note, uint32_t vel)
{
    uint32_t i, j;
    for (i = j = 0; i < nheld; i++)
        if (held[i] != note)
            held[j++] = held[i];
    nheld = (uint8_t)j;
    if (nheld == 8u) {
        for (i = 1; i < 8u; i++)
            held[i - 1u] = held[i];
        nheld = 7;
    }
    held[nheld++] = (uint8_t)note;
    dv_note_on((int)note, vel >= BARK_VEL, nheld > 1u);
    wake = 1;
}

static void dog_off(int32_t note)
{
    uint32_t i, j, top = nheld && held[nheld - 1u] == note;
    for (i = j = 0; i < nheld; i++)
        if (held[i] != note)
            held[j++] = held[i];
    if (j == nheld)
        return;
    nheld = (uint8_t)j;
    if (!nheld)
        dv_note_off();
    else if (top)
        dv_note_on(held[nheld - 1u], 0, 1);          /* back to the key still held: howled to */
}

static int dog_awake(void)
{
    const dv_meter_t *m = dv_meter();
    return wake || m->gate || m->level > 0.0f || m->pant > 0.0005f;
}

static void dog_run(float *out, uint32_t n)
{
    static float buf[256];
    uint32_t i;
    if (n > 256u)
        n = 256u;
    dv_render(buf, n);
    wake = 0;
    for (i = 0; i < n; i++)
        out[i] += buf[i];
}

static void dog_panic(void)
{
    nheld = 0;
    dv_panic();
}

static void dog_look(pr_guest_look_t *l)
{
    const dv_meter_t *m = dv_meter();
    l->mouth = m->mouth;
    l->level = m->level;
    l->bark = m->bark;
    l->howl = m->howl;
    l->wag = m->wag;
    l->breath = m->pant;
}

const pr_guest_t pr_guest_dog = {
    "DOG", NBREED, KIND,
    {{"GROWL", DV_MAX, 0}, {"WHINE", DV_MAX, 0}, {"HOWL", DV_MAX, 8}},
    "PANTING", "NO", "YES", BREED_HOUND, 0,
    dog_init, dog_set, dog_on, dog_off, dog_run, dog_awake, dog_panic, dog_look,
};
