# v0.1.2 — OBSIDIAN Header & Performance foundation

Four macros emit MIDI CC 20–23 on the chosen output channel, with values 0–127.
MIDI Learn: enable MIDI LEARN, touch a macro, move an external CC (0–119). One
input channel/CC per macro; reassignment releases an existing identical route.
Input messages remain present. Learned changes are coalesced per block; a
same-channel same-output-CC message is not duplicated. CLR clears all mappings.
Bypass disables macro generation and learning; the incoming MIDI stream, manual
keyboard, pitch/mod wheels and emergency PANIC remain available. On re-enable,
the four current macro values are sent once. No note filtering is introduced.

Four initial macro-only presets; A/B and bounded 64-step undo/redo apply to
macro values in the open editor, not full plugin history. Active macro values,
input routes, channel, FR/EN, preferred UI scale and bypass persist in host state.
Preset library, full-state A/B/history, individual route context menu, automation,
internal macro targets and native geometry/screenshots remain open.

UI sizes are requested at 75/100/125/150 percent of 1200x750, reduced to fit the
primary display subject to 850x530 minimum and host constraints.
