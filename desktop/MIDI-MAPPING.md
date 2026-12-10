# MIDImix and universal MIDI mapping

Open **MIDI → MIDImix**. The controller is a tab inside the MIDI page. The selected control's function and input are listed beside the drawing. **Expand view** opens a larger, resizable controller window; **Close view** (or closing the window) returns the same selection to the tab.

1. Connect your MIDI input using the connection card.
2. Click a knob, button or fader on the controller drawing.
3. Click **Choose function** (or double-click the control).
4. Browse the categories or search names, categories and descriptions.
5. Select a function and its **Behavior**, then apply the mapping.
6. Use **Save map** to keep the assignments in a separate XML file.

The selected control's name, assigned function, response and MIDI source appear below the drawing. Hover for more detail. Arrow keys move through controls; Enter opens the function picker. Inputs briefly highlight their mapped controls. This is an input display, not hardware LED feedback.

## What can be mapped

The catalog currently lists 554 destinations. This count includes unavailable entries with explanations; it is not a preset or instrument count. All 141 native engine parameters are represented. The additional destinations expose controls that do not live in that parameter array.

| Category | Examples |
| --- | --- |
| Parts | Instruments, levels, sound and movement controls, reverb, envelopes, drum beat, creature calls, the SAURUS controls of the Drone's and the Lead's dinosaur voices and of each creature in the scene's cast |
| Composition | Conductor controls and seed, Lead phrase-bank share, harmony, rhythms, patterns, each individual pattern step, custom scale, scene selection and actions |
| Space & effects | Space settings and all sixteen performance effects |
| Performance | Macros, held Lead pads, moves, mutes, solos, transport and release actions |
| Navigation | Every main page, part editor and engine tool group |
| System | Master, project and map actions, MIDI input behavior, pitch-bend range, audio output and connection actions |

Unavailable functions stay visible with a reason. External MIDI output remains pending, matching its disabled synth control. The custom scale's root stays fixed, and at least three notes must remain in the scale. Skin drums expose their actual decay parameter rather than unsupported ADSR overrides. Drums and creature calls share the existing performance mute/solo bus; mapping does not invent independent buses.

## Behaviors

| Behavior | What happens |
| --- | --- |
| Absolute | A knob or fader covers the destination's full range. |
| Toggle | Each press switches between the minimum and maximum. For switches and pattern steps these are off/on. |
| Hold | Applies while held, restoring on release. Used for effects, moves, solos and Lead pads where supported. |
| StepUp / StepDown | Each press advances or reverses one value, wrapping at the end. Useful for instrument or scene-related selectors. |
| Trigger | Runs an action or opens a page once per press. |

Only compatible behaviors are offered. Note buttons cannot use Absolute. CC buttons use a midpoint threshold for presses; notes release through Note Off or velocity zero. A CC mapped to an action must cross the threshold again before the next press. Existing project dialogs and reset confirmation still apply when invoked through MIDI.

Mouse and MIDI holds share ownership. Releasing one source leaves another source's hold active; solos restore the underlying mute state, including edits made while a solo is held. Focus loss releases mapped holds; normal keyboard background behavior still follows its checkbox. Disconnects, panic, map replacement, scene loads and shutdown release held controls.

## Hardware details

The drawing follows the MIDImix's eight strips, three knob rows, two button rows, eight channel faders and master fader. The initial source layout uses the factory channel-1 messages. Existing recommended strip assignments remain available through **MIDImix map**. Unassigned controls can address any compatible destination, and several inputs may intentionally address the same destination.

**Solo layer** shows the alternate messages from the upper buttons when the hardware Solo modifier is used. Map Mute and Solo layers separately.

**Send All** sends the hardware's current controller values; it is not a separate assignable input. The **Solo modifier** changes the upper buttons' messages. Both are explained on selection rather than presented as ordinary assignable controls. The new recommended preset leaves the Solo modifier free for its hardware role. Historical map files may still contain their older Solo-button assignment.

If the hardware has been reprogrammed, first choose a function for the selected control, then use **Learn source** and move or press that physical control. A continuous source needs a deliberate turn. The learned channel and CC/note are saved with that control's identity. Learning an input already assigned elsewhere asks before replacing it.

This build still opens one MIDI input port at a time. It does not send LED state to the controller. Actual hardware message, button-layer and unplug testing remains necessary; automated tests inject MIDI packets without a controller.

## Map files and compatibility

Maps save as version-2 XML with stable destination IDs, source channel/number/type, response and optional controller-surface identity. Version-1 maps retain their original 43 target IDs and remain importable. Import validates against the current destination catalog before replacing the live map. Invalid files, duplicate inputs, duplicate surface identities and unsupported responses are rejected without changing the current map.

**Assignments** remains available for generic MIDI Learn and inspection. Maps save separately from music projects. Built-in map buttons replace the current assignments.

## Verification

The build runs the existing native audio and phrase-bank checks, MIDI router tests, UI regression checks and long render. Added coverage checks every native parameter's catalog entry, full MIDI ranges, envelope overrides, step 16 without changing other pattern bits, page actions, overlapping holds, solo restoration, map round trips, minimum-window text/layout, expanded-window restoration and DPI scaling. No layout-probe executable is distributed.
