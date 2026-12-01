# PARROT: a user guide

PARROT is a parrot that lives in your FM-1. It listens, remembers what it heard, and says it back when you press a
key: higher, lower, backwards, in pieces, and as rudely as you allow.

![The parrot with its beak open and two notes drifting up, a phrase drawn underneath with a red line through it](img/singing.png)
*The parrot repeating a phrase. The red line shows where in the phrase it is.*

## Contents

1. Connect it
2. What each control does
3. Teach it its first phrase
4. The screen at rest
5. Listening
6. Repeating: the keys
7. Head, tail and swing
8. Upside down, and its breath
9. Seeds: pecking a phrase apart
10. Cheek: wrong on purpose
11. The cage cover
12. The mirror: it learns from itself
13. The routine
14. Forgetting
15. The ages
16. A visitor: the dog
17. Crackers: what it remembers
18. MIDI in
19. For people who want the sampler words
20. What to know

---

## 1. Connect it

The FM-1 has **no microphone** and no socket for sound to come in. You cannot whistle at this parrot. It hears two
things only:

- **The window.** Plug the FM-1 into a computer with a USB cable. In the computer's sound settings, choose
  **FM-3000 Parrot** as the sound **output**. Now anything the computer plays goes to the FM-1: a song, a video, your
  own voice from a recording. You hear it from the FM-1's speaker or headphones, and so does the parrot.
- **The mirror.** The parrot's own voice. It will happily learn from itself. Chapter 12 is about that.

Without a computer the parrot still works: it has a squawk of its own, a mirror, and a dog that visits.

## 2. What each control does

The names are the ones printed on the FM-1. The middle column is the word the screen uses.

| On the FM-1 | The parrot calls it | What it does |
|---|---|---|
| The 27 keys | | Make the parrot speak |
| MASTER | | How loud the speaker and headphones are |
| REC | teach | Start listening. Press again to stop |
| SAVE | CRACKER | Make it remember everything after power-off |
| HOME, held a second | FORGOTTEN | Empty the perch you are on |
| GLO | CAGE COVER | Silence the parrot |
| FX | EAR | Listen at the WINDOW or in the MIRROR |
| SEL | KEYS | SING the whole phrase, or PECK its seeds |
| ENV | SEEDS | How the phrase is split: 4, 8, 16, or BY EAR |
| LFO | HANGING | UPRIGHT, or UPSIDE DOWN (backwards) |
| EDIT | SWING | Go round and round, on or off |
| ARP | BREATH | HELD (stops when you let go) or WHOLE |
| SEQ | ROUTINE | Learn a routine. Held a second: forget it |
| PLAY | ROUTINE | Start and stop the routine |
| OCT-, OCT+ | OCTAVE | Move all the keys lower or higher |
| SELECT knob | PERCH | Choose perch 1, 2, 3 or 4 |
| ALGO knob | WINGBEAT | How fast the routine goes |
| PRESET knob | AGE | How well the next phrase is remembered |
| K1 knob | HEAD | Where the phrase starts |
| K2 knob | TAIL | Where the phrase ends |
| K3 knob | SWING | Where it goes round from |
| K4 knob | CHEEK | How wrongly it repeats |

The buttons light up to tell you things. REC blinks while the parrot waits for a sound and stays lit while it
listens. SAVE is lit when there is something the parrot will forget at power-off. FX is lit for the mirror, GLO for
the cover, and SEL, LFO, EDIT and ARP for PECK, UPSIDE DOWN, SWING and WHOLE.

On a perch with no phrase, SEL, ENV, ARP and the knobs K1 to K3 belong to the dog instead. See chapter 16.

## 3. Teach it its first phrase

1. Connect the computer as in chapter 1. Get something ready to play: a few words, a drum fill, a door slamming.
2. Press **REC**. The parrot tilts its head. A question mark hangs over it. It is waiting.
3. Play your sound on the computer. The parrot starts by itself the moment the sound arrives.
4. Stop the sound. A second and a half of quiet later, the parrot stops listening by itself. The top line says
   LEARNT and how long the phrase is.
5. Press the eighth key from the left, counting the black ones. That is middle C, and the parrot says the phrase
   back exactly as it heard it.
6. Try the other keys. Higher keys are faster and squeakier. Lower keys are slower and grumpier.
7. If you want to keep it, press **SAVE**. That is a cracker (chapter 17).

![The top line reads LEARNT 1.73 S, and the phrase is drawn as six blobs](img/learnt.png)
*Step 4: LEARNT, and the phrase's length in seconds on the top line.*

## 4. The screen at rest

![A parrot on a perch, a list of five settings beside it, the words THIS PERCH IS EMPTY, and four perches along the bottom](img/empty-perch.png)
*A brand new parrot. Nothing learnt, four empty perches.*

From the top:

- **The top line** shows the name PARROT and which **perch** you are on. Whenever you change something, it shows
  that instead for a moment.
- **The parrot.** It blinks when it is bored.
- **Beside the parrot**, five settings: AGE, EAR, CHEEK, WINGBEAT and KEYS. Under them, three small lamps: SWING,
  UPSIDE, and HELD or WHOLE.
- **The middle band** is where the phrase is drawn. This perch has none.
- **The bottom** shows the four perches, with the one you are on boxed. MEMORY shows how full the parrot's head is.
  EFFORT shows how hard the FM-1 is working. The row of little squares is the routine.

A **perch** is a place for one phrase. There are four. Turn **SELECT** to hop between them.

![The same screen with a phrase drawn, GEN 1 beside PERCH 1, and a small bird on perch 1 with 1.73 next to it](img/phrase.png)
*A perch that knows a phrase: a small bird sits on it, with the phrase's length in seconds. GEN 1 means it was
heard at the window.*

## 5. Listening

![The parrot's head tilted, a question mark above it, the words LISTENING AT THE WINDOW and WAITING FOR A SOUND](img/waiting-at-window.png)
*REC pressed, nothing heard yet. Look for the question mark, and the red bar on the perch it will learn on.*

The parrot does not start until a sound arrives, so there is no rush. ROOM is how many seconds it can still
remember. Press REC again now and it gives up: NEVER MIND.

![The crest is up, three arcs point at the parrot's head, a red bar shows the loudness, HEARD 0.98 S](img/listening-at-window.png)
*A sound arrived. HEARD counts up, ROOM counts down, and the red strip at the bottom is the last few seconds of
loudness.*

The white tick on the loudness bar is the line a sound must cross to wake the parrot. Very quiet sounds will not.

It stops listening when any of these happens:

- it has been quiet for a second and a half;
- its memory is full;
- you press REC again.

It keeps a quarter of a second of the quiet at the end and throws the rest away.

REC on a perch that already knows a phrase does not wipe it at once. The parrot asks first:

![The top line reads REC AGAIN REPLACES IT](img/replace-asks.png)
*Press REC again within two and a half seconds to replace the phrase. Do nothing and it is safe.*

## 6. Repeating: the keys

![The parrot with its beak open, two notes above it, a red line in the phrase](img/singing.png)
*A key is held. The beak opens, notes drift up, and the red line travels along the phrase.*

- Middle C says the phrase as it was heard.
- Each key to the right is a little faster and higher. Twelve keys up is twice as fast and half as long.
- Each key to the left is slower and lower.
- You can hold up to eight keys at once. The parrot has a lot to say.
- Press harder and it is louder.
- **OCT+** and **OCT-** move every key up or down by twelve, two steps each way.

![The top line reads OCTAVE +1](img/octave-up.png)
*OCT+ pressed once. Every key is now twelve keys higher, so middle C has slid off the left end. OCT- brings it
back.*

On a perch with no phrase the keys make the parrot's own **squawk**, so it is never silent.

## 7. Head, tail and swing

A phrase does not have to be said from the very beginning to the very end.

![The top line reads HEAD 0.20 S and the first blob of the phrase has turned grey](img/head-moved.png)
*K1 turned right. The white flag on the left is the head. The grey part before it will not be said.*

![The top line reads TAIL 1.47 S and the right-hand flag has moved in](img/tail-moved.png)
*K2 turned left. The flag on the right is the tail. The phrase now stops there.*

Each click of the knob moves the flag a two-hundredth of the phrase.

![The SWING lamp is lit, an orange line stands in the phrase and an orange bar runs from it to the tail](img/swing-on.png)
*K3 turned: the swing. The orange bar marks the part that goes round and round while a key is held.*

Turning **K3** switches the swing on and sets where it starts. With the swing on, a held key says the phrase from
the head, and when it reaches the tail it jumps back to the orange line and carries on, for as long as you hold.
**EDIT** switches the swing on and off without moving it.

## 8. Upside down, and its breath

![The top line reads HANGING UPSIDE DOWN and the UPSIDE lamp is lit](img/upside-down.png)
*LFO pressed. The red line now starts at the tail and travels left.*

**LFO** hangs the parrot upside down. It says the phrase backwards, from the tail to the head. Press LFO again to
put it upright. (The drawn parrot stays the right way up. It has its dignity.)

![The top line reads BREATH WHOLE and the last lamp says WHOLE](img/breath-whole.png)
*ARP pressed. The last lamp changed from HELD to WHOLE.*

**ARP** sets the breath:

- **HELD**: it stops when you let go of the key.
- **WHOLE**: a quick tap is enough. It carries on to the tail by itself.

With the swing on, letting go always stops it, or it would never shut up.

## 9. Seeds: pecking a phrase apart

Press **SEL**. KEYS changes from SING to **PECK**. The phrase is now split into **seeds**, and each white key says
one seed.

![KEYS reads PECK 6 EAR and six orange ticks stand in the phrase, one at the start of each blob](img/seeds-by-ear.png)
*Seeds BY EAR. The parrot found six places where a sound begins, and put a seed at each.*

- The white key furthest left says the first seed, the next white key the second, and so on.
- If there are fewer seeds than white keys, the keys start again from the first seed.
- A black key says the seed of the white key just to its left, but twice as fast.
- The white keys that hold a seed glow.

![The parrot singing, a red line inside the third seed](img/pecking.png)
*The third white key is held. Only the third seed is said.*

**ENV** changes how the phrase is split:

<div class="shots" markdown="1">

![SEEDS 4: four evenly spaced ticks](img/seeds-4.png)

![SEEDS 8: eight evenly spaced ticks](img/seeds-8.png)

![SEEDS 16: sixteen evenly spaced ticks](img/seeds-16.png)

</div>

*ENV pressed once, twice and three times: 4, 8 and 16 equal seeds between head and tail. A fourth press goes back
to BY EAR.*

BY EAR finds up to 16 seeds. It likes sounds with clear starts: words, drums, barks. A long smooth sound is one
seed. Seeds only count between the head and the tail.

## 10. Cheek: wrong on purpose

**K4** is the cheek, from 0 to 100. Each click is two. A word beside the number tells you its mood.

![The top line reads CHEEK 20 WOBBLY, and the bar under CHEEK is a fifth full](img/cheek-low.png)
*Cheek 20: WOBBLY. It still sounds like the phrase, slightly seasick.*

![The top line reads CHEEK 100 FERAL, the bar is full and red, the crest is up](img/cheek-high.png)
*Cheek 100: FERAL. The bar turns red above 75. The raised crest is the parrot adding a squawk of its own.*

| Cheek | Word | What you hear |
|---|---|---|
| 0 | FAITHFUL | The phrase, as it heard it |
| 2 to 25 | WOBBLY | Each note a little out of tune, and drifting |
| 26 to 50 | CHEEKY | More drift, and a grainy crunch. From 42 it sometimes stutters: a short bit said again a few times |
| 51 to 75 | RUDE | Crunchier and duller, more stutters. From 62 it squawks over some notes |
| 76 to 100 | FERAL | A buzzing ruin of the phrase. At 100 it squawks over every note |

The cheek changes what comes out, not what the parrot remembers. Turn it back to 0 and the phrase is as it was.

## 11. The cage cover

![A blue cloth hangs over the parrot with three Zs on it; its feet and tail show underneath](img/cover-on.png)
*GLO pressed: CAGE COVER ON. The parrot is asleep and silent.*

**GLO** puts the cover on and takes it off. Under the cover the parrot makes no sound, whatever you press. The
window is not covered: the computer's sound still comes through.

## 12. The mirror: it learns from itself

Press **FX** so that EAR says **MIRROR**.

![The top line reads EAR MIRROR](img/ear-mirror.png)
*FX pressed. EAR now says MIRROR, and the FX button lights.*

![The top line reads EAR WINDOW](img/ear-window.png)
*FX pressed again: back to the WINDOW.*

Now REC makes the parrot listen to its own voice:

1. Press **REC**. The parrot picks the next empty perch to learn on. The keys still play the perch you are on.
2. Play. One key, a handful of keys, seeds, the routine. Add cheek if you like.
3. Stop playing. After a second and a half of quiet the parrot stops listening and hops to the new perch.

![LISTENING IN THE MIRROR, WAITING FOR A SOUND, and perch 2's bar is red](img/waiting-at-mirror.png)
*REC pressed with the ear on the mirror. Perch 1 is boxed (the keys play it) and perch 2 is red (it will learn
there).*

![LISTENING IN THE MIRROR with the loudness bar red and HEARD 0.34 S](img/listening-at-mirror.png)
*A key is held. The parrot is hearing itself say perch 1's phrase.*

![GEN 2 beside PERCH 2, and a small bird on both perch 1 and perch 2](img/generation-2.png)
*Learnt. The parrot hopped to perch 2, and the top line says GEN 2: a copy of a copy.*

A phrase heard at the window is **GEN 1**. What the parrot learns from that is GEN 2, and from that GEN 3, as far
as you like. Each one can be older, lower, backwards or cheekier than the last.

![GEN 3 beside PERCH 3; the phrase is longer and its blobs are in the opposite order](img/generation-3.png)
*GEN 3, taught from perch 2 played low and upside down by an OLD parrot. Compare its shape with GEN 2.*

Two things to know:

- The parrot needs an empty perch to learn on. If all four know a phrase it says NO EMPTY PERCH. Make it forget one
  (chapter 14).
- The cage cover does not stop the mirror. Cover the cage and it practises in silence.

## 13. The routine

The routine is a short pattern of key presses that the parrot repeats by itself. It is two bars long, in 32 steps.
The row of squares along the bottom is the routine.

![Three of the small squares are red and one is white](img/routine-learning.png)
*SEQ pressed and three keys played. Red squares hold a note. The white square is where the routine is now.*

To teach a routine:

1. Press **SEQ**. Its light comes on. Nothing moves yet.
2. Press a key. The routine starts on that key, and every key you press after it lands on the nearest step.
3. It goes round and round. Add more keys on any lap.
4. Press **SEQ** again. The routine keeps what it learnt and carries on playing.

![The top line reads ROUTINE GO, the parrot's beak is open, the squares with notes are orange](img/routine-playing.png)
*PLAY pressed. The routine plays by itself and the parrot bobs along.*

- **PLAY** starts and stops it.
- **ALGO** is the **wingbeat**: how fast it goes, from 40 to 240 beats a minute.
- **SEQ held for a second** forgets the routine.

![The top line reads WINGBEAT 140](img/wingbeat.png)
*ALGO turned right. One click is one beat a minute.*

The routine plays whichever perch you are on. Turn SELECT while it runs and the same steps peck a different phrase.

If the computer sends a MIDI clock, the parrot follows it instead of its own wingbeat:

![The fourth setting reads FLOCK 125 where WINGBEAT was](img/flock.png)
*A clock is arriving. FLOCK shows the speed the parrot measures. It goes back to WINGBEAT half a second after the
clock stops.*

## 14. Forgetting

![The top line reads FORGOTTEN 3 and perch 3 is empty](img/forgotten.png)
*HOME held for a second on perch 3. The bird has gone from perch 3 and the MEMORY bar is shorter.*

Hold **HOME** for a second and the perch you are on is emptied. Its space goes back to the memory. A short press
does nothing but remind you: HOLD HOME TO FORGET.

There is no undo. If the phrase had a cracker (chapter 17), switching the FM-1 off and on brings it back, as long
as you have not given another cracker since.

## 15. The ages

The parrot's memory is one size, shared by all four perches. Turn **PRESET** before you press REC to choose how the
next phrase is remembered. A young parrot remembers a short phrase clearly. An old parrot remembers a long phrase
badly.

<div class="shots" markdown="1">

![AGE CHICK 3.15 S](img/age-chick.png)

![AGE YOUNG 6.31 S](img/age-young.png)

![AGE GROWN 12.63 S](img/age-grown.png)

![AGE OLD 25.26 S](img/age-old.png)

![AGE ANCIENT 50.53 S](img/age-ancient.png)

</div>

*PRESET at each of its five ages. The top line shows how many seconds would fit in the memory that is free.*

| Age | An empty memory holds | How it sounds |
|---|---|---|
| CHICK | 3.15 seconds | As clear as the FM-1 can be |
| YOUNG | 6.31 seconds | Clear, a little less sparkle. It starts here |
| GROWN | 12.63 seconds | The same, with a faint grit in quiet parts |
| OLD | 25.26 seconds | Dull, like a phone call, and gritty |
| ANCIENT | 50.53 seconds | Under a pillow, down a well |

The age belongs to the phrase, not the parrot. One perch can hold a CHICK phrase and the next an ANCIENT one.
Changing AGE afterwards changes nothing already learnt. Everything is remembered in mono.

## 16. A visitor: the dog

A dog sometimes comes to sit by the perch. While it visits, the keys on **a perch with no phrase** are the dog's
voice in place of the squawk. The parrot finds the dog fascinating and will learn anything it says.

![A brown dog sits to the right of the perch looking up; KEYS reads HOUND and the words A HOUND IS VISITING](img/dog-visiting.png)
*SEL pressed on a perch with no phrase. The lamps under the settings are now the dog's: GROWL, WHINE, PANTING.*

Go to a perch with no phrase, then:

| Control | What the dog does |
|---|---|
| SEL | Comes in. Press again and it goes home |
| A key, pressed hard | Barks |
| A key, pressed gently | A plain woof on that note |
| A second key while the first is held | Howls: its voice slides from one note to the other. Let the second go and it slides back |
| K1 | GROWL, 0 to 16 |
| K2 | WHINE, 0 to 16 |
| K3 | HOWL: how long the slide takes, 0 (a snap) to 16 (most of a second). It starts at 8 |
| ARP | PANTING, yes or no |
| ENV | The kind of dog |

![Three white strokes above the dog's nose; the parrot is looking down at it with its crest up](img/dog-bark.png)
*A hard key press: a bark. The parrot looks down at the dog whenever it speaks.*

![The dog's head is tipped back](img/dog-howl.png)
*A second key pressed over a held one: a howl, head back.*

![The top line reads GROWL 8 and the GROWL lamp is lit](img/dog-growl.png)
*K1 turned to 8. The GROWL lamp lights when there is any growl at all.*

![The top line reads PANTING YES, the lamp is lit, and a pink tongue hangs from the dog's mouth](img/dog-panting.png)
*ARP pressed: PANTING. Look for the tongue.*

There are four kinds of dog. ENV steps through them: HOUND, MASTIFF, TERRIER, COLLIE.

<div class="shots" markdown="1">

![DOG MASTIFF: a large fawn dog with a dark muzzle](img/dog-mastiff.png)

![DOG TERRIER: a small white dog with ears up](img/dog-terrier.png)

![DOG COLLIE: a tan dog with a white muzzle](img/dog-collie.png)

</div>

*The MASTIFF is big and deep, the TERRIER small and sharp, the COLLIE in between. The HOUND is the one in the
pictures above.*

To teach the parrot what the dog says, use the mirror, exactly as in chapter 12: FX until EAR says MIRROR, REC,
play the dog, stop.

![LISTENING IN THE MIRROR with the dog beside the perch and perch 4's bar red](img/dog-teaching.png)
*The dog barks and the parrot listens. It will learn on perch 4.*

![PERCH 4, GEN 1, KEYS SING: the parrot's beak is open and the dog is watching](img/dog-learnt.png)
*The parrot hopped to perch 4 and now says the dog's bark and howl itself. The dog is still there, unimpressed.*

Now the dog's phrase is the parrot's. Play it high, upside down, pecked apart at the barks, or with full cheek. Turn
SELECT back to a perch with no phrase to hear the dog itself again.

The dog only has the keys on a perch with no phrase. On a perch that knows one, SEL, ENV, ARP and the knobs do what
the earlier chapters say. So if all four perches are full, make the parrot forget one before you ask the dog in.

## 17. Crackers: what it remembers

Switch the FM-1 off and the parrot forgets **everything** it has not had a cracker for. Phrases, settings, routine,
all of it.

Press **SAVE** to give it a cracker.

![The top line reads CRACKER with a bar beside it, half eaten from the left](img/cracker.png)
*A cracker going down. The bar is eaten from left to right.*

![The top line reads CRACKER EATEN](img/cracker-eaten.png)
*Done. Everything is safe.*

A cracker keeps:

- the phrases on all four perches, with their head, tail, swing, seeds and lamps;
- the age, the ear, the cheek, the wingbeat, the octave and the cage cover;
- the routine;
- the dog, if it is visiting, and how you set it.

While the cracker goes down the parrot is silent and ignores the controls. It takes a second or two.

The **SAVE** button is lit whenever something has changed since the last cracker. If it is lit and you switch off,
that change is lost and the parrot comes back as it was at its last cracker.

If the top line ever says CRACKER DROPPED, the cracker did not go down properly. Press SAVE again.

## 18. MIDI in

Plugged into a computer, the FM-1 is also a MIDI device called **FM-3000 Parrot**.

| Send it | And the parrot |
|---|---|
| Notes, on any channel | Speaks, as if you pressed that key. Note 60 is middle C. Harder notes are louder |
| The mod wheel (controller 1) | Sets the cheek, 0 to 100 |
| Clock, with Start and Stop | Runs the routine in time with the sender (FLOCK) |
| Controller 120 or higher | Stops all sound at once |

In PECK, note 53 (the F below middle C) is the first seed and each white note above it is the next. With the dog
visiting, a note of velocity 112 or more is a bark.

The FM-1's own keys also send their notes to the computer.

---

## 19. For people who want the sampler words

The parrot will not say these out loud, but here is what is really going on.

| Parrot word | Sampler word |
|---|---|
| Perch | Sample slot. Four of them share one block of sample memory |
| Phrase | A mono sample |
| Teach, listen | Record, with a threshold start at -40 dB and a short pre-roll |
| Window | USB audio from the computer, both channels mixed to mono |
| Mirror | Resampling: recording the instrument's own output, after the cheek, before the mute |
| Age | Sample rate and bit depth: 44.1 kHz 16-bit, 22 kHz 16-bit, 22 kHz 8-bit, 11 kHz 8-bit, 5.5 kHz 8-bit |
| Head, tail | Sample start and end points |
| Swing | Loop, forwards, from the loop point to the end point |
| Upside down | Reverse playback |
| Breath: held, whole | Gated or one-shot playback |
| Keys: sing | Chromatic pitched playback, root note C4, linear interpolation, 8 voices |
| Keys: peck, seeds | Slice playback. 4, 8 or 16 equal slices, or slices at detected onsets (up to 16) |
| Cheek | A macro: random pitch drift up to a semitone and a half, bit reduction from 16 down to 4 bits, sample-rate reduction down to every twelfth sample, random stutter, and a mixed-in synth squawk |
| Squawk | The built-in synth voice: a sawtooth through two formant filters |
| Generation | How many times a sample has been resampled |
| Routine | A 32-step pattern recorder at sixteenth notes, four notes a step, quantised to the nearest step |
| Wingbeat | Tempo, 40 to 240 BPM |
| Flock | External MIDI clock |
| Cracker | Save to flash memory |
| Cage cover | Mute of the instrument (not of USB audio passing through) |
| Forget | Delete a sample |
| Memory, effort | Sample memory used; audio processor load in percent |
| Visitor, the dog | A guest synth voice (a formant bass voice) on the keys: velocity 112 or more is an accent (bark), legato is a glide (howl), K3 is the glide time |

The audio the FM-1 sends back to the computer over USB carries the parrot and the window together, at full level
whatever MASTER says, so a recording program can record it.

## 20. What to know

Honestly:

- **PARROT has never run on a real FM-1.** It has been checked in a simulator on a Mac and in an emulator of the
  FM-1's chip. Both say it works. Neither is the real thing.
- **It has never heard a real computer.** In the simulator a sound file stands in for the computer. How a real Mac
  or PC behaves as the window is not known yet.
- **Nobody has listened to it.** Its sound has been measured, not heard. Whether the squawk sounds like a parrot,
  or the dog like a dog, is for your ears.
- **How long a cracker takes on a real FM-1 is a guess.** One to three seconds is expected.
- **How hard "a hard key press" is** depends on the real keys, which have not been tried.
- The pictures in this guide come from the simulator. The glowing keys and button lights cannot be shown in them.
