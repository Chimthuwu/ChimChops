#pragma once

#include <juce_core/juce_core.h>

#include <functional>

// YouTube to sample, without an external downloader: the watch page's video id is resolved
// through YouTube's own player API (the Android VR client, which still hands out plain audio
// addresses), the audio-only stream is pulled in range chunks and the embedded browser decodes
// it to WAV (see ui/YouTubePanel). Nothing here touches the message thread: resolve() and
// download() block and run on a worker.
namespace chop::tube
{
// One resolved audio-only stream.
struct Audio
{
    juce::String videoId, title, author;
    juce::String url;        // the direct googlevideo address, range parameter not applied
    juce::String mime;       // "audio/mp4" (AAC) or "audio/webm" (Opus)
    double lengthSec = 0.0;
    juce::int64 contentLength = 0;

    bool isEmpty() const { return url.isEmpty(); }
};

// The 11 character video id in a watch, youtu.be, shorts, live or embed link, or an id passed
// whole. Empty for anything else (a search page, the home page, a playlist).
juce::String videoIdFromUrl (const juce::String& url);

// The player response JSON to the best audio-only format. Pure, so it can be tested offline.
juce::Result parsePlayer (const juce::String& json, Audio& destination);

// Blocking. Asks YouTube for the video's streams and fills the Audio, or returns an error a user
// can read. Nothing is downloaded here.
juce::Result resolve (const juce::String& videoId, Audio& destination);

// Blocking. Downloads the audio in bounded range requests, reporting 0..1. Returns early with an
// error if cancelled, on a network failure, or if the stream came back short.
juce::Result download (const Audio&, juce::MemoryBlock& destination,
                       const std::function<void (double)>& onProgress,
                       const std::function<bool()>& isCancelled);
} // namespace chop::tube
