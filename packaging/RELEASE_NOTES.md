ChimChops 1.3.0

Flayr Chop is now ChimChops. Same instrument, new identity.

- **Rename.** The plug-in, standalone and data folders are called ChimChops. On first launch the app moves your sample library (`Music/ChimChops/Samples`), stem cache, downloaded model and standalone device settings from the old `Flayr Chop` folders, so nothing is downloaded twice. Projects saved under the old name still find their samples: old library paths are mapped to the new folder.
- **Appearance.** A cog in the transport opens the appearance panel: hue, colour intensity, contrast and glow. Changes apply to the waveform, stem lanes, pads, transport, playhead and borders, are saved with the project, and older projects open with the stock palette. Presets: Flayr, Ultraviolet, Cyber.
- **Waveform.** The whole-track view now uses a cyan-to-pink gradient with a restrained glow, built from a cached lookup table so playback is as cheap as before.
- **STEMS view.** A MIX/STEMS switch shows one lane per separated stem, drawn from envelopes computed when the stems are separated. Muted stems dim; soloed stems lift.
- **Stem mixer.** The flat slider row is now a channel rack: identity colour, real waveform preview, neon level rail with a dB readout, mute/solo. Parameter IDs, automation and mixing are unchanged.
- **Ctrl/Cmd+A** selects the bank, so pad mode, choke and the rest can be applied to every pad at once.

ChimChops 1.2.1

Security update. Please update: 1.2.0 can be crashed, and in one case made to overwrite memory, by a crafted audio file or project.

- Audio files: a crafted WAV/RF64 header could overflow memory, and files that claim impossible sample rates or lengths could exhaust memory. Every file now goes through one checked reader, with limits on rate, length and memory.
- Projects and presets: hostile saved state (XML tricks, huge allocations, NaN values, VST3 trailer data) is refused before it can crash or freeze your DAW.
- Network paths stored in a project (Windows shares, /net, smb:) are never touched when the project opens; the sample shows as missing until you relink it.
- The stem model's SHA-256 is now checked every time it loads, not only after the download, and its file parser is hardened.
- Several bugs in JUCE's MP3, CAF, WAV, AIFF and XML readers found by fuzzing are patched. Built on JUCE 8.0.16-security.
- Logic Pro: projects whose samples live in places Logic's plug-in sandbox can't read (like ~/Music/Logic or Downloads) now reopen with sound. Chop keeps a copy of each loaded sample in Music/ChimChops/Samples.
- All eight auto-chop modes now restore with your project.

The stem model (84 MB) downloads on first use. See the README for install steps and SECURITY.md for how to verify your download.
