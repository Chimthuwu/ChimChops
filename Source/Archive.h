#pragma once

#include <juce_core/juce_core.h>

#include <functional>

// Internet Archive to sample, without an external downloader: an item's metadata lists its files,
// its first audio track is picked and pulled in one streaming request, and the embedded browser
// decodes it to WAV (see ui/YouTubePanel). Nothing here touches the message thread: resolve() and
// download() block and run on a worker.
namespace chop::archive
{
// One resolved, downloadable audio file from an archive.org item.
struct Track
{
    juce::String itemId;    // "gd1977-05-08.sbd.hicks.4982.sbeok.shnf"
    juce::String title;     // the item's title, falling back to the file name
    juce::String fileName;  // "track01.mp3"
    juce::String url;       // the direct https://archive.org/download/... address
    juce::String mime;      // "audio/mpeg", "audio/ogg", "audio/flac", ...
    double lengthSec = 0.0;
    juce::int64 contentLength = 0;

    bool isEmpty() const { return url.isEmpty(); }
};

// The item id in an archive.org/details/<id> link (optionally with a /download/ or /embed/ tail),
// or an id passed whole. Empty for the search page or the home page.
juce::String itemIdFromUrl (const juce::String& url);

// Blocking. Fetches the item's metadata and picks its first audio track: MP3 first, then the other
// formats the embedded browser can decode. Nothing is downloaded here.
juce::Result resolve (const juce::String& itemId, Track& destination);

// Blocking. Downloads the file, reporting 0..1. Returns early with an error if cancelled, on a
// network failure, or if the stream came back short.
juce::Result download (const Track&, juce::MemoryBlock& destination,
                       const std::function<void (double)>& onProgress,
                       const std::function<bool()>& isCancelled);
} // namespace chop::archive
