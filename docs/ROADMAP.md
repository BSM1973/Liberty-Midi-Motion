# LIBERTY MIDI MOTION — reference-driven development
v0.1.0 is a preliminary native JUCE foundation, not a finished recreation.
The eight user reference screens are authoritative for layout; change only the palette to OBSIDIAN (#101821, #EFFCFD, graphite, restrained cyan). Preserve header, seven tabs and persistent footer. No clipping, overlapping controls or global scrollbars; verify on 13-inch displays.
- MAIN: piano roll and velocity lanes; input/output monitors; macros; global transpose, velocity, gate, swing; host/internal tempo and sync.
- ARPEGGIATOR: rate, octaves, nine graphical modes, visualizer, gate/swing/velocity/repeat/probability/accent, hold/latch/retrigger, pattern bank.
- STEP SEQUENCER: 16/32 steps, pitch, velocity, gate, probability, ratchet, copy/paste/clear/randomize/shift/reverse/invert, groove, bank.
- CHORD ENGINE: root, eight chord categories, voicings, inversions, visualizer, 16 pads, memory, keyboard, dynamics.
- SCALE ENGINE: roots, modes, custom slots, pitch-class diagram, out-of-scale handling, degrees and keyboard.
- HUMANIZER: timing, dynamics, groove editor, random seed, master, deviation analysis.
- MIDI MODULATION: four LFOs, waveform controls, MIDI CC destinations, eight modulation routes.
- Preset browser: 13 categories, search, favorites, tags, author, preview and details. 156 working presets targeted.
- Persistent header: preset navigation, save, favorites, history, A/B, MIDI activity, bypass, settings, scale 75/100/125/150, global MIDI Learn. Footer: pitch/mod, keyboard, macros, channel, panic and activity.
- Real MIDI Learn: per-control binding, context menu, persistence and safe realtime handoff.
- Require dual native CI green before claiming validated; no simulated controls in release.
Nightly GitHub Actions compilation slots: Dec 2 19:00 through Dec 3 08:00 Europe/Paris. UTC schedule is date-gated to 2026; final 08:00 slot can start later within its hour. GitHub may delay scheduled starts. These runs compile current code, not autonomous development.
