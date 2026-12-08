# Changelog

## Rick Wright 0.16 - 2026-12-08 (loops as irises; clean USB audio under heavy sounds)

- **PULSE: the PHRASE loop as irises.** Each pass of a loop is an iris: the selected layer is the big one in the
  middle, up to six more sit as small moons at the sides. Its fibres light with the layer's notes, the part already
  played brighter, a dot follows the playhead, and a red ring shows while recording.
- **USB audio stays clean with heavy sounds held** (SHINE ON, LEAD over STRINGS, long sustain). The USB stream
  keeps a deeper reserve (about 7 ms more latency to the computer, nothing on the speaker or headphones), and when
  the sound engine nears its time budget it lets one held POLY/LEAD voice go instead of losing a whole block of
  audio.
- **Saving waits for silence.** Writing to flash pauses the USB stream for a moment, so a save now waits for about
  half a second of silence at the output (echo and room tails included), eight seconds at most after the last note.
- **No hiss on the first notes after a silence**: the codec never gets a digital zero.
- **A held MIDI note is released on the track it began on**: changing track under a held chord used to leave it
  hanging.
- Nothing stored changes. Package identity FM-1_4316 (0.15.x test builds were not published).

## Rick Wright 0.15 - 2026-12-06 (no hiss on held notes; the play page rearranged; USB audio at line level)

- **No more hiss on the tails of held notes.** The volume knob now scales the sound at the output's full
  resolution, where before it scaled a 16-bit signal and a quiet tail through a turned-down knob lost its low bits
  (a grainy hiss as STRINGS, LEAD and the other long sounds faded). The gain also glides across each audio block,
  and the knob's reading has to move two steps before the gain follows, so its jitter no longer steps the level
  while a note is held.
- **USB audio leaves at a fixed line level**, as from an audio interface: the volume knob sets the speaker and the
  headphones only, so the speaker can be turned down while a computer still records the FM-1 at full level.
- **The play page rearranged**: the picture band sits right under the header's spectrum, and the four value cards
  stand on the footer's rule.
- README: the TRS jack is MIDI in only.
- Nothing stored changes; the 58 programs render sample for sample as in 0.13. Package identity FM-1_4315
  (0.14, FM-1_4314, was a test build and was not published).

## Rick Wright 0.13 - 2026-12-06 (loops in layers, held gestures, one big picture on the play page)

- **LAYERS.** Every pass that adds notes to a loop is a layer of it, 16 at most (past 16 a pass joins the 16th).
  LOOP TOOLS has LAYERS: SELECT picks a layer, K1 mutes it (left), K2 solos it (right), SEL asks to delete it
  (SEL again: deleted, the ones above move down a place; UNDO PASS brings it back). From anywhere, HOME + OP2
  mutes the selected layer and HOME + OP3 solos it; the two keys glow while it is muted or soloed. A new pass
  becomes the selected layer. Muting and soloing are for playing: they are not stored, and loading, clearing or
  undoing a loop sets them back.
- **Hold REC for 1 s: the last pass is taken back** (its layer deleted). The press still acts at once as before;
  the hold then takes back what the press began (an arm, or a pass that started while it was held: not kept).
  Hold again for the pass before it.
- **Hold PLAY and REC together for 1.5 s: every loop and the tempo are cleared.** The transport stops, a pass or
  an arm is dropped, the tempo goes back to 120 and the next FREE loop sets it again. Each track's UNDO PASS
  still brings its loop back.
- **HOME + OP6 switches the click on and off** (ON or OFF; GLOBAL's CLICK still has REC). OP6 glows while it is on.
- **FREE is a new loop's LENGTH from the start**, and once for an instrument updated from an earlier firmware.
- **The play page's band is one picture across, of the knob turned last** (for 1.5 s), else of the set's first
  knob. Every knob of the 16 sets has its picture: the filter, the filter and amp envelopes, DRIVE's curve,
  GLIDE, the LFO at its depth, the ensemble (with its speed), DETUNE's beat, STRINGS' BRIGHT shelf, the echo,
  chorus and reverb with the three mixes, and the DRUMS' struck drum.
- **The play page's cards are lower**: each value's unit (HZ, MS, %, DB) stands at the right of the number instead of
  under it, and the band below the cards is 68 rows tall instead of 32.
- No stored value changes its meaning: a note's layer rides in bits of its start and length that a loop never
  reaches (13 bits of ticks), so the stored loops are those of 0.12.1, each one layer, and the backup page reads
  them unchanged. Package identity FM-1_4313. The 58 programs render sample for sample as in 0.12.1; the update
  loader is 0.9.1's.

## Rick Wright 0.12.1 - 2026-12-06 (STRINGS: DRIVE and DETUNE keep the level)

- **DRIVE holds the level whatever goes into it.** 0.12 took off what the soft stage added to one chord at one
  TONE (a table), so a dark TONE came out up to 8 dB louder and a chord of every key 2 dB quieter. The engine now
  measures the level before and behind the soft stage (two meters over about 12 ms, what is above ~1.7 kHz
  counting a little more, as the ear does) and sets its gain so that they are one. Measured (K-weighted, against
  DRIVE 0, TONE 100 / 160 / 220, one key / three / all 27, DRIVE 2 .. 24 dB): within 0.6 dB, and up to +1.4 dB
  for all 27 keys at TONE 160 and above at the top of VOLUME, where the track's own soft stage takes less from
  the driven sound than from the plain one (at VOLUME 60: 0.1 dB). A sound too low to measure takes DRIVE itself
  off, which is what the stage adds to it.
- **DETUNE no longer costs level.** The power the two registers lose when the 4' leaves the 8' register's
  masters (their cross term, by the registers' levels: nothing with one register alone) is given back: within
  0.3 dB at any mix of 8 FT and 4 FT.
- **STRINGS costs less CPU.** Divider blocks with nothing to do are skipped, a pitch's step is worked out only when
  it moves, and DRIVE's meters and gain take less arithmetic: the heaviest case (all 27 keys with LFO on the tone,
  DETUNE and DRIVE at maximum) takes 9% fewer instructions per sample, sample for sample the same sound.
- No stored value changes its meaning, the tags stay RWP5 / RWW4 and the package identity FM-1_4312 (a .Z shows
  in the text only). The 58 programs render sample for sample as in 0.12; the update loader is 0.9.1's.

## Rick Wright 0.12 - 2026-12-06 (STRINGS: sustain, brightness, drive, ensemble speed, LFO on the tone, detune)

- **Six more values in the STRINGS engine**, each starting where the engine sounded before:
  SUSTAIN and DECAY (AMP ENV: a held key's level falls to SUSTAIN; it used to stay full), BRIGHT (FILTER +: a
  shelf above 3 kHz, +-6 dB, beside TONE), DRIVE (FILTER +: a soft stage after the tone filter and before the
  ensemble, up to 24 dB into it; what it adds to the level is taken off again, measured on a chord of three keys,
  so it changes the colour more than the level), LFO > TONE (LFO DEST: the sound's LFO, the one of the vibrato,
  on the tone filter), DETUNE (VOICE: the 4' register up to 25 cents sharp of the 8'; it then has twelve masters
  of its own) and ENS SPD (OUTPUT: the ensemble's two modulations from a quarter to four times their rate).
  BRIGHT and DRIVE work once on the engine's signal, not per key; SUSTAIN is one branch of each key's envelope;
  DETUNE doubles the dividers' work while it is not 0.
- **STRINGS' sets on the play page**: 1 PLAY (tone, ensemble, release, reverb), 2 SHAPE (attack, sustain,
  brightness, drive), 3 MOTION (vibrato, ensemble speed, LFO > tone, detune), 4 EFFECTS as before. The registers
  (8 FT, 4 FT), TOUCH (VEL>AMP), the vibrato's rate and delay and BEND are on the edit pages they always had:
  ENGINE, FILTER +, LFO, LFO +.
- STRINGS reads these from bytes of the sound that were another engine's and that it ignored. So a change of
  ENGINE to STRINGS, the bank's eight STRINGS programs and every STRINGS sound stored by 0.11 and before get the
  neutral values (`STR_START_*`, `rw_params.h`; the stored ones once, at the first start: new tags RWP5 / RWW4):
  they sound as they did. An older firmware then shows the user programs as empty.
- All 58 programs render sample for sample as in 0.11 (every value at its start costs nothing). What does not
  stay level: DETUNE takes about 1.3 dB (two registers that were phase-locked now add as two sounds); DRIVE on a
  dark TONE adds loudness with the harmonics it makes (TONE 100, DRIVE full: +8 dB), on a chord of every key it
  takes 2 dB.
- The host on Windows has no instruction counter: `RW_PERF=1` times the render with the cycle counter instead
  (the fastest of 40 runs of 500 renders at the sixth second).
- The update loader is 0.9.1's byte for byte.

## Rick Wright 0.11 - 2026-12-06 (FREE loops: the player sets the tempo; the lights)

- **LOOP SET's LENGTH begins with FREE.** With no loop in the session, the transport standing and no MIDI clock
  followed, REC arms and nothing runs or clicks: the loop begins on the first note played and ends when REC is
  pressed again (PLAY ends it too). Its length is read as 1, 2, 4, 8 or 16 bars of 4/4 - the count that puts the
  tempo between 77.5 and 155 BPM, the octave around 100 - 120 (`rw_free.h`) - and the session's tempo becomes
  exactly the loop's: the loop plays again from the very block REC was taken in, as long as it was played to the
  frame, however often it goes round (the clock counts that tempo with its remainder). No note is moved: each
  keeps its place to the loop's tick (1/96 of a quarter, 3 - 8 ms). The screen shows FREE, the seconds while it is
  played, then `124.7 BPM / 2 BARS`; TEMPO shows the tenth and FROM THE LOOP until its knob is turned (whole BPM
  again). The other loops, the arpeggiators, the echo and the click follow that tempo; it is stored with the
  settings and comes back after the power was off.
- REC up to 60 ms after a note: the note was the end of the loop (the next pass's first note), the loop ends on
  it and the note, heard as played, is not written. A take under 1 s (over 240 BPM as one bar) or over 30 s is not
  kept (`UNDER 1 S: NOT KEPT`, `OVER 30 S: NOT KEPT`); between 1 and 1.55 s it is one bar, 155 - 240 BPM.
- **FREE once a tempo exists** (a loop in the session, the transport running, or a MIDI clock): the pass begins on
  a bar line as any pass (with the count-in when PLAY starts it) and runs until REC; it is then the nearest whole
  number of bars, 1 to 16 - pressed early it goes on to the bar line, pressed late what was played past the line
  is not kept. PLAY before the first note of a first FREE loop does the same at the tempo there is.
- **CLICK OFF silences the count-in** too (it still counts on the screen); to 0.10 the count-in always clicked.
  REC and ON are as before.
- **The command keys show their state.** OP1 (F#3) glows while the track's HOLD is on; MONO (C#5) or POLY (D#5)
  glows for how the sound is played: the POLY engine's play mode (neither for PAIR and STACK), LEAD always MONO,
  STRINGS and DRUMS always POLY. They glow dim (the driver's glow layer, about 1/24 of a lit LED) under the notes,
  which stay bright; while HOME is held the keys show only these, bright.
- **The fourteen buttons always glow dim**, so their names read in the dark; the one in use is bright as before
  (HOME on the play page, EDIT, ENV, LFO, FX, GLO on their pages, SEQ on the loops, SAVE, OCT when shifted, PLAY
  on the beat, REC armed or writing). ARP is now bright on its page as well as while the arpeggiator is on. SEL
  has no state of its own: it only glows.
- The settings carry the FREE tempo in four bytes that were spare; an older firmware ignores them and reads a
  FREE length as 4 bars. `tests/rw_free_test.c` tries every length; the host lists every note with its frame
  (`RW_TRACE=1`) and the LEDs with every screen shot.
- No sound changes: all 58 programs render as in 0.10. The update loader is 0.9.1's byte for byte.

## Rick Wright 0.10 - 2026-12-06 (the play page's knobs, HOME and a key)

- **The play page has four sets of knobs a track.** ALGORITHM turns through them (it stops at the first and the
  last; the name of the set shows for a moment, four small dots by the program's name say which it is); each
  track keeps its own until the power goes. The first set is the page as it was. LEAD and POLY: 1 PLAY (cutoff,
  resonance, glide or release, echo), 2 FILTER (contour, filter attack, filter decay, drive), 3 MODULATION (LFO
  rate, LFO depth on the filter, vibrato, PWM), 4 EFFECTS (echo time, feedback, chorus, reverb). STRINGS: 1 PLAY
  (tone, ensemble, release, reverb), 2 REGISTERS (attack, 8 ft, 4 ft, touch), 3 VIBRATO (vibrato, its rate, its
  delay, bend), 4 EFFECTS (echo, echo time, chorus, reverb decay). DRUMS: 1 PLAY (tune, decay, tone, drive), 2 KIT
  (kit, volume, chorus, reverb), 3 ECHO (echo, time, feedback, tone), 4 ROOM (reverb, decay, damping, predelay).
  Every knob is a value its engine reads: STRINGS has no sustain, drive, detune or LFO on its tone, DRUMS no
  swing or tone per piece - those would be new engine work.
- **ENGINE is no longer on the play page's ALGORITHM**: it is the first knob of EDIT's first page, as before.
- **HOME held and a key**: the key printed OP1 (F#3, the first black key) switches the track's HOLD; MONO (C#5)
  and POLY (D#5) set the POLY engine's play mode (LEAD is always mono, STRINGS and DRUMS always sound every key:
  they say so). While HOME is held no key sounds. HOME by itself now acts when it is let go, and only if no key
  was pressed meanwhile. SEL on the play page no longer switches HOLD (on the ARP page it still does).
- The identity's two digits are the NN of 0.NN: `FM-1_4310` (0.9.x was 4309). `tools/build.py` refuses 1.0 until
  it is given its own rule.
- No sound changes: all 58 programs render as in 0.9.3. The update loader is 0.9.1's byte for byte.

## Rick Wright 0.9.3 - 2026-12-06 (every engine comes in at its own level)

- **A change of ENGINE starts the new engine from its own voice.** To 0.9.2 only the engine's three values started
  afresh; a LEAD's low CUTOFF, opened by its contour, left STRINGS (no contour) dull and 20 dB down. Now everything
  that makes the voice goes where INIT has it (`sp_engine_start`, `rw_params.h`): the sources, the filter and
  DRIVE, both envelopes, the LFO and the wheel, how it is played, VOLUME and TRIM. What stays: the arpeggiator, the
  program's effects (chorus, echo, room), the name; the mixer is not the sound's. A kit starts at the factory
  kits' TONE (128) and loudness (VOLUME 140). Measured, all 58 programs switched to each engine against INIT
  switched to it: 406 switches, each within 0.25 dB (A-weighted; -0.23 .. +0.22 dB, the difference being the
  program's own effects). The three arpeggio programs with the arpeggiator off; with it one note sounds at a time,
  0.6 to 7 dB under the held notes, as in any engine.
- **ENGINE can be turned past the engines in between**: the sound from before the turn is kept aside, and as long
  as nothing else was touched, coming back to the engine it had brings it back whole (saving ends that).
- **STRINGS' TONE changes the colour more than the level.** Its one low-pass took the level with it (a chord,
  against TONE 160: A-weighted -17.5 dB at 100 and +6.3 dB at 254; K-weighted -12.8 and +3.8). The engine gives
  most of it back (`str_tone_q`: +11 dB at 100, +7 at 120, +3 at 140, 0 at 160, -3.5 at 200, -5.5 at 254; at
  most +12): now -6.6 / +1.8 dB A-weighted and -2.0 / -0.5 dB K-weighted. Under 80 the corner is under the notes
  and the sound still goes away.
- **Nothing already made changes.** The eight STRINGS programs have the figure of their TONE taken off LEVEL: all
  58 programs render as in 0.9.2 (0.00 dB). Stored STRINGS sounds have the same taken off once, at the first
  start (the tags become RWP4 and RWW3; 0.8 .. 0.9.1's are taken through both steps); VOLUME stops at 1 and at
  200, so a sound that was 24 dB down and more, or at full VOLUME with TONE fully open, moves. Going back to an
  older version: it does not know the new tags and shows the user's programs as empty - save a backup first.
- The update loader is 0.9.1's byte for byte. Identity `FM-1_4309`.

## Rick Wright 0.9.2 - 2026-12-06 (STRINGS and DRUMS as loud as the others)

- **A sound switched to STRINGS or DRUMS on the edit pages is no longer much quieter.** Both engines sound 6 dB
  louder at the same VOLUME (`SP_LIFT`, 24 quarter decibels: `rw_strings.h` at its output, `rw_drums.h` by reading
  VOLUME 24 steps up - the part to 0 dB before DRIVE, the part above behind it, as it always was). INIT switched to
  STRINGS, A-weighted against the mean of the same sound as POLY and as LEAD: a line -7.5 dB before, -1.6 dB now;
  a chord -5.3 dB before, +0.5 dB now. INIT switched to DRUMS (a groove, K-weighted against the factory kits):
  -9 dB before, -3 dB now.
- **Nothing already made changes.** The eight STRINGS programs and the ten kits of the bank have 24 taken off their
  LEVEL: all 58 programs render within 0.01 dB of 0.9.1. The user's programs and the session's sounds stored by
  0.8 .. 0.9.1 have the same 24 taken off once, at the first start (the tags become RWP3 and RWW2); a sound whose
  VOLUME was under 24 (26 dB down and more) stops at 1 and comes out up to 6 dB louder. Going back to 0.9.1 after
  this version: it does not know the new tags and shows the user's programs as empty - save a backup first.
- STRINGS has no filter contour: CUTOFF is where its tone filter stands. A LEAD or POLY sound with a low CUTOFF
  opened by its contour is therefore still dull and quiet as STRINGS until CUTOFF is turned up (measured: WELCOME
  as STRINGS -20 dB, with CUTOFF at INIT's 160 the same as INIT).
- **The splash's last line**: BY ARCTECTO, small, where the fork's line was to 0.8. README: the same first line.
- The update loader is 0.9.1's byte for byte. Identity `FM-1_4309`, as every 0.9.x.

## Rick Wright 0.9.1 - 2026-12-06 (the update loader's screen)

- **The update loader says RICK WRIGHT** (`LDR_NAME` in `firmware/loader/ldr_screen.c`; it said OBERVAVE). Eleven
  letters are drawn at size 3 instead of 4 (the loader's own rule for a longer name), 195 of the 240 pixels wide.
  Nothing else in the loader's source changes; its colours and texts stay. In the loader's image, compared
  instruction by instruction with 0.9's: one store of the constant 4 is encoded in one instruction instead of two,
  the name's size and row are 3 and 38 instead of 4 and 34, the name's pointer; every other instruction is the
  same, with calls and pointers following the two bytes the code got shorter and the one byte the texts moved.
- The app is 0.9's with the version text 0.9.1. Identity `FM-1_4309`, as every 0.9.x.

## Rick Wright 0.9 - 2026-12-06 (phase 3D: the last of the fork's name)

- **The backup over USB is back, written anew** (`firmware/src/rw_backup.h`, `tools/rw_backup.html`): a page in
  Chrome or Edge (Web MIDI) reads the settings, the user's programs, the session and the loop library into one
  `.rwbackup` file and writes such a file back. Its own protocol (system exclusive `F0 7D 'R' 'W'`: ASK, GET, WIPE,
  PUT, END; the storage named by area and sector, never by address; 256 bytes a message as a stream of sevens, each
  with a sum; a damaged part is asked for again). ASK first writes what the instrument still had waiting, and
  refuses while the transport runs; the first WIPE stops the instrument, which shows RESTORING and starts again at
  END. Tests: `tests/rw_backup_test.c`, `tests/rw_backup_page_test.mjs`. Not yet tried on the unit.
- **The splash** no longer says what it was built on; the credit is one line in `README.md` and `LICENSING.md`.
  No text of the instrument's image names the fork's origin.
- **The tree is Rick Wright's**: the upstream project's own material is removed - its agent notes (`CLAUDE.md`),
  the SMK-37 guide and port file, its release packages (`docs/firmware/`), hub entry (`fmhub.json`), promotional
  video scripts (`video/`), logo and logo script, release workflow. The platform's files, headers and credits stay
  as they were. The host / build switches are `RW_HOST`, `RW_OPT`, `RW_DEFS`.
- A host build names any text that would leave the screen (`host_fits`): none does on the 57 screens rendered.

## Rick Wright 0.8 - 2026-12-06 (phase 3C: its own instrument)

- **The parameter table is Rick Wright's own** (`firmware/src/rw_params.h`, new, in place of OberVave's
  `obv_params.h`): a sound is 68 values with their own names, order, ranges and laws, shown in their units -
  levels in dB (half-dB steps; the program's LEVEL and the new TRIM in quarter dB), times in ms / s on one curve
  (0.4 ms .. 16 s in 200 equal steps of ratio), the filter's cutoff in half semitones, the contour in 3/4 semitone,
  pulse width, key follow and mixes in percent, detune in 1/256 semitone, the LFO 0.02 .. 50 Hz in 200 equal steps
  of ratio, the echo's tone and the room's time, damping and pre-delay on scales of their own. With it go the last
  laws kept from OberVave: the voice's (`part_prepare`) and the effects' (`rw_fx_set`). The tables are
  `tools/rw_tables.py` -> `firmware/gen/rw_tables.h`; `obv_tables.h` and `tools/gen_tables.py` are deleted.
- **The bank is a text file**: `firmware/bank/factory.txt`, one line per value that is not INIT's
  (`tools/rw_bank.py` -> `firmware/gen/rw_bank.h`); `obv_patches.h` is deleted. The 58 programs were carried over
  value by value to the nearest step of the new laws and checked against 0.7 by measurement (A-weighted loudness,
  third-octave spectrum, level envelope): all within 0.3 dB and 1 dB a band, except where a free-running LFO
  stands at another phase.
- **TRIM**, a program's gain behind the track's soft stage (+-6 dB): the programs that 0.7 had to leave under
  program 5's loudness, because more VOLUME would only have pushed the soft stage harder, are lifted with it -
  GREAT GIG, ATOM HEART, ECLIPSE, YOUNG LUST, HEARTBEAT and 22 more (US & THEM, MONEY, BRICK PT 2, the kits ...),
  as far as the output's limiter takes no more than 1.5 dB off a held sound's tallest peak, 3 dB off a struck
  one's. HIGH HOPES stays where the owner set it.
- **Sounds saved by 0.2 - 0.7 are converted** the first time 0.8 starts (`rw_old.h`, tables from
  `tools/rw_migrate.py`): the user programs (tag RWP1 -> RWP2) and the sounds kept with the patterns
  (RWS1 -> RWS2). A converted program plays as it did, to the nearest step of the new laws.
- MIDI CC: the same numbers reach the same kinds of value (cutoff 74, resonance 71 ...), scaled over the new
  ranges.
- **The instrument's shell is Rick Wright's own; no OberVave file of the synth, the sequencer or the UI is left.**
  `obervave.c` and every `obv_*.h` are deleted. The main file is `firmware/src/rickwright.c` (the panel, MIDI, the
  lights); new: `rw_engine.h` (notes, one clock of 96 ticks a quarter for the arpeggiators, the loops and the click;
  a MIDI clock is followed in tempo and phase), `rw_mix.h` (the 4-track mixer and the interrupt's call: the same
  signal path as 0.7), `rw_seq.h` (the loops), `rw_scale.h` (scale, chords, tunings), `rw_store.h` (the storage),
  `rw_scene.h` (a page drawn as a scene: only the rows that look different are sent), `rw_pages.h`, `rw_loops.h`.
  What stays of the fork is the platform (the hardware layer, loader, USB, MIDI, display driver, updater, build
  tools, host simulator), credited in `LICENSING.md`.
- **The sequencer is a phrase recorder** (the design approved in `ui_seq`, round 2), in place of the step
  sequencer: four tracks, one loop each, 1 - 16 bars, the notes as they were played (start, length, key, velocity;
  96 ticks a quarter). **PHRASE** shows the live track's loop as an orbit, **PLAY OVER** the four tracks as bands
  (SEQ changes between them). PLAY starts and stops; REC arms a pass on the live track (PLAY OVER asks first), the
  count-in runs (0 - 2 bars), the pass is one loop long and is merged when it ends (REC ends it early); the pass
  before is kept for UNDO. SELECT: the live track. KNOB 1-4: mute the four loops. SEL: the loop picker (ALGORITHM
  the track, SELECT one of 8 library entries; it starts on the next bar line, and the loop it replaces goes to
  UNDO). EDIT: LOOP SET (length, count-in), again FEEL (grid 1/32 - 1/4, quantize 0 - 100 %: how far a note's start
  moves towards the grid when the pass is merged); EDIT held: LOOP TOOLS (UNDO PASS, CLEAR LOOP, FIX NOTES - pitch,
  start, duration, velocity, delete -, LOOP LIBRARY). GLO: TEMPO. SAVE: the library. Red is only ever a pass being
  written. An unsaved loop survives a power-off (it is written when the instrument is stopped and quiet).
- **Storage**: the settings (version 0x81), the programs (RWP2), the session's four sounds as edited (blob 4) and
  loops (blobs 0-3), the loop library (8 entries x 4 tracks, the old pattern slots). **0.2 - 0.7's data is
  converted at the first start**: settings and mixer (levels to half-dB steps around 80 = 0 dB, pans and sends to
  percent), programs, and the eight patterns: each track's steps become a loop of notes (swing, nudges, ties and
  transpose worked in; a ratchet is one note, chance plays always, switched-off steps are left out, recorded knob
  movements are dropped), the pattern that was loaded becomes the session with its sounds and mix.
- **The edit pages follow the "Contour" design** (`ui_edit`): a small title, the page's curve large in the middle
  (the same curves from the sound's actual values, `rw_curves.h`), four readings with their units, the one being
  turned marked. The play page, the browser and the save dialog keep the look of 0.5 - 0.7 (prism, comet, cards,
  curves in the band). ALGORITHM steps through the edit pages; OUTPUT shows the output limiter's gain reduction and
  has VOLUME and TRIM; LFO + has the two targets, MOD DEPTH and BEND; GLOBAL shows the render meter.
- **Mixer**: levels in half dB (80 = 0 dB), pan -50 .. 50, four sends in percent, MASTER; SELECT picks the row.
- **Left out** (they were OberVave's features, or need its tools): held-button layers (FX MIX, dice, tap tempo,
  mixer mute / solo, erase), step entry, ratchet / chance / swing / knob automation, pattern chaining, VIBE LINK,
  the screen mirror, the USB backup page (its protocol and web page are OberVave's), the SMK-37 build, the RAST
  tuning, the arpeggiator written into a recording, the browser simulator. MIDI: with a channel set, that channel
  plays the live track and the next three play B, C, D.

## Rick Wright 0.7 - 2026-12-06 (phase 3B: its own effects and master)

- **The effects and the master are Rick Wright's own designs** (`firmware/src/rw_fx.h`, new): a bucket-brigade
  style chorus (two taps a quarter of the sweep apart); a two-track tape echo (the repeats cross from side to side;
  in the loop TONE's low-pass, a 20 Hz high-pass, the tape's soft saturation, wow and flutter; a new TIME is reached
  as a motor reaches a new speed); a **room reverb** in place of the plate (pre-delay, four all-passes, a network of
  eight delay lines that feed each other, two of them swaying; its decay per second, treble loss and level matched
  to the old plate's by measurement, so a program keeps the size of its room, but its grain is a different one:
  listen); the **drive send** with four new characters (OVERDRIVE a tanh, DIST a tanh worked off its centre, FUZZ a
  square, CRUSH 31 steps and held samples), AMOUNT 1 .. 32 x in equal steps of level, TONE 300 Hz .. 14 kHz in
  equal steps of pitch; and a new **master**: the DJ filter (15 kHz .. 60 Hz low-pass, 20 Hz .. 4 kHz high-pass, a
  soft 12 dB corner without a peak), DRIVE (1 .. 8 x into a tanh, the level taken back by the square root), COMP (a
  4 : 1 compressor, the knob moves the threshold from -6 to -24 dB, rounded corner, 1.5 ms / 90 ms, half of what it
  takes given back), VOLUME, and a ceiling (straight to 0.75, a parabola to full scale). A mixer's DRIVE, DJ filter
  and COMP settings therefore sound different from 0.6's; at their defaults (off) nothing changes.
  OberVave's `obv_fx.h` and the rest of its `obv_dsp.h` are deleted; STRINGS and DRUMS stand on `rw_dsp.h`.
  Kept from OberVave until 0.8, so the programs keep their effects: the knob laws of chorus, echo and reverb (which
  value means which rate, time, feedback, corner, decay and level).
- **A look-ahead limiter at the output** (new), after the effects and before the master: it sees a peak 1.1 ms
  before it leaves, has the gain down by then and lets go in 80 ms; both sides under one gain. Its ceiling is where
  program 5's own peaks stand (-4.9 dBFS), the level the bank is balanced to, so no program peaks above that any
  more, and a program with a tall peak (a struck note, a kit, an echo on top of the note) no longer has to be quieter
  all the time. The bank's loudness is balanced again around it (A-weighted, to program 5's level).
- **The play page's four knobs** per engine: POLY cutoff, resonance, release, and the echo or the reverb (whichever
  the program has more of); LEAD cutoff, resonance, glide, echo; STRINGS tone, ensemble, release, reverb; DRUMS
  tune, decay, tone, drive (new: the kit through a soft stage). A program can put its own parameter in a place
  (HIGH HOPES: X-MOD; SHINE ON: vibrato).
- The render meter: LATE counts a late start only while sound is rendered (the settings are written to flash in
  silence with the interrupts off: late starts by design, never heard), and MISS also counts a block that began late
  and ended after its deadline.
- The mixer skips what is closed (a send at zero, the drive send with nothing sent, VOLUME's boost at 100 or less).

## Rick Wright 0.6 - 2026-12-05 (phase 3A: its own POLY engine)

- **The POLY and LEAD voices are Rick Wright's own code.** `rw_dsp.h` (new): a phase-counter oscillator read as
  sawtooth and / or pulse with polyBLEP edges, hard sync and X-MOD; the 12 dB state-variable filter (trapezoidal
  integrators); the 24 dB ladder (four one-poles, the loop solved without delay, a tanh in it); the tanh shapers.
  `rw_poly.h` (new): the eight voices, their allocation (POLY in turn, DUAL, UNISON and MONO groups, legato), the RC
  envelopes, the LFO, glide, VINTAGE, the amplifier and the pan. `rw_lead.h` rewritten on them. Tables from
  `tools/rw_tables.py` (`firmware/gen/rw_tables.h`). OberVave's voice (its oscillators, filters, envelopes, LFO,
  voice cards and allocation in `obv_dsp.h` / `obv_engine.h`) is deleted; `obv_engine.h` keeps the note events, the
  held keys, the arpeggiator, the click, the mixer and the output until 0.8, `obv_dsp.h` what the effects, STRINGS
  and DRUMS read until 0.7.
- **The programs are the same ones and read the same way**: every parameter keeps its range and its calibration
  (pitch, cutoff, resonance, envelope times, LFO rates, modulation depths), so the 29 POLY and 10 LEAD programs did
  not have to be re-voiced. Measured against 0.5.7 (MEASURE notes in the report): with the old build's oscillator
  start phases and random walk put into a measuring build, the renders agree within 0.1 dB in loudness and in every
  third-octave band for all but the programs with a random LFO or an arpeggio (those differ as two takes of the old
  build do). STRINGS and the kits are bit-identical.
- What is new in the voice itself: nothing audible is meant to be. The start phases of the free-running oscillators
  and the VINTAGE walk come from another generator, so a note is another take of the same sound.
- The browser's page: the number at 22 pixels (was 32), the name at 26 and in the middle of the page, the prism in
  the page's middle and half way between the name and the rule. The two sizes are the 32-pixel Terminus through an
  exact area filter (`rw_text_n16`: 11/16 and 13/16), its coverage stretched so the strokes stay firm; the
  repository has no Terminus source to render other sizes from.
- With it: 0.5.8's idle pulse and the beam behind the header's text.

## Rick Wright 0.5.8 - 2026-12-05

- **Silence: one travelling pulse.** The white comet comes in from the left, goes through the prism and comes out
  on the right as the heart monitor's pen (flat, a small P-QRS-T, flat), its trail fading behind it; when pen and
  trail have left at the right edge, a short pause, and a new comet is born at the left. Never a comet and a
  trace at once. The trace is white with a little cyan (RGB 196, 240, 248, dimmed), no longer green. A key: the
  idle pulse, wherever it is, gives way at once to 0.5.7's story (pulse, line, prism, rainbow).
- **The beam passes behind the text**: on the play page's header the comet, the pulse and the line are not drawn
  on the engine's name nor on the pixel around its letters.
- The sound is 0.5.7's bit for bit.

## Rick Wright 0.5.7 – 2026-12-05

- **The prisms tell one story** (the play page's header and the browser's centre). Silence: the comet, as before. A
  key: a pulse is born at the left edge and runs to the prism in a fifth of a second, and the line stays behind
  it; when it hits the prism the rainbow grows out. Playing: line and rainbow stay, the rainbow by the level. Let
  go: the rainbow fades (0.45 s), then the line draws back to the left and thins into the comet (0.75 s), which
  goes on from there. A key during the way back: the pulse runs on from where the line is.
- **A heart monitor in silence**: where the rainbow comes out, a faint green trace, mostly flat, with a small
  P-QRS-T now and then (38 to 60 a minute, each a little different); a pen draws it left to right and the old
  trace fades. It is gone the moment a key goes down and comes back when the comet does. Its strip: 72 x 13
  (1.2 ms of SPI; the browser's 90 x 13, 1.6 ms), eight times a second, in silence only.
- The browser: the sounds before and after on one line under the rule (before on the left, after on the right,
  names without numbers); the prism has the freed rows around it.
- VERA VOLUME 119 > 124 and COMF. NUMB 110 > 115 (+2.7 dB each on the A-weighted meter; peaks -3.9 dBFS). The
  other 56 programs sound as 0.5.6's bit for bit.

## Rick Wright 0.5.6 – 2026-12-05

- TIME and SAUCERFUL louder, by their owner's ear, over the bank's peak ceiling: TIME VOLUME 112 > 119 (+3.0 dB on
  the A-weighted meter, sample peak -3.37 dBFS), SAUCERFUL 123 > 127, the top of the range (+1.6 dB, peak
  -3.02 dBFS). The track's output stage rounds their hardest peaks more than before (it is a tanh, it never clips
  hard). The other 56 programs sound as 0.5.5's bit for bit.

## Rick Wright 0.5.5 – 2026-12-05

- **The bank measured with an A-weighted meter** (`anorm.py`: the A curve, 400 ms blocks, the blocks within 20 dB
  of the loudest, energy mean) against WELCOME, under the ceilings as they stand (sample peak -4.91 dBFS, the
  track stage's depth 6 dB held / 9 dB struck). VOLUME moved where those leave room: MAROONED 102, FREE FOUR 77,
  PIGS 108, CLUSTER 1 117, QUICKSILVR 109. Every other program is at a ceiling already or on the target; the
  kits are unchanged. The other 53 programs sound as 0.5.4's bit for bit.
- The browser: the bank's word shown while SELECT turns is in the title's small size; the prism stands four rows
  higher, clear of the rule (its fan strip 132 x 45, 7.9 ms).
- The splash: "BUILT ON OBERVAVE" in the hints' small size.

## Rick Wright 0.5.4 – 2026-12-05

The two prisms (the play page's header, the browser's centre); the audio is 0.5.3's bit for bit.

- **No beam line.** The light is a comet: a bright head with a short tail that fades to nothing, travelling to the
  prism. Ahead of it and behind it the row is black.
- **Nothing sounding: no rainbow at all.** The comet reaches the prism and dies in its middle, round after round.
- **Something sounding:** when the comet arrives the rainbow comes out, its size and spread by the level as before
  (the comet is set just before the prism at the first sound, so this is within a fifth of a second). When the
  sound stops the rainbow shrinks and fades, and the comet goes on alone.
- The strips: the header's comet 459 pixels (0.6 ms of SPI) and the browser's 339 (0.5 ms), every 60 ms; the rays
  (4.2 ms) and the browser's fan (8.3 ms) only while there is sound or its fade. In silence nothing but the comet
  is sent.
- Identity still `FM-1_4305`; the version reads `0.5.4`. Package `rick-wright-0.5.4.fwsc`.

## Rick Wright 0.5.3 – 2026-12-05

The browser's prism in silence; the audio is 0.5.2's bit for bit.

- With nothing sounding the browser's prism has no standing stub of colours any more: as on the play page, the beam's
  bright stretch travels to the prism and a small burst of colours comes out and fades, once per round (1.5 s). With
  a preview sounding the fan grows with the level, as in 0.5.2. The burst is a strip of its own, 32 x 19 = 608
  pixels (0.8 ms of SPI), eight sends per round; the beam and the fan as before.
- Identity still `FM-1_4305`; the version reads `0.5.3`. Package `rick-wright-0.5.3.fwsc`.

## Rick Wright 0.5.2 – 2026-12-05

The effects belong to the program; the preset browser's page redrawn. A factory program played on track A sounds bit
for bit as in 0.5.1.

- **The effects are the program's.** Until now the chorus, echo and reverb were the song's (OberVave's design): one
  set of values kept in the settings, edited through track A's sound, with tracks B-D not sent into them at all - so
  on B, C or D the FX pages moved numbers and nothing was heard. Now:
  - every program has its own echo, reverb and chorus values (they were already bytes of the stored sound: no more
    RAM or flash). The FX pages edit the sound of the track the panel is on and are heard on it at once; the edit
    mark (*) shows; SAVE stores them with the sound, in the user's bank only; loading the program again brings its
    stored effects back, so an edit that was not saved is gone, as for every other knob.
  - the factory's programs all carry the echo (dotted eighth, MIX 24 %) and plate (MIX 30 %) they have been heard
    and balanced with since 0.2, so nothing changes on track A. No program was given a different effect.
  - there is still one chain. Its returns stand at the largest MIX among the four tracks' programs and each track
    is sent in by its own MIX; the echo's time, feedback and tone, the reverb's size, damping and pre-delay and the
    chorus's rate and depth are those of the track the panel is on.
  - the mixer's sends of tracks B-D open once (127) at the first start of 0.5.2: **programs on B-D now sound with
    their effects, as on A** (they were dry). The mixer's SEND rows still scale each track.
  - the DRIVE page (GLO): a track that is not sent into the drive hears nothing of it, so turning a knob there opens
    the track's drive send ("TRACK B: DRIVE SEND ON"; the mixer's SEND DRIVE row closes it). The drive is still the
    song's, not the program's.
  - a start that changed the settings itself (this, or 0.5's move of sounds out of 49-58) now saves them.
- **The preset browser's page**: PRESETS small in the header (a bank just chosen with SELECT still shows large for a
  second); the engine and PREVIEW / LOADED on one line beside the number; the hints on one line at the bottom
  (`PRESETS:SCROLL  SEL:LOAD  SELECT:BANK`, three-quarter font; messages such as TRACK B take that line); and in the
  centre, under the name, the page's ornament: a beam from the left edge into a prism and the spectrum fanned out
  to the rail. It follows the level of the preview (silence: grey beam, a dim stub), a bright stretch runs along the
  beam and a wave of light runs out along the fan. Two strips of its own: the beam 300 pixels (0.4 ms of SPI) every
  60 ms; the fan 6,204 pixels (8.3 ms) at a change of level or five times a second with sound, never closer than
  150 ms. Main loop only.
- **The play page's header**: the beam ends where it enters the prism (the line that went on through and past it is
  gone: right of the prism there are only the rays). In silence there is no standing stub of rays any more: when
  the beam's bright stretch reaches the prism a short burst of small rays comes out and fades, once per round (two
  seconds). With sound the rays grow and spread with the level, as before. The silent burst is nine sends of the
  rays' strip (4.2 ms each) per round.
- Identity still `FM-1_4305`; the version reads `0.5.2`. Package `rick-wright-0.5.2.fwsc`.

## Rick Wright 0.5.1 – 2026-12-05

The preset browser's controls only; the audio is 0.5's bit for bit.

- **SELECT** in the browser jumps to the **first program** of the next / the previous bank (DAWN 1, PRISM 25, BEAT 49,
  USER = its first saved sound; USER is passed over while it is empty). The bank's name stands large in the header
  for a second. It used to keep the place within the bank.
- **ALGORITHM** does nothing in the browser (it moved eight programs at a time). **PRESETS** is one program at a
  time, as before.
- Identity still `FM-1_4305`; the version reads `0.5.1`. Package `rick-wright-0.5.1.fwsc`.

## Rick Wright 0.5 – 2026-12-05

Still a build for one unit. A fourth engine, DRUMS, with a bank of kits; the play page's header redrawn around the
prism. The 48 song programs sound bit for bit as in 0.4 and every control of 0.4 is where it was.

- **DRUMS** (`firmware/src/rw_drums.h`), green: every drum is made on the spot from four parts - a sine with a pitch
  drop and some bite, filtered noise, six detuned squares through a filter (the metal), a click - each with its own
  decay. No samples. Eight voices per track; a drum struck again takes its own voice back, a closed hat cuts the open
  one. Five kits of sixteen drums: **TIME** (a dry kit, rototoms, clocks, bells, an alarm), **SPEAK** (the heartbeat,
  clocks, a till, coins, a hum), **NUMB** (the big slow kit), **SHINE** (brushes, mallets, swells, glass), **ONE**
  (the hard one: sweeps, wind, a reversed cymbal).
  The keys: the FM-1's 27 are the sixteen drums from the lowest key up, then eleven keys of one drum of the kit tuned
  in semitones (-5 .. +5: the rototoms in TIME, a bell in SPEAK, a tom in NUMB and ONE, the glass in SHINE). The map
  repeats every 27 notes, so OCT only moves it and any MIDI note plays something. Keys, the arpeggiator and the
  sequencer all strike them; a key let go changes nothing (a drum rings out).
  The play page: **KIT**, **TUNE** (+-12 semitones), **DECAY** (all the decays, shorter or longer), **TONE** (the
  CUTOFF knob: the middle is the kit as made; lower takes the noise and metal away, higher the tone). Under the
  cards, the drum struck last: its pitch falling, the decays of its three parts, their levels, its name.
  ALGORITHM on the play page now goes STRINGS > LEAD > DRUMS > POLY.
- **BANK 3 / BEAT**, programs 49-58: KIT TIME, KIT SPEAK, KIT NUMB, KIT SHINE, KIT ONE, and five turns of them -
  ROTOTOMS, HEARTBEAT, NUMB BIG, BRUSHES, ONE HEAVY. **The user's bank is now BANK 4 / USER, 59-99 (41 places; it
  was 49-99).** A sound saved in 49-58 with 0.2-0.4 is not lost: at the first start it moves to the first free
  place from 59 up, and a track that was on it follows.
  Their VOLUMEs are measured as the bank's: a groove's sample peak at WELCOME's (-4.9 dBFS), its hardest stroke no
  more than 6 dB into the track's soft stage. A drum kit at that peak is 3-5 LU quieter than a held lead by the
  loudness meter; that is what drums are, not a level left on the table.
- **The play page's header**: the engine's name at three quarters of its size, and the prism with the row to
  itself - a beam comes in at the left edge, runs behind the name, meets the prism and fans out to the right edge.
  Silence: the beam grey, a stub of rays. Sound: the beam cream and brighter with the level, the rays longer and
  wider. A brighter stretch travels along the beam and the rays' ends flicker. Two strips: the beam 435 pixels
  (0.6 ms of SPI) a step, every 60 ms; the fan 3,162 pixels (4.2 ms) at a change of level or, with sound, five
  times a second. All in the main loop.
- Identity `FM-1_4305`, package `rick-wright-0.5.fwsc`.

## Rick Wright 0.4 – 2026-12-05

Still a build for one unit. The panel as the design has it, the sound's own curves on the screen, the prism at work.
No sound changes: the audio is bit for bit 0.3.1's.

- **Curves under the cards** (`firmware/src/rw_curves.h`): the band under the four cards is drawn from the sound's
  actual values and follows the knob. The envelope with its real times and sustain; the filter's response at its
  cutoff, resonance and type (the ladder and the two-pole as the engine computes them); the LFO's wave at its rate
  over a window whose length is written beside it; the glide; the oscillators and their sum; the detune's beat; the
  unison's voices; the strings' 8' + 4' wave and the ensemble's three taps; the drive's transfer curve; the
  arpeggio's steps; the echo's repeats at the tempo with their feedback; the reverb's tail with its damping; the
  chorus's sweep. One strip of 7,680 pixels (10.2 ms of SPI), sent only when a value it shows changed, never in the
  same pass as a card and at most 15 times a second; all of it in the main loop.
- **The prism takes part.** The spectrum rule under the header answers a knob: the segment of the card's colour
  swells, the knob's quarter of it turns cream, the other colours step back, and it fades in half a second (960
  pixels a step). The play page has the prism small in its header: the rays' length and spread follow the output's
  level (1,792 pixels a change, at most ten a second, nothing while the level holds).
- **The panel as designed** (`ui/rick_wright/UI_NOTES.md`):
  - play page: **ALGORITHM = the engine** (STRINGS > LEAD > POLY; an engine left keeps its three knobs for the way
    back); the track A-D moved to **SELECT** there (elsewhere ALGORITHM still picks the track, SELECT the tempo);
  - **FX** steps through ECHO > REVERB > CHORUS only; the drive send's page moved to **GLO** (GLOBAL > CLOCK >
    OUTPUT > SCALE > DRIVE);
  - the effects' cards in the design's order: ECHO = TIME, FEEDBACK, MIX, TONE; REVERB = SIZE, DAMPING, MIX,
    PREDELAY;
  - **ARP** pressed turns the sound's arpeggiator on / off (the mode it had; UP the first time). Held half a second:
    its page. HOLD is SEL on that page (it was ARP pressed again);
  - **OCT** reaches -3 .. +3 (it was +-2).
  What the hardware or the engines cannot do yet, and what stands in: PHASE2C_REPORT.md.
- Identity `FM-1_4304`, package `rick-wright-0.4.fwsc`.

## Rick Wright 0.3.1 – 2026-12-05

Four VOLUMEs, by ear on the unit; nothing else.

- CIRRUS MIN 111 -> 119, OBSCURED 108 -> 116, SAUCERFUL 117 -> 123: by ear they were well under the bank. The meter
  had passed them for two reasons: BS.1770's weighting is flat in the lows where the ear is not (A-weighted they
  stood 6-9 dB under WELCOME), and the pads were measured on chords of four while a single key is 5-6 dB less.
  They are dark sounds under the same peak ceiling as a bright lead, so the rest of the way is not a matter of
  VOLUME: chords of three and more now lean on the track's soft stage.
- HIGH HOPES 109 -> 102: one hard key passed the knee of the track's soft stage (1.4 dB), a chord of four its
  ceiling by 5.6 dB, and a bell shows that at once. Now one key and two hard keys stay under the knee (3 dB to
  spare on one), and a chord of four only touches the ceiling.
- Identity `FM-1_4303` still, version text `0.3.1`, package `rick-wright-0.3.1.fwsc`.

## Rick Wright 0.3 – 2026-12-05

Still a build for one unit, not a release. After the first hour on the real FM-1 with 0.2.

- **One loudness for the bank.** All 48 programs are balanced to program 5 (WELCOME) by measurement: the mean of the
  ITU-R BS.1770 programme loudness and the largest momentary loudness of a phrase of the kind each is made for, with
  no program's peak above WELCOME's. From a spread of 13 dB to under 4; where a sound's peaks would have had to pass
  WELCOME's it stays a little quieter (the list is in PHASE2B_REPORT.md).
- **VOLUME goes further.** 0-100 is what it was; 101-127 now climbs 2/3 dB a step to +18 dB (it stopped at +4).
  A sound saved with VOLUME above 100 in 0.1 or 0.2 is louder now: turn it down once.
- **A soft output stage per track**, before the fader: linear to 3 dB under WELCOME's peaks, a tanh above that ends
  there. A hard chord or a struck note rounds off in it; the output stage and the MASTER's limiter are a safety net.
- **STRINGS sum gently**: the keys' sum x n^-3/8 (about the square root), the count followed fast up and slowly
  down. One key to the whole keyboard is 4-5 dB now, not 14 into the limiter.
- **The browser passes over empty user slots**: it cycles through the 48 factory programs and the user slots that hold
  a saved sound; the counts and the bank knob follow. The save dialog still offers every user slot (EMPTY).
- The splash's subtitle is `RICK WRIGHT · AN FM-1 TRIBUTE` (one constant, `RW_TAGLINE` in `rw_ui.h`); the small font
  gained a middle dot.
- Three sounds retouched for more body against their attack: ON THE RUN, BRICK PT 2, ALLONS-Y.
- Identity `FM-1_4303`, package `rick-wright-0.3.fwsc`.

## Rick Wright 0.2 – 2026-12-05

Still a build for one unit, not a release.

- **The Rick Wright screen** (the design in `ui/rick_wright`, drawn by the firmware): a prism splash; play pages per
  engine (STRINGS: ATTACK, RELEASE, TONE, ENSEMBLE; LEAD: CUTOFF, RESONANCE, GLIDE, DRIVE; POLY: ATTACK, RELEASE,
  CUTOFF, DETUNE) as four value cards with units; EFFECTS pages (ECHO, REVERB, CHORUS, DRIVE) with the three mixes
  always in sight; GLOBAL (MIDI CH, TUNING in Hz, the render meter, the version) and a new CLOCK page (TEMPO, CLICK,
  SYNC); a **preset browser** (PRESETS turned, or SELECT on the play page: the sound under the keys is the one shown;
  SELECT keeps it, HOME brings the old one back; SELECT knob = bank, ALGORITHM = eight at a time) and a **save
  dialog** (SAVE tapped: destination in the user's bank, name; SAVE again stores, HOME cancels). OberVave's panel
  (the 7-segment number, the round knobs, the scope, the voice LEDs) is gone; its sequencer, mixer and MEMORY views
  stay in their layout, in the new colours. MEMORY is now reached from the sequencer (SEQ, then SAVE).
- **The bank is Rick Wright's**: 48 programs in two banks (DAWN, PRISM) on LEAD, STRINGS and the poly voice, named
  after Pink Floyd songs; 49-99 are the user's. No OberVave or VIBE program is left. Pattern 8, until saved over, is
  a two-bar demo of our own.
- **STRINGS plays every held key** (0.1 stopped at twelve): one bank of twelve master phases per track, the keys
  share it. Its keys light the key LEDs.
- Screen strips are sent only when their content changed (a knob turned: one card, 11 ms of SPI); all of it in the
  main loop, never in the audio interrupt.
- Identity `FM-1_4302`, package `rick-wright-0.2.fwsc`. The SMK-37 build is switched off (`#error`): its panel code
  was not brought over to the new screen.

## Rick Wright 0.1 – 2026-12-05

The fork's first build (from OberVave 3.6.1, below): a measurement build for one unit, not a release.

- **Engines:** each track's sound has an ENGINE (EDIT's first page): CLASSIC (OberVave's voice), LEAD (mono, three
  oscillators, ladder, glide, feedback) and STRINGS (divide-down string ensemble, 12 keys a track, ensemble chorus).
  Programs 1 SHINE ON, 2 US & THEM, 3 ANY COLOUR, 4 ECHOES.
- **Render meter** on GLOBAL: NOW / AVG / MAX (2 s) / PEAK in us and percent of the block, MISS, LATE, the whole
  interrupt's maximum. SELECT resets it.
- Identity `FM-1_4301`, package `rick-wright-0.1.fwsc`; new storage tags (OberVave's stored programs, patterns and
  settings are not read). The update loader is OberVave 3.6.1's, byte for byte.

---

OberVave for the M-VAVE FM-1 (and, as a beta, the M-Vave SMK-37). Newest first. Each release is on
[GitHub](https://github.com/zvenson/obervave/releases) and on [the Firmware Hub](https://thefirmwarehub.com/firmware/obervave/).

## 3.6.1 – 2026-12-03

- **Recording keeps the first note:** a key pressed a little before the 1 was only heard, not recorded – during the
  count-in (CLICK = COUNT-IN) and while a track waits for its bar (RECORDS ON THE BAR). Now a key up to a sixteenth
  (200 ms at most) before the 1 is the 1's note, with its length. Earlier than that it only sounds, as before, so a
  pickup you mean stays out of the 1.
- A note right on the bar a track starts recording on could be lost while the screen was drawing. Fixed.
- Identity `FM-1_9536`; SMK-37 `_9536`.

## 3.6 – 2026-12-03

- **Every note a chord:** GLO now has a third page, SCALE (GLOBAL → OUTPUT → SCALE), as on the VIBE FM: KEY, SCALE
  (major, minor, dorian, phrygian, mixolydian, harmonic minor, penta major / minor, blues), CHORD and TUNING.
  CHORD makes every key and every MIDI note play a chord: SCALE (the triad of the key's scale on that note, so C major
  gives C Dm Em F G Am Bdim; a note outside the scale takes the scale's note below), SCALE 7 (its seventh chord),
  MAJOR, MINOR, SUS4 or POWER. The chord goes in as notes struck together, so the arpeggiator arpeggiates it and REC
  and step entry write the whole chord.
- **Microtonal tunings** (asked for by a user): TUNING sets the pitch of every key – EQUAL (as always), JUST,
  PYTHAG, MEANTONE, WERCKM III and RAST (maqam: the third and the seventh a quarter tone flat), all relative to KEY;
  or 19-EDO, 24-EDO (quarter tones) and 31-EDO, where each key is one step and KEY's note around middle C stays put.
  The whole synth is tuned, the sequencer and the arp too.
- The settings from 3.5 are kept.
- The same on OberVave for the VIBE FM (F6 → SCALE): PLAY becomes CHORD and works for every note (MIDI, K1–K6, the
  pads), TUNING is new there too; PADS moved to ENTER on that page.
- Identity `FM-1_9536`; SMK-37 `_9536`.

## 3.5.5 – 2026-11-27

- **The newer FM-1s' screen:** on the units with the FM-1 / M-VAVE logo under the screen (most with the UC25HQ80 flash,
  0xB36014) the colours came out washed out, without reds, or the screen stayed blank. OberVave now sends the display
  M-VAVE's own settings, in M-VAVE's order (supplies, VCOM, 60 Hz, both gamma curves …) instead of leaving them at the
  panel's defaults. The first FM-1s look as before. As in Dinghy 0.6.1, after Jake Handy's h1 –
  [why and how](https://github.com/zvenson/dinghy/blob/main/docs/NEWER-FM1-SCREEN.md). Confirmed on a newer FM-1 with Dinghy 0.6.1's
  identical setup.
- Identity `FM-1_9535` (as 3.5); SMK-37 `_9535`.

## 3.5.4 – 2026-11-24

- **Stays in sync while you browse the pages:** with an external MIDI clock, switching pages (SEQ, MIXER, FX ...)
  pulled the sequencer off the master's beat. A page change redraws the whole screen, and OberVave only looked at the
  clock once the drawing was done, so the ticks arrived late and bunched up. Clock, START, CONTINUE and STOP are now
  taken the moment they arrive (USB and the TRS jack), whatever the screen is doing (#46, thanks dmochen).
- The same fix for OberVave on the VIBE FM (in its runtime) and in the Web Player.
- Identity `FM-1_9535` (as 3.5); SMK-37 `_9535`.

## 3.5.3 – 2026-11-23

- **Smooth pitch bend:** the bend now glides over a few milliseconds instead of jumping to each new value. A wheel
  only reports in steps (most MIDI keyboards send 128, the SMK-37's wheel about a hundred a side), and with a wider
  BEND range each one was an audible step; now it is one sweep. The glide lags the wheel by about 6 ms. Noticed on
  the SMK-37 – thank you!
- **SMK-37 (beta):** the first SMK-37 packages since 3.3-beta, so they bring 3.5's MEMORY page, the backup, the
  MASTER fix (3.5.1) and the locked MIDI clock (3.5.2) to the SMK-37 Pro, Elite and MKE-P37 as well.
- Identity `FM-1_9535` (as 3.5); SMK-37 `_9535`.

## 3.5.2 – 2026-11-13

- **Locked to an external MIDI clock:** with a master that sends START and clock (SYNC AUTO), the sequencer, the
  tracks and the arp now stay on the master's beat for good. Before, the clock only set the tempo and the beat slowly
  slid away (up to half a second in five minutes). Each quarter is now gently nudged back onto the master's (at most
  ~3 %, inaudible); a tempo change takes effect on the next beat, and the tempo is there after one quarter instead of
  four, so a master that starts its clock with PLAY leads from the second beat. Without a START (the clock running,
  OberVave started with its own PLAY) it follows the tempo as before. Written and tested on an FM-1 by adub671
  ([#25](https://github.com/zvenson/obervave/pull/25)), reported by dmochen and others
  ([#10](https://github.com/zvenson/obervave/issues/10), [#17](https://github.com/zvenson/obervave/issues/17)) –
  thank you!
- Identity `FM-1_9535` (as 3.5).

## 3.5.1 – 2026-11-13

- **MASTER works again:** VOLUME, DJ FILTER, DRIVE and COMP on the mixer's MASTER row now change the sound as you turn
  them – before, they only took effect with the next pattern change. Reported by dmochen
  ([#19](https://github.com/zvenson/obervave/issues/19)) – thank you!
- The browser simulator has the same fix.
- Identity `FM-1_9535` (as 3.5).

## 3.5 – 2026-11-12

- **Saving made simple: MEMORY.** SAVE opens one page with the 8 memory slots. A slot holds everything: the steps of
  all four tracks, their four sounds, the mixer, the effects and MASTER. KNOB 1 (or PRESETS) picks the slot, KNOB 2
  (or SELECT) the action, SAVE does it: **SAVE**, **LOAD**, **COPY**, **PASTE**, **INIT** and **SOUND** (the chosen
  track's sound into one of the 99 programs). SAVE, SAVE saves what you hear into its slot.
- **No auto-save any more.** What you play is a working copy of the slot loaded last; a `*` shows changes not saved
  yet. LOAD the same slot again and you are back to how it was saved. Anything that would throw changes away, or
  overwrite another slot, asks once more. Changing patterns with unsaved changes warns first. (Global settings such
  as tempo and MIDI channel still keep themselves.) Thanks to the player on the hub who asked for exactly this.
- Gone: SAVE held + keys 1-8 (go / copy), SAVE PATTERN?, the PATTERNS view, the program "save as". SAVE held + SELECT
  still dices a new sound.
- **Backup:** programs, patterns and settings to a file on your computer and back, from the browser:
  [thefirmwarehub.com/tools/obervave-backup](https://thefirmwarehub.com/tools/obervave-backup/). Asked for by
  dmochen ([#15](https://github.com/zvenson/obervave/issues/15)).
- **VIBE LINK:** the FM-1 as a controller for the VIBE FM from inside OberVave (OUTPUT page, SELECT pressed: OFF / ON /
  CONTROL). ON: OberVave plays on and its knobs, buttons and keys also go to the VIBE; CONTROL: only the controller
  (OCT- and OCT+ held: back).
- Identity `FM-1_9535`.

## 3.3.2 – 2026-11-02

- OberVave's screen, live and as big as you like, on a computer or phone with
  [FM-1 Mirror](https://github.com/pfkellogg/fm1-mirror) by Patrick F. Kellogg. Sent only while FM-1 Mirror asks for it.

## 3.3.1 – 2026-11-02

- Newer FM-1s carry another flash chip (UC25HQ80): OberVave saved to RAM only on them and refused updates. Fixed
  (thanks to Paul Nederhoed).

## 3.3 – 2026-10-31

- Fatter: **LP 24 is a real four-pole ladder** with the resonance around all four stages and a soft stage in the loop,
  so the resonance compresses instead of thinning and the bass stays.
- No hard clipping in a voice any more: the oscillator mix and the filter output go through soft stages; DRIVE goes from
  warm to fuzz. VINTAGE moves the cutoff too, each voice on its own.
- VOICE (mode, unison, detune, glide) is under EDIT after OSC 2; GLO is GLOBAL / OUTPUT.

## 3.0.1 – 2026-10-23

- Its own identity `FM-1_9530` (3.0 shared one with other firmwares, so the hub could not tell them apart).

## 3.0 – 2026-10-23

- **Four tracks** A-D on the eight voices, each its own sound, arpeggiator and sequence.
- A **mixer** (level, pan, sends to chorus, delay, reverb and drive, mute, solo, meters), **DRIVE** and a **MASTER**
  (DJ filter, drive, compressor, limiter).
- Tracks start and stop on the bar, like clips; every pattern keeps its own sounds and mix.
- Recording with a quantise per track, nudge, legato, arp takes and recorded knob moves; SYNC AUTO / INTERNAL.
- 1.5's programs, settings and patterns come over on the first start.

## 1.5.3 – 2026-10-19

- The update loader shows what it does, in the Firmware Hub's look (the idea from Skiff).

## 1.5.2 – 2026-10-19

- The FM-1's **TRS MIDI IN** jack works (through a TRS-to-DIN adapter, type A or B); the keys send on the set MIDI channel.

## 1.5.1 – 2026-10-18

- 1.5, built and signed by GitHub Actions.

## 1.5 – 2026-10-16

- 99 programs: 64 factory sounds (33-64 new), save a sound into any slot.

## 1.4.3 – 2026-10-16

- HOLD per sound: track A's and B's arpeggiators latch on their own.

## 1.4.2 – 2026-10-16

- Notes stay in time while the screen redraws (chords and CC streams no longer stumble).

## 1.4.1 – 2026-10-16

- Each sound its own arpeggiator.

## 1.4 – 2026-10-16

- Two sounds: track B can play its own program; the TRACKS view.

## 1.3.1 – 2026-10-15

- The sequencer coloured by track (A blue, B orange).

## 1.3 – 2026-10-15

- The sequencer on the full screen; patterns switched on the loop's end.

## 1.2.1 – 2026-10-13

- Held function buttons take the knobs on the GLOBAL page too.

## 1.2 – 2026-10-13

- The step sequencer (two tracks, 256 steps, chords, ratchets, chance), the click, USB-MIDI out fixed.

## 1.1 – 2026-10-13

- The first release: 8 voices, two oscillators with sync and cross-mod, 12 / 24 dB filter with the SEM-style morph,
  two envelopes, LFO, arpeggiator, chorus, delay, plate reverb, 32 programs. Do not install it: its USB-MIDI out is
  broken (1.2 fixed it).
