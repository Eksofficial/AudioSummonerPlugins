# Colosseum (alternative, 0.1.0, free or paid undecided)

An action maker for game sound. You choose an action (Hero, Heavy Attack, Sword), drop your own files into its containers, and
it performs the whole sequence: Foley, effort, whoosh, impact, reaction, tail. MIDI instrument, code `Clsm`; stereo, 5.1, 7.1.

## How it works
- **Containers** (`ColosseumBank.h`): Foley/Cloth, Footsteps, Voice Effort, Spell Charge, Spell Cast, Projectile, Whoosh, Impact,
  Spell Impact, Enemy Reaction, Tail/Debris, Sweetener. Up to 200 files each, 30 s a file. A loader thread decodes and analyses
  (onset, loudest moment, loudness, ends); the audio thread receives a finished bank through one atomic pointer.
- **Plan** (`ColosseumPlan.h`): settings + bank + takes -> a list of sounds with times. It is a pure function, used by the engine,
  the window and the export. Times count from the first hit. Hits, steps and voices line up on the file's onset, whooshes on
  their loudest moment.
- **Hit**: Natural, Frame (23.976 to 120 fps) or Time. A wind-up longer than that is squeezed; the window says by how much.
- **Takes**: every layer has its own seed and take number, and everything random is a hash of them. Play and Reroll move only the
  unlocked layers on. A shuffle bag gives every file once before one returns. Again plays the shown take unchanged.
- **Engine** (`ColosseumDsp.h`): sinc voices, planned dips under each hit (Make Room), lows left to the impact, a small room, a
  synthesised Sub under hits (0 turns it off) and a look-ahead limiter (384 samples at 48 kHz, reported to the host).
- **Export** (`ColosseumRender.h`): 1 to 64 variations. The first is the shown take. The hit is at the same sample in every file.
  Layer files share the mix's limiter gain, so in stereo they add up to the mix. The Sub is in the impact's file.
  Every export gets its own folder; nothing is overwritten or deleted.

## Decisions
- **Sessions keep paths, not audio**: 72 files took about 12 kB, where embedding would take many MB. A file that has moved is
  marked missing, stays in the session, and Sets > Find looks for it by name in a folder. Files dropped from the temporary folder
  (some programs only lend them) are copied to the Audio Summoner data folder.
- **Presets** set the action and its sound, not the containers, hit frame, layer levels, mutes, locks or output. A user preset does
  not hold files either: use Sets, which saves the list of files as `.colosseum`.
- **Files are matched in loudness** when loaded, so an action's balance works with anyone's sounds (Match file levels).
- **Undo** is the plugin's own: a drag, preset, drop, removal or Reroll is one step; host automation makes none.
- **Stand-ins** are plain synthesised placeholders, off by default and drawn hatched.

## Limits
- Sounds are placed in the front pair; in 5.1 and 7.1 only the room reaches the surrounds, and the Sub the LFE.
- Settings are read when an action starts. Only Output, Ceiling and the room follow while it sounds.
- Exports are stereo or mono. No loop export for the Channel action, and no per-container direction or distance.
- Files with more than two channels are folded to one.

## Tests
`tests/colosseum_test.cpp` (engine, no JUCE; parts can run at once) and `tests/plugin_test.cpp` (processor and window).
