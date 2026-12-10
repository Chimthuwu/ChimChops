#include "Archive.h"

#include <cstring>
#include <iostream>

namespace chop::archive
{
namespace
{
constexpr auto pageUserAgent =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) "
    "Chrome/131.0.0.0 Safari/537.36";

constexpr int readBufferSize = 64 * 1024;
constexpr int stallMs = 30000;

juce::var property (const juce::var& object, const juce::String& name)
{
    if (const auto* dynamic = object.getDynamicObject())
        return dynamic->getProperty (name);

    return {};
}

bool isIdCharacter (juce::juce_wchar c)
{
    return juce::CharacterFunctions::isLetterOrDigit (c) || c == '.' || c == '_' || c == '-';
}

juce::String idAfter (const juce::String& text, int start)
{
    int end = start;

    while (end < text.length() && isIdCharacter (text[end]))
        ++end;

    return text.substring (start, end);
}

// The file extension, lower case, without the dot.
juce::String extensionOf (const juce::String& name)
{
    if (! name.containsChar ('.'))
        return {};

    return name.fromLastOccurrenceOf (".", false, false).toLowerCase();
}

// Lower is better. Formats the embedded browser (and Chrome's decoder) can all read, in the order
// worth choosing them: the smallest lossy file first, lossless last.
int formatRank (const juce::String& extension)
{
    if (extension == "mp3") return 0;
    if (extension == "m4a" || extension == "mp4" || extension == "aac") return 1;
    if (extension == "ogg" || extension == "oga" || extension == "opus") return 2;
    if (extension == "flac") return 3;
    if (extension == "wav") return 4;
    return 99;
}

juce::String mimeFor (const juce::String& extension)
{
    if (extension == "mp3") return "audio/mpeg";
    if (extension == "m4a" || extension == "mp4" || extension == "aac") return "audio/mp4";
    if (extension == "ogg" || extension == "oga" || extension == "opus") return "audio/ogg";
    if (extension == "flac") return "audio/flac";
    if (extension == "wav") return "audio/wav";
    return "application/octet-stream";
}

// Archive lengths come as seconds ("213.4") or as "m:ss" / "h:mm:ss".
double parseLength (const juce::String& text)
{
    const auto clean = text.trim();
    if (clean.isEmpty())
        return 0.0;

    if (! clean.containsChar (':'))
        return clean.getDoubleValue();

    double seconds = 0.0;
    for (const auto& part : juce::StringArray::fromTokens (clean, ":", ""))
        seconds = seconds * 60.0 + part.trim().getDoubleValue();

    return seconds;
}

juce::String metadataEndpoint (const juce::String& itemId)
{
    return "https://archive.org/metadata/" + itemId;
}
} // namespace

juce::String itemIdFromUrl (const juce::String& text)
{
    const auto url = text.trim();
    if (url.isEmpty())
        return {};

    for (const auto* marker : { "archive.org/details/", "archive.org/download/", "archive.org/embed/" })
        if (const auto position = url.indexOf (marker); position >= 0)
            if (const auto id = idAfter (url, position + (int) std::strlen (marker)); id.isNotEmpty())
                return id;

    // A bare identifier pasted on its own.
    if (url.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")
        && ! url.contains ("archive"))
        return url;

    return {};
}

juce::Result resolve (const juce::String& itemId, Track& destination)
{
    if (itemId.isEmpty())
        return juce::Result::fail ("There is no archive item to read.");

    const auto request = juce::URL (metadataEndpoint (itemId)).createInputStream (
        juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
            .withExtraHeaders ("User-Agent: " + juce::String (pageUserAgent) + "\r\nAccept: application/json\r\n")
            .withConnectionTimeoutMs (20000)
            .withNumRedirectsToFollow (3));

    if (request == nullptr)
        return juce::Result::fail ("Could not reach the Internet Archive.");

    const auto text = request->readEntireStreamAsString();
    if (text.isEmpty())
        return juce::Result::fail ("The Internet Archive sent nothing for this item.");

    const auto root = juce::JSON::parse (text);
    if (! root.isObject())
        return juce::Result::fail ("The Internet Archive sent something that is not an item.");

    const auto* files = property (root, "files").getArray();
    if (files == nullptr || files->isEmpty())
        return juce::Result::fail ("That item has no files to grab.");

    // An item can hold a whole album or book: take its first track (the names usually start with
    // "01_"), in the most convenient format it has. A single-file item is unaffected.
    juce::var best;
    juce::String bestName, bestExtension;
    int bestRank = 99;

    for (const auto& file : *files)
    {
        const auto name = property (file, "name").toString();
        if (name.isEmpty() || property (file, "private").isBool())
            continue;

        const auto extension = extensionOf (name);
        const auto rank = formatRank (extension);
        if (rank > 8)
            continue;

        if (rank > bestRank || (rank == bestRank && name.compareIgnoreCase (bestName) >= 0))
            continue;

        best = file;
        bestName = name;
        bestExtension = extension;
        bestRank = rank;
    }

    if (bestName.isEmpty())
        return juce::Result::fail ("That item has no audio to grab. Try a music or spoken word recording.");

    const auto metadata = property (root, "metadata");
    auto title = property (metadata, "title").toString().trim();

    if (title.isEmpty())
        title = bestName.upToLastOccurrenceOf (".", false, false);

    destination.itemId = itemId;
    destination.title = title;
    destination.fileName = bestName;
    destination.url = "https://archive.org/download/" + itemId + "/" + juce::URL::addEscapeChars (bestName, true);
    destination.mime = mimeFor (bestExtension);
    destination.lengthSec = parseLength (property (best, "length").toString());
    destination.contentLength = property (best, "size").toString().getLargeIntValue();

    std::cerr << "[archive] " << itemId << " -> " << bestName << " (" << destination.contentLength << " bytes)"
              << std::endl;

    return juce::Result::ok();
}

juce::Result download (const Track& track, juce::MemoryBlock& destination,
                       const std::function<void (double)>& onProgress,
                       const std::function<bool()>& isCancelled)
{
    if (track.url.isEmpty())
        return juce::Result::fail ("There is nothing to download.");

    destination.reset();

    const auto request = juce::URL (track.url).createInputStream (
        juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
            .withExtraHeaders ("User-Agent: " + juce::String (pageUserAgent) + "\r\nAccept: */*\r\n")
            .withConnectionTimeoutMs (20000)
            .withNumRedirectsToFollow (6));

    if (request == nullptr)
        return juce::Result::fail ("Could not reach the Internet Archive.");

    const auto total = track.contentLength > 0 ? track.contentLength : request->getTotalLength();

    juce::HeapBlock<char> buffer (readBufferSize);
    auto lastData = juce::Time::getMillisecondCounter();
    juce::int64 position = 0;

    for (;;)
    {
        if (isCancelled != nullptr && isCancelled())
            return juce::Result::fail ("Cancelled.");

        const auto read = request->read (buffer.getData(), readBufferSize);
        if (read <= 0)
            break;

        destination.append (buffer.getData(), (size_t) read);
        position += read;
        lastData = juce::Time::getMillisecondCounter();

        if (onProgress != nullptr && total > 0)
            onProgress (juce::jlimit (0.0, 1.0, (double) position / (double) total));

        if (request->isExhausted())
            break;

        if (juce::Time::getMillisecondCounter() - lastData > (juce::uint32) stallMs)
            return juce::Result::fail ("The audio download stalled.");
    }

    if (position == 0)
        return juce::Result::fail ("The Internet Archive sent no audio.");

    if (total > 0 && position < total)
        return juce::Result::fail ("The audio download ended early.");

    return juce::Result::ok();
}
} // namespace chop::archive
