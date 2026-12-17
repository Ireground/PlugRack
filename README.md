# PlugRack

A plugin host you wire like Bitwig's The Grid. Load your own VST3s as boxes, then drag wires from outputs to inputs. Everything is stereo.

Built for split delays: run a delay 100 % wet, split its echoes into left and right, give each side its own effects, and mix the dry signal back in.

## Getting started
1. Put PlugRack on a track.
2. Click **Templates → Split echoes L/R**. You get empty slots named *Delay (100% wet)*, *Left FX* and *Right FX*, plus a *Dry* gain. The wires are already set to left only and right only.
3. Double-click a slot to load a plugin into it. Set your delay to 100 % wet. Turn the *Dry* knob to taste.

## Wiring
- **Drag from an output pin** (right side of a box) **to an input pin** (left side) to connect.
- Like Bitwig, every wire gets its own pin, and each input and output always has one free pin at the end. One output can feed many inputs, and wires plugged into the same input are added together.
- **Drag the end of any wire** (on either side) to re-plug it somewhere else, or drop it on empty space to remove it. Its level is kept when you re-plug it.
- **Drop a wire on empty space** to add a new box that's already connected.
- **Two dots on the wire under the mouse:** the red one is its level (drag up or down), the pink one is its pan (drag left or right). Double-click resets them. Wires glow when audio flows through them.
- **Pan works as a balance:** fully left lets only the left channel through, fully right only the right one. Nothing is folded into the other side.
- **Swap wires:** drag a wire's end onto another wire's pin on the same input or output and they change places. **Untangle its wires** (right-click a box) or **Untangle all wires** (right-click the board) puts them in the order of the boxes they go to.
- **Right-click a wire → Split into left + right** makes a left-only and a right-only wire in one go. No Split and Join boxes needed.
- **One wire carries left and right together.** You never need two wires to keep a stereo sound stereo. If you do plug a second wire between the same two pins, the two become a pair: one left only, one right only (same sound).
- **Both, Left or Right:** rest the mouse on a free pin and the three choices open beside it. Drag from the one you want. When you bring the wire to another pin, the same three open inside that box: let go on one, or let go on the pin itself to stay on the same side (a Left wire arrives on the left, a normal one on Both). You can cross sides, for example a Left output into a Right input (ping-pong). The wire shows a small **L** or **R** at an end that isn't Both. Left or Right into Both puts that side in the centre. Both into one side mixes the two together first. You can change it later by right-clicking the wire.
- **Hover over a wire** to see its left and right levels. Audio In and Audio Out always show theirs. A plugin that only works in mono gets a **MONO** label.
- **Drop a box on a wire** to insert it: the wire lights up while you hold the box over it, and it connects only when you let go. The box must not have any wires yet. On a left-only or right-only wire, the wire after the box stays on the same side. You can also right-click a wire → **Insert here**.
- **Drop a box right next to a free pin** of another box to connect them. A dashed wire shows what will be connected when you let go.
- **Alt+click** or **right-click** a wire to delete it.
- PlugRack doesn't allow feedback loops. Use the feedback inside your delay plugin.

## Making sound inside PlugRack
**+ Module → Sound:** Saw, Triangle, Square and Noise. They play the notes of the MIDI item on the track.
- **Skew** (or **PWM** on the Square) bends the wave and **Fold** folds its tips back for extra harmonics. The picture shows the result.
- **Orange numbers:** ratio, semitones and Hz. Drag up or down (Shift = fine, for example cents).
- **Voices** (up to 16), **Detune** and **Stereo** make supersaws. **Attack**, **Release** and **Level** shape the sound.
- **Play:** *Notes* follows the MIDI. *Always* keeps it sounding without any notes (a C3 on the oscillators).
- **Start:** how long after the note it comes in: Off, 1/16, 1/8, 1/4, 1/2 or 1 bar, in REAPER's tempo. A note that ends before that stays silent. The little light is yellow while it waits, green while it plays.
- Chords play up to 8 notes and share whatever filter you wire them into.

**Multi Filter** has the five filters of MultiFilter: Moog, Sallen-Key, State Variable, Acid and Scream, each low-pass, high-pass or band-pass at 6, 12 or 24 dB, with Drive and Mix.

**Quality** (bottom right) sets the oversampling of the oscillators and the Multi Filter: Off, 2x, 4x or 8x, one setting for playing and one for rendering (4x and 8x to start with).

## LFO Ramp and control wires
**LFO Ramp** plays its shape once per note: Triangle, Up, Down, or **Draw** your own. Click in the picture to add a point (up to 16), drag it to move it (Ctrl = snap to the grid), double-click to delete it. Lines between points are straight; drag the small dot in the middle of a line to bend it. Right-click for ready-made shapes. Length in note values or bars (*Synced*) or in seconds (*Free*). It restarts once all notes are released, or on *Every note*. At the end it keeps its last value while the note is held. The round ▶ button plays it without a note.

- **Start** chooses what sets it off, so it also works on audio tracks without MIDI. **Notes**: the track's notes. **Play**: each time you press play (or render). **Audio**: when the track's sound gets louder than **Level**; a bar under the picture shows both, and the sound has to go quiet before it can start again. **Bars**: every 1, 2, 4 or 8 bars, locked to the project, so it's in the right place wherever you press play. With a wire in its Trigger pin, that wire decides instead.
- **Drag its purple pin to any knob.** The knobs that can take it light up. A coloured ring shows how far the knob will move, and a white dot shows where it is now.
- **Onto a VST3:** type to search its parameters, or choose *Show me* and move the knob in the plugin. The parameter then appears on the box with two handles: blue = where it starts, purple = where the wire takes it. Drag the bar between them to move both.
- **On a knob,** drag the round handle at the end of the purple ring to set how far it goes.
- **The dot in the middle of the wire is its depth:** drag up or down, below zero turns it around. Double-click = 50 %. Right-click for more.
- **Onto a Mixer:** the LFO opens the channels one after the other: with 4 channels at 0, 25, 50 and 75 % of its height. **At** changes that point for a channel, **Fade** makes it fade in and out. **Reverse fall**: they leave in reverse order on the way down. **Fall together**: they all stop at the peak.
- **Every wire has its own pin on the output**, plus one free pin for the next wire, like the audio ones.
- **Unplug:** drag either end of the wire off and let go on empty space, or drop it on another knob or output to move it (its depth is kept). Alt+click or right-click deletes it, and right-click a box → **Disconnect all wires** takes off every wire of any colour.
- You can also right-click a knob → **Move it with**.

| Wire | Carries |
|---|---|
| Red | audio |
| Purple | modulation |
| Yellow | triggers: on or off |
| Orange | pitch |

**End** (yellow) on the LFO switches on when it has finished: wire it to another LFO's **Trigger** to chain them, or to a sound's **Gate** to start it then. **Notes** turns the track's notes into signals: Gate, Pitch (with Glide) and Velocity. Pitch on a filter's Cutoff at 100 % makes the filter follow the keyboard.

## LFO, ADSR, Sequencer and Gate
Their purple and yellow pins work like the LFO Ramp's. Wires can also feed them, for example an ADSR on an LFO's Rate.

**LFO** goes round and round: Sine, Triangle, Up, Down, Square, Random or **Draw** (the same points and bends as the LFO Ramp; clicking in any picture turns it into a drawing).
- **Rate** from 1/64 to 16 bars with triplets and dotted (*Synced*), or from 0.02 to 40 Hz (*Free*). **Delay** = how long it waits before it starts, after every restart: click the number to switch between note lengths and ms. The Fade in comes after it. **Phase**, **Fade in**, **Width** (Square) and **Smooth** (rounds the corners, makes Random glide).
- **Moves:** *One way* goes from where the knob is and back. *Both ways* swings around it.
- **Restart:** *Song* follows the project, so it sounds the same every time. *Notes*, *Audio* (when the track's sound comes in) or *Free* (never). A wire in Trigger decides instead.
- **Cycle** (yellow) ticks at the start of every round.

**ADSR:** drag the points in the picture (the middle one is decay and sustain), drag the small dots to bend the lines. **Start** is the same choice as on the LFO Ramp: *Notes* (with **Velocity**), *Play*, *Audio* or *Bars* (held for **Hold**). **Trigger** plays it from another module. **End** ticks when the release is over.

**Sequencer:** up to 32 steps. Drag across the bars to draw the values, click the squares to switch steps on and off, Shift+click to tie a step to the next one. **Steps** (purple) moves knobs, **Gate** (yellow) starts sounds, ADSRs and LFOs.
- **Rate**, **Swing** (67 % = triplet feel), **Length** of each step, **Glide**, **Chance** (the same every time the song plays) and **Order**: forward, backward, ping-pong or random.
- **Run:** *Song* follows the project, *Notes* runs while a note is held, *Audio* starts when a sound comes in. The ▶ button runs it while the project is stopped.
- **Clock** moves it one step per signal instead of the tempo, **Reset** goes back to the first step.
- **Repeats:** Ctrl+click a square to play that step 2x, 3x or 4x (drag to give several steps the same, or right-click → **Repeat**). The Gate has them too.
- **Scale:** pick a scale, and the bars snap to its notes as you draw. **Root** is the bottom of the bars (or *Played note*), **Range** is 1 to 4 octaves. A new orange **Pitch** pin appears: wire it to an oscillator's Pitch to play the notes. Or wire **Steps** to its Semitones: it lands on the notes by itself, on top of what you play.
- Right-click for rhythms and values: spread evenly, off the beat, gallop, random, move left or right...

**Gate** has the same steps, but chops the audio that goes through it. The bars are the level of each step, **Attack** and **Release** set how hard it cuts, **Floor** how much still comes through. When it isn't running, the sound passes untouched: with *Run* on *Notes* it only chops while a note is held. **Pattern** (purple) and **Gate** (yellow) send the same rhythm to other modules.

## Sidechain
Send another track to channels 3/4 of PlugRack's track, then add the **Sidechain** module (+ Module → Input).
- **Out** (red) is its sound, **Level** (purple) follows how loud it is, **Trigger** (yellow) ticks on every hit louder than the Trigger knob.
- **Ducking:** Level to a Gain knob with a negative depth. **Templates → Sidechain ducking** is ready-made.
- Trigger can start an LFO, an ADSR or a sound, or move a Sequencer along.
- A VST3 with a sidechain input has its own **Sidechain** pin: wire the module's Out (or any other sound) into it.

**Templates → Built-in sounds**, **Built-in riser** and **Built-in groove** are ready-made examples.

**Saw, Triangle, Square:** the row under the wave swaps the oscillator. Settings and wires stay.

## Boxes
- A wire's level and pan dots (and the depth of a purple wire) appear when the mouse is on the wire. A wire that's turned down is fainter.
- **Header buttons**: power = bypass, **S** = solo (hear only that box's output), the window icon opens the plugin.
- **Double-click** a plugin box to open its window. Double-click an empty slot to load a plugin. Double-click any other box to rename it.
- **Ctrl+drag** on empty space draws a box to select several (Shift+drag adds to the selection). Drag any of them to move them all. Ctrl+A selects everything.
- **Rename:** double-click a box (or select it and press F2), type, Enter. Esc cancels.
- **Right-click** a box for: replace or empty the plugin, bypass, solo, rename, duplicate, disconnect, delete.
- **Del** deletes the selected boxes, **Ctrl+D** duplicates them, **F** fits everything in view. Shift+click selects more than one.
- Drag empty space to move around. The mouse wheel zooms. Boxes snap to the grid (hold Alt to place them freely).

### Built-in boxes
| Box | What it does |
|---|---|
| Multiband | 2, 3 or 4 bands (24 dB, phase-matched). Plug into **All** to split a sound into its bands. Plug into **Low**, **Mid** or **High** to keep only that band of it: a module plugged into Low is heard only in the lows. Each band has its own output, and **Mix** is all of them together. Drag the round handles to set the crossovers. |
| Mixer | 4 to 8 channels with gain, pan (balance), level meter and on/off (click the number). Right-click a channel to copy, paste or reset it. |
| Saw, Triangle, Square, Noise, Multi Filter, LFO, LFO Ramp, ADSR, Sequencer, Gate, Notes | See above. |
| Split L/R | Two outputs, L and R. *Keep sides*: L stays left, R stays right. *Centre*: each side becomes a centred mono signal. |
| Join L/R | Left channel from the L input, right channel from the R input. |
| Split M/S / Join M/S | Mid (centre) and side (width) processing. |
| Gain | Volume, −60 to +24 dB (all the way down = silent). |
| Mix | Crossfades between inputs A and B, like a dry/wet knob. |
| Pan | Moves the sound left or right (works on stereo too). |
| Width | 0 % = mono, 100 % = unchanged, 200 % = extra wide. |
| Mono, Swap L/R, Invert | Sum to mono, swap the sides, flip polarity of L, R or both. |
| Filter | 12 dB low cut and high cut, for darker or thinner echoes. |
| Empty plugin slot | Passes audio through until you load a plugin. |

### Colours
The colours mean the same in every skin: red = input, output and audio wires, blue = your plugins, teal = Split, Join and Multiband, amber = Gain, Mix and Mixer, pink = Pan, Width and other stereo boxes, green = filters, purple = LFO Ramp and Notes. Red is also the colour of the sound modules.

## Skins
**Theme** (top right) has five skins: **Grid** (PlugRack's own look), **Midnight**, **Silver**, **Graphite** and **Simple** (flat, with one clear colour per box), plus brightness, accent colour, background tint and tint strength. Each skin keeps its own adjustments. All except Grid are shared with the other Ireground plugins: pick one in any of them and the others follow. Skins only change the GUI, never the colour code of the boxes and wires.

## Plugins
**+ Plugin** (or double-click empty space) opens a search box listing every VST3 in the folders REAPER scans (from `reaper.ini`), plus the standard VST3 folder. Type a few letters and press Enter. Your 8 most recent plugins are at the top. **Rescan** picks up new installs.

PlugRack compensates for delay between paths: if one branch has a lookahead plugin, the other branches are delayed to match, and REAPER is told the total latency.

## Undo
The two arrows in the top bar, or **Ctrl+Z** and **Ctrl+Y** (also Ctrl+Shift+Z), up to 100 steps. It covers everything on the board: boxes, wires, knobs on boxes, names, macro assignments, templates, Clear and Open. A removed plugin comes back with its settings. Knobs inside a plugin's own window aren't recorded: use that plugin's undo. While PlugRack's window has the focus, these keys no longer reach REAPER.

**Clear** starts over with an empty patch. Undo brings everything back.

## Keyboard
**Shift+drag** = fine-tune, ten times slower. It works on every knob, fader, wire dot, crossover, and on the Macro, Master and Start controls. You can press or release Shift while dragging without a jump.

When a plugin window has focus, the spacebar still starts and stops REAPER (it's passed on to REAPER's main window). Text boxes inside plugins still get their spaces.

## Macros
8 macro knobs at the bottom. REAPER can automate them (*Macro 1–8*).
- **Right-click → Learn**, then move a control in any plugin window, or click a PlugRack knob. That control now follows the macro.
- **Right-click → Assign to** picks a parameter from a list instead.
- Each target gets a slider under the macro, with a handle at both ends: the ring is where the parameter is when the macro is at 0, the dot where it is at 100 %. Cross them to turn the range around, drag the bar between them to move both, double-click a handle to reset it. Right-click a slider for more. Right-click the macro → **Assign to** has a search for plugins with many parameters.
- Double-click a macro's name to rename it.
- A PlugRack knob can also be assigned by right-clicking it.

## Cascade: one Master knob for whole transitions
The **MASTER** knob (right side, automatable as *Master*) can drive any macro that follows it: right-click the macro → **Follow the Master knob**, or right-click the Master. A following macro copies the Master's movement, later. The settings are in the macro's right-click menu:
- **Rise:** its delay while the Master goes up (Off, 1/32 … 4 bars, with dotted and triplet values, or a free time in ms). Delays in beats follow REAPER's tempo.
- **Fall:** its delay while the Master comes down. Off on every macro = everything drops at once.
- **Start:** the macro waits until the delayed Master passes this point. Useful for a swing feel.
- Right-click the Master: **Reverse fall** fills in the fall delays so whatever came in last leaves first. **Fall together** sets every fall delay to Off.
- At the top of a rise-and-fall, the delayed curves are joined smoothly. A late macro finishes rising until its fall catches up, so nothing jumps.
- While a macro follows, its knob shows the cascaded value in orange.

**Templates → Transition** builds a ready setup: Noise, SuperOsc, Noise 2 and SuperOsc 2 into a MultiFilter. If PlugRackModules is installed, the modules load automatically, and each one's Level is wired to Macro 1–4, cascaded a quarter note apart. Draw a rising Master curve and they come in one after another.

## MIDI
PlugRack passes the track's MIDI to every hosted plugin that takes MIDI, so SuperOsc plays the notes and chords on the track.

## Patches
**Save As...** / **Open...** save and load the whole setup as a `.plugrack` file: boxes, wires, plugin settings and macros. The whole setup is also saved inside your REAPER project automatically.

## Build
GitHub Actions builds the Windows VST3 on every push: **Actions → latest run → PlugRack-VST3-Windows**. Copy `PlugRack.vst3` to `C:\Program Files\Common Files\VST3`. Each build on `main` is also published as the **latest** release, so PluginUpdater can install it.
