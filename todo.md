# ChimiChop — todo

Sampler/chopper (JUCE, `FlayrChop_*` targets). Windows builds via `cmake --build build-windows --config Release`.

## Sample source: Internet Archive (shipped 2026-12-10)

Replaced the YouTube source with the Internet Archive, because YouTube answers plain HTTP clients
with "sign in to confirm you're not a bot" and nothing on the real page can be trusted to hand over
an audio URL. Archive.org needs no account, no cipher, no PO token: the metadata API lists the files
and the download URL is public.

- [x] `Source/Archive.h/.cpp` — `itemIdFromUrl()` (`/details/<id>`, `/download/<id>`, `/embed/<id>`),
      `resolve()` (metadata API → first audio track, MP3 > MP4/AAC > OGG/Opus > FLAC > WAV), `download()`
      (single streaming GET, progress, stall + short-read detection, cancellable).
- [x] `Source/ui/YouTubePanel.*` — browses `https://archive.org/details/audio`, parses the item id out
      of the page URL, grabs, then serves the bytes to the in-browser decoder (Web Audio → 16-bit WAV
      at 44.1 kHz) and writes it to `%USERPROFILE%/Music/ChimChops/Internet Archive/`.
- [x] Transport button is `ARCHIVE`, immediately right of `PLAY`, 106×42, toggles back to the waveform.
- [x] Sample is named after the item's metadata title (not the decoder page's `<title>`, which is
      "ChimiChop" and used to win because `pageLoaded()` saw the resource-root URL).
- [x] End-to-end verified with `78_some-little-bug_…gbia0017838b`: 3,203,072-byte MP3 → 30,045,432-byte
      44.1 kHz WAV, sampler loaded it as 2:50 and re-sliced the pads.
- [ ] `Source/YouTube.*` is now unused by the panel but still compiled (holds Innertube parsing). Either
      delete it with its tests or keep it as a documented fallback — decide when something else touches it.
- [ ] Multi-track items grab the *first* track only (`resolve()` picks by name). A track list in the
      panel ("3. Blue Monday") would be the natural next step.
- [ ] The decoder base64s the whole WAV in 800 KB chunks one ack at a time: a 60-minute item is ~1 GB
      of text and noticeably slow. Chunk size / a streaming decoder would fix it.

## Known traps

- `juce::MemoryBlock::fromBase64Encoding()` is not a plain base64 decoder: it wants the
  `<size>.<data>` form that `toBase64Encoding()` writes and silently does nothing otherwise. Use
  `juce::Base64::convertFromBase64(OutputStream&, StringRef)`.
- The embedded browser's `pageLoaded()` fires for the resource-provider root as well as the site, so
  anything keyed off page titles must ignore URLs under `WebBrowserComponent::getResourceProviderRoot()`.
- `WebBrowserComponent` needs `NEEDS_WEB_BROWSER`/`NEEDS_WEBVIEW2` and `flayr_chop_use_browser()` on
  every target that compiles `Source/ui`.
