# Changelog

## 0.5.0

Identity `FM-1_482000500`. The first release of the Robert-K fork, from github.com/Robert-K/h1, on its own
identity: upstream h1 is `FM-1_481`. It installs over upstream h1 and over any other firmware.

Saved states and loops from 0.4.0 load as they were; every new setting starts as before, but KEY VEL, which
starts on TOUCH. A new h1 (or an empty slot) starts with BARS on FREE.

**FX, each instrument's own** (#61)
- ECHO and SPACE are how much of an instrument goes to the one echo and the one reverb everything shares, and
  TONE is over the instrument's own sound. A layer keeps its instrument's FX when another is in hand, so a
  drum layer keeps its echo under a dry lead, and turning the lead's ECHO up leaves the drums' alone. The
  repeats and the room are those of the largest ECHO and SPACE playing. TIME is the same for everyone: a state
  or a loop saved before takes the TIME of the instrument that was in hand. TONE is on each instrument's stem.
- PLAY's FX (EACH or ALL) is gone: what ALL was for is how FX works now.

**MIDI clock** (PLAY's CLOCK, where FX was)
- **IN**: the loop, the steps, the arpeggiator, the metronome and ECHO's TIME follow a clock from USB or the
  TRS jack, and its start, continue and stop. With no clock for a third of a second, h1's own tempo again.
- **OUT**: h1's tempo as a clock over USB, with a start and a stop as the sequencer starts and stops, each
  pulse sent within a millisecond of its time. The notes go the same way, at their time between the pulses,
  instead of at the render up to 5.8 ms early.
- A **continue** starts the loop or the steps where the song position (F2, over USB) says, or with none where
  the stop left them; a start, from the top.

**BARS FREE**
- SEQ's BARS goes below 1 to FREE, where it starts: REC arms, the first note starts the take, and REC again ends it at the
  nearest bar line (one bar at least). Pressed late, what was played after the line is the loop's start;
  pressed early, the take records on up to the line. PLAY ends it the same way, stopped. The screen counts its
  bars. A FREE take over a loop runs from the bar of its first note to REC, at the nearest length that fits the
  loop: shorter, it repeats over it (2 bars four times over 8); longer, the loop repeats under it (8 bars over
  a 4-bar loop).

**LFO SYNC** (hold LFO): RATE as a note length, 8 bars down to 1/32 with dotted and triplets, at the tempo or an
outside clock's, from the top as the loop or the pattern starts. Switching takes RATE to the nearest speed, so the
sound goes on as it was. Saved with the instrument and with each layer.

**LFO KEY** (hold LFO again, after SYNC): RATE in Hz as FREE, and each note played with none of the instrument's
held starts the LFO from the top. Legato notes leave it going. A layer's notes start its own LFO. The page's mark
has a bar at the start a note sends it back to.

**Hold REC takes the last layer back**: with LAYERS on, holding REC clears the newest layer of the instrument
in hand, and each hold after the one before it (`LAYER 3 CLEARED`), the other instruments' left. Held on to three
seconds it still asks `TAP REC: CLEAR ALL`. Without LAYERS, the lot, as before. Held on the first take, with no other
layer, the take is let go and everything stops, as on an empty loop.

**PLAY on an armed take** (LAYERS): REC then PLAY starts the take at once, with the loop playing under it if
there is one, instead of disarming.

**The layer view stays**: hold PLAY a little longer and the view's corners are marked: it is pinned, and stays
when PLAY is let go, so a layer's volume is a key and SELECT, with the FM-1 in both hands. A tap of PLAY still
stops and starts; hold it again, or press any other button, and the view closes.

**SONG's parts their own length**: each layer keeps the length of its take, and a part plays as long as the
longest layer it lets be heard, the shorter ones repeating under it: a part of a 2-bar drum layer is 2 bars,
though the loop is 16. Recording over the song, the loop runs its whole length. A loop saved before keeps its
parts the loop's length. With CLOCK IN, a song position lands in the part it falls in.

**The LFO page** draws its LFO right of the title: a cycle of SHAPE, as tall as DEPTH, and a dot riding it where
the LFO is now, at its RATE.

**Tap tempo**: hold EDIT and tap the first key. While EDIT is held the tempo shows under the volume ring
(`120 BPM`), flashing on the beat as an instrument's name does when it comes up, and the first key pulses with
it. TEMPO follows from the second tap: the last four taps' average, a pause of two seconds starting a new count.
The beat now runs from the loop's start, so the pulse (and ARP's light) falls on the loop's beats.

**The beat's lights** pulse together, softly, brightest on the beat: REC while a take is armed (and the screen's
dot), ARP while the arpeggiator is on, and the dot of the layer being recorded.

**The battery**: hold HOME (which still silences everything) and the white keys show the charge, lighting from
the left: four keys a bar, and on USB power a light sweeping across them with a fading tail. Letting go of HOME
ends it. It shows once at start too. On the
last bar, a `BATTERY LOW` toast, again every five minutes.

**Save slots**: eight copies of everything, on the first eight white keys. A slot holds the loop and its song (the
steps, the layers, SONG's parts) and every setting: each instrument's knobs and its FX, ENV, LFO and ARP pages, and
the KEYS, GLOBAL, SEQ, PLAY, MIDI and SETUP pages. SAVE + a key stores, stopped only (`SAVED 3`, `STOP TO SAVE`); SEL +
a key loads in place of everything, playing on if the loop played (`LOADED 3`), and an empty slot starts from
scratch, the loop empty and every setting as new (`INIT 3`); SAVE + REC + a key clears (`CLEARED 3`, stopped only).
What changes after a load stays out of the slot until it is stored again. Holding SAVE or SEL a moment shows the slots in a view like the layer view's (`SAVE`, `LOAD`, `CLEAR`) and on
their keys: used ones lit, empty ones glowing, the rest dark. Let go, the keys are as before at once. Each slot's
card has a dot for each of its layers (muted ones dim). The slot last loaded or stored pulses, its key and its number on
the card. A soloed layer's key in the layer view pulses the same way.
- The resets move from SAVE to **ENV** (hold: the algorithm, two seconds the instrument, four everything).
- A tap of SAVE still saves the settings at once (`SAVED`).
- SEL and ENV open their pages as they come up, as LFO, GLO and SEQ do.

**Room in the flash**: the code that runs from RAM is stored packed and unpacked at start (fm1-base's
boot_pack), giving back about 34 KB of the app's flash, which was nearly full.

**Faster while a loop plays**: the pictures keep up better over a busy loop, and the sound is the same to the bit.
Over a six-instrument loop PLUNK went from 14 to 19 frames a second, COZY from 28 to 34, LAVA from 34 to about 40,
and the other heavy screens up by a tenth to a fifth. An ellipse now works out only the pixels near its edge and
fills its inside in one run (PLUNK's drum and rings most of all), the reverb's two sides are made on the two cores
at once, and each instrument goes into the mix and the FX four samples at a time.

**Velocity from the keys** (#82, #47)
- KEY VEL on the PLAY page has a new first setting, **TOUCH**, and starts on it: the FM-1's own keys play as hard
  as they are pressed, read from the keys with no change to the hardware (fm1-base's lib/touch). The top row's
  seven keys give their velocity too. A state saved with KEY VEL at 127 comes up on TOUCH (0.4.0 saved 127 as
  "not set"); turn KEY VEL to 127 for every note at full again.

## 0.4.0

Identity `FM-1_481000400`. What the GitHub issues and Reddit asked for most, USB audio stems, and the
fixes since 0.3.2 (0.3.3 was never released: it is all here). Saved states and loops from 0.3.x load as
they were; every new setting starts as before.

**Loops**
- A take can be shorter or longer than the loop (#69). With LAYERS on and a loop recorded, BARS on the SEQ page
  is the next take's length. Longer than the loop: the loop repeats itself out to it first, so a 2-bar drum
  take is under the 8-bar chords you record next. Shorter: the take closes itself once it is that long and
  repeats over the whole loop, so a 2-bar drum pattern goes under a 16-bar melody without playing it eight
  times.
- **SONG**: parts made of the layers, played one after another. In the layer view (PLAY held), mute the layers
  a part should leave out and press OCT+: that is a part. Make as many as 16, then press EDIT to turn the song
  on. The loop plays one part a pass, the next as it comes round, and the last goes back to the first. OCT-
  takes the last part off. The view's title says `SONG 2/4` while it plays. With the song on, the part says
  what is heard (a solo still wins); a layer recorded after the parts were made plays in all of them. The
  parts are saved with the loop, and CLEAR ALL clears them. In STEP the same, a part a time round the pattern.

**A new PLAY page** (after SETUP, with SELECT)
- **FX**: EACH (as before) or ALL. ALL gives every instrument the FX of the one in hand, and a change on the FX
  page goes to all of them, so a change of instrument (or a layer on another) no longer changes the echo or the
  space.
- **MAX VOL**: a cap on MASTER, from 100% down to 20%. MASTER all the way up then gives what it gave at that
  place, so the FM-1 can be handed to someone without it getting loud.
- **KEY VEL**: the velocity the FM-1's own keys play at: 127 as before, or down to 32, so they sit with an
  external keyboard's softer notes.
- **TRANSP**: the panel's keys up or down to 12 semitones. Scale and root stay on the keys you play, so a shape
  you know (C minor, say) plays in another key.

**Lights**
- SETUP's LEDS has a third setting, **SCALE**: the keys in the KEYS page's scale are lit (the roots, on
  CHROM), a played one goes dark, and the sequencer's steps stay off the keys.

**Fixes to loops and layers**
- A deleted loop no longer comes back (#71). The loop h1 kept before 0.3.0 was never emptied, and came back
  whenever the loop's own space held none (another firmware had it, say). It is emptied now, once the loop
  is safely in its new place.
- CLEAR ALL clears the layers too (#55, #71): the layer view shows only what is recorded, and a solo left on a
  cleared layer no longer silences the takes after it.
- The steps and the layers are saved with the loop, while it plays (#39, #71). They were saved only once
  nothing sounded, so a pattern written, or a layer recorded, while the loop or the steps played could be gone
  after a power-off, and the layer view could miss layers that still played. A loop saved by 0.3.2 whose
  layers were lost gets them back, at full and heard.
- With SNAP on, the arpeggiator's notes go into the loop on its own RATE (#49). They were snapped to 1/16,
  which broke triplets and 1/32s.

**USB audio stems**
- The USB audio input has ten channels: the mix on 1 and 2 as before, and four stereo stems on 3 to 10. The
  instruments of the loop's layers, in the layer view's order, get a stem each (the instrument in hand the
  next free one), and the fourth carries the rest. Stems are dry: ECHO, SPACE and TONE are on the mix only.
  A DAW sees one track per channel; `tools/h1_stems.py` splits a ten-channel recording into stereo files.

## 0.3.2

Identity `FM-1_481000302`.

**Screen**
- The frame rate is back on FM-1s with the newer flash chip. 0.3.1 sent the picture to the screen at 12 MHz
  on those units, against 60 on the others, and a busy picture took three times as long to send. SCREEN's
  AUTO is now the fast clock on every unit. If a screen shows noise or wrong colours, set SCREEN to SAFE on
  the SETUP page.

## 0.3.1

Identity `FM-1_481000301`. Fixes from the GitHub issues and Discord since 0.3.0, the layer view, MIDI extras
and a loop you can take out as a MIDI file. Saved states and loops from 0.3.0 load as they were; every new
setting starts off, so nothing changes until you turn it on.

**Screen**
- FM-1s from the newer production run have a different screen, and h1 showed it in the wrong colours. h1 now
  sends the screen the same setup the stock firmware does, at start, and runs the newer screen at a slower,
  safe clock. Older units look as before. **SCREEN** on the SETUP page picks the clock: AUTO (the default,
  by unit), FAST, or SAFE if a screen still shows noise. (0.3.2 makes AUTO the fast clock on every unit.)

**Crackles and dropouts**
- No more crackle at the start (#64), and no more dropouts with the key lights flickering (#58). Both came
  from flash erases, which stall the sound while they run. The loop's space is now erased a sector at a time,
  and only while nothing sounds, and the instrument in hand and its knobs save once nothing sounds (or
  after half a minute at most, or at once on SAVE).
- No more loud crackle after three or four looped instruments (#66). That was the sound taking longer than it
  has. When the sound runs out of time for a while, h1 now plays fewer voices at once, lets go of releasing
  notes faster, and gives the voices back once there is room. Nothing changes until the load is high.

**Fixes**
- A note no longer sticks after turning the arpeggiator off with keys held (#56).
- Layers of the same instrument are independent (#55, #52): a layer's note starts on that layer's own
  knobs, so turning TILT's BOUNCE (or any instrument's knobs) after a take no longer changes the drums
  already recorded. LAYERS on or off, the take keeps what it was recorded with.
- A USB-MIDI keyboard on USB host no longer says NOT MIDI when it is one (#54). fm1-base's host now waits for
  slow keyboards and reads every MIDI endpoint.
- USB audio: the FM-1 now gives the computer a serial number of its own (from its chip). Without one, a
  computer (macOS in particular) can go on treating it as whatever firmware was last on that USB port, and
  not see its audio input.
- EDIT on a settings page goes back to the home screen with the knob strip up (#49). The step lights show
  the pattern only on the SEQ page or while writing steps, unless LEDS on the SETUP page says SEQ.
- ORBIT's UFO now needs a key held for twenty seconds, and comes once in ten minutes at most (#62).

**Layer view**
- With LAYERS on, hold PLAY: the sixteen white keys are the sixteen layers, lit where a layer is heard (a soloed one
  blinks). Tap a
  key to mute or unmute that layer. Hold a key to hear only that layer (solo); hold it again for all of
  them. Hold a key and turn SELECT for that layer's volume. Hold a key and press REC to clear that layer.
  Mutes, solo and volumes are saved with the loop.
- With LAYERS on and the sequencer running, PLAY stops it on a quick tap with nothing else touched, so
  holding it for the layer view never stops the loop.

**MIDI**
- A new MIDI page (after SEQ, with SELECT): **CHAN** (ALL, or 1 to 16, in and out), **BEND** (OFF, 2 or 12
  semitones), **WHEEL** (the mod wheel deepens the live modulation) and **PEDAL** (a sustain pedal on
  CC 64). All off by default.
- KEYS' HOLD has a third setting, **ARP**: the keys latch only while the arpeggiator is on.
- MIDI out goes on CHAN's channel (channel 1 when it is ALL).
- The loop can be taken out as a MIDI file: a computer asks for it over USB-MIDI with a SysEx message and h1
  sends the loop back, one layer a track. `tools/h1_loop_mid.py` turns what comes back into a `.mid` file.
  SysEx, because it needs nothing new on the device (no USB storage) and works on any computer that talks
  MIDI.

**Sound**
- URCHIN, COZY's TINE and REED, and TURBO are brighter the harder they are played, as the other FM
  instruments are.
- LAVA's high notes fold less, so they no longer turn harsh and gritty.
- ORBIT's pulse and HAUNT's choir no longer jump at the end of each swell; HAUNT's bells and KNOT no
  longer alias on high notes.

**Setup**
- A new SETUP page (after MIDI): **ANIM** (OFF shows the instrument's name and algorithm instead of its
  picture), **EGGS** (OFF turns off everything hidden in the pictures), **SCREEN** (see above) and
  **LEDS**.
- Holding REC for three seconds to clear everything now asks first: the screen says `TAP REC: CLEAR ALL`,
  and only a tap of REC within three seconds clears it. Any other button keeps everything.

## 0.3.0

Identity `FM-1_481000300`. Two drum machines, and the fixes from the GitHub issues so far.

**Instruments**
- **TILT** (the fifteenth): electronic drum kits, 8-bit first, on a pinball table that is a drum kit. The
  kick is the flippers, the snare and toms the bumpers, the crash fires the plunger. Knobs TUNE, DECAY,
  BOUNCE, BITS.
- **PLUNK** (the sixteenth): drum kits of recorded hits (gong, bells, darbuka, congas, timpani, anvil) on a
  steel tongue drum in a garden in the rain. Knobs TUNE, DECAY, WIND, STORM.
- A few of the pictures hide something for whoever plays them a certain way, some with a sound of their own.

**USB**
- Hold OCT− and OCT+ for a second: the USB port plays host to a USB-MIDI keyboard (#23), which needs its own
  power or a powered hub. The screen and the screen reader name it when it connects. Hold again to go back
  to the computer. Never saved: every start is a USB device.

**Room**
- fm1-base's system fonts (the update, crash and safe-mode screens) are stored trimmed and compressed:
  the same pixels in far less flash, which makes room for new instruments. Text on those screens draws a
  little slower.

**Loop**
- Takes layered on the loop no longer go missing. The loop held 384 events (a press and a release a note),
  across every layer, and quietly dropped whatever came after: three light layers on eight bars filled it
  and the fourth was lost. It now holds 2,048 (1,024 notes), a note never goes in without room for its
  release, and when the loop is full the screen says **LOOP FULL** instead of dropping notes in silence.
- BARS goes up to **128** (1, 2, 4, 8, 16, 32, 64, 128). The bound on a loop is now its notes, not its bars:
  1,024 notes across all layers, so 128 bars holds eight notes a bar.
- A loop that is still playing is kept through a power-off (#39). It used to be saved only once it had been
  stopped with PLAY, because a save erases flash and that stalls the sound; a loop left playing was lost.
  It now goes into flash erased ahead of time (at start, or while nothing sounds), a little at a time while it
  plays, so nothing is heard. A power-off in the middle of a save leaves the loop before it.
  Saves go one after another into the space set aside, so a loop left playing has room for dozens of
  takes before it next stops; a big loop (over about 600 notes) has room for three. Once it stops, the
  space is cleared again.
  The instrument in hand and its knobs are saved once nothing sounds, as before.

**Sound**
- LAVA has a ninth algorithm, **HOOVER** (#24): two PWM saws (a saw plus a copy of it swept along, the old
  Juno trick) a little apart, a swoop up into every note, and a light fold. FOLD sets how far the sweep goes
  and LEAN how far apart the two saws are. Its lamp turns into a whirl that twists harder the further it
  sweeps. Every other instrument keeps eight.
- The saved state is version 9 and a saved loop version 2, so a recorded note can name a ninth algorithm.
  Version 9 has room for sixteen instruments and says how many it was saved with, so instruments added
  later come up as new without another change of format.
  States and loops saved by 0.2.2 load as they were; an older firmware refuses a version 9 state and
  starts fresh.
- EDIT + MASTER no longer turns everything else up (#38). While MASTER was the instrument's volume,
  everything's volume was held at a level worked out on a different curve from the knob's, so the other
  instruments and the loop's layers jumped louder (at half way, by about 12 dB) until the knob came back
  through it. The held volume is now the knob's own, and it is held from the moment EDIT goes down, so a
  nudge too small to count does not move it either.
- BARD's drone no longer cuts out when the playing stops. It went within about a tenth of a second of the
  last note dying away; it now holds for a little over a second (a rest between phrases keeps it going)
  and then dies away over a few seconds, the way a wheel runs down or a bag empties.
- ECHO no longer turns grainy the longer the unit is on (#31). Its read position was worked out in a
  float from a counter that never stops, so after about 13 minutes it lost the fraction of a sample,
  then whole samples, and only a restart brought it back. It now sounds the same after hours as at
  start.

**Name**
- h1 is also called handy-1. Listings read handy-1 (h1): `firmware.json` takes its name from a new
  `title` in `app/fm1.toml`. The id, the package's file names and the USB name stay `h1`.

## 0.2.2

Identity `FM-1_481000202`. From the first round of feedback after the launch.

**Sound**
- No more crackle or fuzz on loud chords. Six keys at once on most instruments came to two to five
  times full scale, and the soft clip at the end bent every peak. A limiter with 0.7 ms of look-ahead
  now holds the mix under that point and lets go over about 100 ms; a note or two at an ordinary level
  goes through untouched. Loud chords are a little quieter than before, and clean.
- A voice taken over while it still sounds (fast runs on eight voices) no longer jumps: the new note
  starts where the old one was.
- COZY's DUST pops are half as loud. They were the loudest thing in the mix.

**Velocity**
- Notes from a MIDI keyboard (USB or TRS) play at their velocity: about 20 dB from the softest to the
  hardest, and darker the softer they are. The FM-1's own keys play at full, as before.
- The loop and the step sequencer record the velocity and play it back.

**Layers**
- LAYERS is on by default, and comes on with the update. Record a loop, change instrument, press REC
  and play over it: that is a new layer. SEQ + REC still turns it off.
- Each layer keeps its own settings: the instrument, the algorithm, the four knobs, ENV and LFO, as
  they were when its take ended. Record a bass on COZY, turn the same COZY into a pad and record over
  it: the bass stays a bass. (The effects are still one chain, following the instrument in hand.)
- The screen says so: changing instrument over a loop shows `REC: NEW LAYER`, a take shows
  `LAYER 2`, `LAYER 3`, and a dot for each layer sits by the loop's progress line.

**The loop survives a power-off**
- The loop and its layers are saved to flash once the loop is stopped and nothing sounds (stop it with
  PLAY), and come back after a restart. They go in a sector pair of their own (0xDE000) through the
  platform's storage, which knows both flash chips (P25Q80 and UC25HQ80); the boot loader and the
  panel's calibration are not touched.

**USB audio and MIDI out**
- The FM-1 is a USB audio input beside its USB MIDI: a computer or a phone records it straight off the
  cable, at MASTER.
- MIDI out over USB: the keys, the arpeggiator and the sequencer's notes on channel 1, and CC 20-23 as
  the four knobs turn. Notes and an all-notes-off (CC 123) that came in over MIDI are not sent back.
  (The FM-1's TRS jack is an input only, so there is no MIDI out there.)

**Under the hood**
- Saved state version 8. A 0.2.0 or 0.2.1 state (version 6) loads as it was, with LAYERS turned on. A
  0.2.1 or older firmware does not read a version 8 state: going back loses the settings.

## 0.2.1

EDIT held and MASTER: the instrument's volume, and MASTER waits for the knob to come back. The CC0
recordings named in fmhub.json.

## 0.2.0

The graphics pass, BARD and TWANG on CC0 recordings, and each instrument's own volume (EDIT held and
SELECT).

## 0.1.0

The first release: fourteen instruments, the loop recorder and step sequencer, LAYERS, the
arpeggiator and the metronome.
