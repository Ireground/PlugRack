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
- **Two dots in the middle of each wire:** the red one is its level (drag up or down), the pink one is its pan (drag left or right). Double-click resets them. Wires glow when audio flows through them.
- **Pan works as a balance:** fully left lets only the left channel through, fully right only the right one. Nothing is folded into the other side.
- **Right-click a wire → Split into left + right** makes a left-only and a right-only wire in one go. No Split and Join boxes needed.
- **Drop a box on a wire** to insert it: the wire lights up while you hold the box over it, and it connects only when you let go. The box must not have any wires yet. On a left-only or right-only wire, the wire after the box stays on the same side. You can also right-click a wire → **Insert here**.
- **Drop a box right next to a free pin** of another box to connect them. A dashed wire shows what will be connected when you let go.
- **Alt+click** or **right-click** a wire to delete it.
- PlugRack doesn't allow feedback loops. Use the feedback inside your delay plugin.

## Boxes
- **Header buttons**: power = bypass, **S** = solo (hear only that box's output), the window icon opens the plugin.
- **Double-click** a plugin box to open its window. Double-click an empty slot to load a plugin. Double-click any other box to rename it.
- **Right-click** a box for: replace or empty the plugin, bypass, solo, rename, duplicate, disconnect, delete.
- **Del** deletes the selected boxes, **Ctrl+D** duplicates them, **F** fits everything in view. Shift+click selects more than one.
- Drag empty space to move around. The mouse wheel zooms. Boxes snap to the grid (hold Alt to place them freely).

### Built-in boxes
| Box | What it does |
|---|---|
| Multiband | Splits the sound into 3 or 4 bands with one output each. Drag the round handles to set the crossovers (24 dB, phase-matched: the bands add back up to the original level). |
| Mixer | 4 to 8 channels with gain, pan (balance), level meter and on/off (click the number). Right-click a channel to copy, paste or reset it. |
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
The colours mean the same in every skin: red = input, output and audio wires, blue = your plugins, teal = Split, Join and Multiband, amber = Gain, Mix and Mixer, pink = Pan, Width and other stereo boxes, green = Filter.

## Skins
**Theme** (top right) has four skins: **Grid** (PlugRack's own look), **Midnight**, **Silver** and **Graphite**, plus brightness, accent colour, background tint and tint strength. Each skin keeps its own adjustments. Midnight, Silver and Graphite are shared with the other Ireground plugins: pick one in any of them and the others follow. Skins only change the GUI, never the colour code of the boxes and wires.

## Plugins
**+ Plugin** (or double-click empty space) opens a search box listing every VST3 in the folders REAPER scans (from `reaper.ini`), plus the standard VST3 folder. Type a few letters and press Enter. Your 8 most recent plugins are at the top. **Rescan** picks up new installs.

PlugRack compensates for delay between paths: if one branch has a lookahead plugin, the other branches are delayed to match, and REAPER is told the total latency.

## Keyboard
**Shift+drag** = fine-tune, ten times slower. It works on every knob, fader, wire dot, crossover, and on the Macro, Master and Start controls. You can press or release Shift while dragging without a jump.

When a plugin window has focus, the spacebar still starts and stops REAPER (it's passed on to REAPER's main window). Text boxes inside plugins still get their spaces.

## Macros
8 macro knobs at the bottom. REAPER can automate them (*Macro 1–8*).
- **Right-click → Learn**, then move a control in any plugin window, or click a PlugRack knob. That control now follows the macro.
- **Right-click → Assign to** picks a parameter from a list instead.
- Each target has its own range. Set the plugin control where you want the macro's minimum, then use **Set MIN to the parameter's current value**. Do the same for the maximum. You can also invert a range or remove a target.
- Double-click a macro's name to rename it.
- A PlugRack knob can also be assigned by right-clicking it.

## Cascade: one Master knob for whole transitions
The **MASTER** knob (right side, automatable as *Master*) can drive any macro set to **Follow**. A following macro copies the Master's movement, later:
- **Rise:** its delay while the Master goes up (Off, 1/32 … 4 bars, with dotted and triplet values, or a free time in ms). Delays in beats follow REAPER's tempo.
- **Fall:** its delay while the Master comes down. Off on every macro = everything drops at once.
- **Start:** the macro waits until the delayed Master passes this point. Useful for a swing feel.
- **Reverse fall** fills in the fall delays so whatever came in last leaves first. **Fall together** sets every fall delay to Off.
- At the top of a rise-and-fall, the delayed curves are joined smoothly. A late macro finishes rising until its fall catches up, so nothing jumps.
- While a macro follows, its knob shows the cascaded value in orange.

**Templates → Transition** builds a ready setup: Noise, SuperOsc, Noise 2 and SuperOsc 2 into a MultiFilter. If PlugRackModules is installed, the modules load automatically, and each one's Level is wired to Macro 1–4, cascaded a quarter note apart. Draw a rising Master curve and they come in one after another.

## MIDI
PlugRack passes the track's MIDI to every hosted plugin that takes MIDI, so SuperOsc plays the notes and chords on the track.

## Patches
**Save As...** / **Open...** save and load the whole setup as a `.plugrack` file: boxes, wires, plugin settings and macros. The whole setup is also saved inside your REAPER project automatically.

## Build
GitHub Actions builds the Windows VST3 on every push: **Actions → latest run → PlugRack-VST3-Windows**. Copy `PlugRack.vst3` to `C:\Program Files\Common Files\VST3`. Each build on `main` is also published as the **latest** release, so PluginUpdater can install it.
