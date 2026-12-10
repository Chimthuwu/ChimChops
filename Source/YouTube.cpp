#include "YouTube.h"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>

namespace chop::tube
{
namespace
{
constexpr auto pageUserAgent = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
                               "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";
constexpr auto clientUserAgent = "com.google.android.apps.youtube.vr.oculus/1.60.19 "
                                 "(Linux; U; Android 12; en_US; Quest 3 Build/SQ3A.220605.009.A1) gzip";

// Clients are tried in order until one hands back a plain audio address. YouTube now and then
// answers one client with "confirm you are not a bot" (never a real sign-in requirement for the
// player API), so falling through to the next client quietly keeps playback-free grabbing working.
struct ClientSpec
{
    const char* name;
    const char* version;
    const char* userAgent;
    const char* extraFields; // appended inside the "client" object
    bool embedded;
};

const ClientSpec clients[] =
{
    { "ANDROID_VR", "1.60.19", clientUserAgent,
      "\"deviceMake\":\"Oculus\",\"deviceModel\":\"Quest 3\",\"androidSdkVersion\":32,"
      "\"osName\":\"Android\",\"osVersion\":\"12\",", false },

    { "IOS", "19.29.1",
      "com.google.ios.youtube/19.29.1 (iPhone16,2; U; CPU iOS 18_0 like Mac OS X)",
      "\"deviceMake\":\"Apple\",\"deviceModel\":\"iPhone16,2\",\"osName\":\"iPhone\","
      "\"osVersion\":\"18.0.0.32\",", false },

    { "ANDROID", "19.29.37",
      "com.google.android.youtube/19.29.37 (Linux; U; Android 14) gzip",
      "\"androidSdkVersion\":34,\"osName\":\"Android\",\"osVersion\":\"14\",", false },

    { "MWEB", "2.20241101.01.00",
      "Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 "
      "(KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1",
      "", false },

    { "TVHTML5_SIMPLY_EMBEDDED_PLAYER", "2.0", pageUserAgent, "", true },
};

constexpr juce::int64 chunkSize = 1024 * 1024; // ~1 MB per request: each fresh request is fast
constexpr int chunkAttempts = 4;
constexpr int stallMs = 25000;
constexpr int readBufferSize = 64 * 1024;

// Overridable so a local mock (CHIMI_YT_PLAYER=http://127.0.0.1:8799/youtubei/v1/player) can stand in
// for YouTube when testing the grab path without hammering the real service.
const juce::String& playerEndpoint()
{
    static const juce::String endpoint = []
    {
        if (auto* overrideUrl = std::getenv ("CHIMI_YT_PLAYER"))
            return juce::String (overrideUrl);

        return juce::String ("https://www.youtube.com/youtubei/v1/player");
    }();

    return endpoint;
}

bool isIdCharacter (juce::juce_wchar c)
{
    return juce::CharacterFunctions::isLetterOrDigit (c) || c == '-' || c == '_';
}

// Takes the id out of whatever follows 'marker' in the text, e.g. "v=" or "/shorts/".
juce::String idAfter (const juce::String& text, int markerEnd)
{
    juce::String id;
    for (int i = markerEnd; i < text.length() && id.length() < 11; ++i)
    {
        const auto c = text[i];
        if (! isIdCharacter (c))
            break;
        id += juce::String::charToString (c);
    }
    return id.length() == 11 ? id : juce::String();
}

const juce::var property (const juce::var& object, const char* name)
{
    if (const auto* dynamicObject = object.getDynamicObject())
        return dynamicObject->getProperty (juce::Identifier (name));
    return {};
}

double numberProperty (const juce::var& object, const char* name)
{
    const auto value = property (object, name);
    return value.isVoid() ? 0.0 : (double) value;
}

// A direct address, or one rebuilt from a signatureCipher (whose url and sig are handed out whole;
// the ciphered 's' form needs the player JavaScript and is reported as unsupported instead of
// guessed at).
juce::String urlFromFormat (const juce::var& format)
{
    if (const auto direct = property (format, "url").toString(); direct.isNotEmpty())
        return direct;

    const auto cipher = property (format, "signatureCipher").toString();
    if (cipher.isEmpty())
        return {};

    juce::String address, signature, signatureParameter { "sig" };
    for (const auto& pair : juce::StringArray::fromTokens (cipher, "&", ""))
    {
        const auto key = pair.upToFirstOccurrenceOf ("=", false, false);
        const auto value = juce::URL::removeEscapeChars (pair.fromFirstOccurrenceOf ("=", false, false));
        if (key == "url") address = value;
        else if (key == "sig") signature = value;
        else if (key == "sp" && value.isNotEmpty()) signatureParameter = value;
    }

    if (address.isEmpty() || signature.isEmpty())
        return {};

    return address + (address.containsChar ('?') ? "&" : "?") + signatureParameter + "=" + signature;
}

int containerRank (const juce::String& mime)
{
    if (mime.containsIgnoreCase ("audio/mp4")) return 0;  // AAC: every embedded browser decodes it
    if (mime.containsIgnoreCase ("audio/webm")) return 1; // Opus: Chrome and current WebKit only
    return 2;
}
} // namespace

juce::String videoIdFromUrl (const juce::String& text)
{
    const auto url = text.trim();
    if (url.isEmpty())
        return {};

    for (const auto* marker : { "youtu.be/", "/shorts/", "/embed/", "/live/", "/v/" })
        if (const auto position = url.indexOf (marker); position >= 0)
            if (const auto id = idAfter (url, position + (int) std::strlen (marker)); id.isNotEmpty())
                return id;

    // "?v=" in a watch link. Checked on its own so that "rv=", "pv=" and the like do not match.
    for (int position = url.indexOf ("v="); position >= 0; position = url.indexOf (position + 1, "v="))
    {
        const auto before = position > 0 ? url[position - 1] : '?';
        if (before == '?' || before == '&' || before == ';')
            if (const auto id = idAfter (url, position + 2); id.isNotEmpty())
                return id;
    }

    // A bare id pasted on its own.
    if (url.length() == 11 && url.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_"))
        return url;

    return {};
}

juce::Result parsePlayer (const juce::String& json, Audio& destination)
{
    const auto root = juce::JSON::parse (json);
    if (! root.isObject())
        return juce::Result::fail ("YouTube sent something that is not a player response.");

    const auto status = property (property (root, "playabilityStatus"), "status").toString();
    const auto reason = property (property (root, "playabilityStatus"), "reason").toString();

    if (status != "OK")
    {
        // Not reported to the user as-is: resolve() just moves on to the next client.
        if (status == "LOGIN_REQUIRED" || reason.containsIgnoreCase ("sign in")
            || reason.containsIgnoreCase ("bot"))
            return juce::Result::fail ("This video did not hand over its audio.");
        if (status.isEmpty())
            return juce::Result::fail ("YouTube did not answer for this video.");
        return juce::Result::fail (reason.isNotEmpty() ? reason : "YouTube cannot play this video here.");
    }

    const auto details = property (root, "videoDetails");
    const auto formats = property (property (root, "streamingData"), "adaptiveFormats");

    const auto* array = formats.getArray();
    if (array == nullptr)
        return juce::Result::fail ("YouTube sent no streams for this video.");

    juce::var best;
    int bestRank = 99;
    double bestBitrate = -1.0;

    for (const auto& format : *array)
    {
        const auto mime = property (format, "mimeType").toString();
        if (! mime.containsIgnoreCase ("audio"))
            continue;

        const auto rank = containerRank (mime);
        const auto bitrate = numberProperty (format, "bitrate");
        if (rank > bestRank || (rank == bestRank && bitrate <= bestBitrate))
            continue;
        if (urlFromFormat (format).isEmpty())
            continue;

        best = format;
        bestRank = rank;
        bestBitrate = bitrate;
    }

    if (best.isVoid())
        return juce::Result::fail ("No audio stream came back (it may be a live stream or region blocked).");

    destination.videoId = property (details, "videoId").toString();
    destination.title = property (details, "title").toString();
    destination.author = property (details, "author").toString();
    destination.lengthSec = numberProperty (details, "lengthSeconds");
    destination.mime = property (best, "mimeType").toString().upToFirstOccurrenceOf (";", false, false).trim();
    destination.url = urlFromFormat (best);
    destination.contentLength = (juce::int64) numberProperty (best, "contentLength");

    if (destination.contentLength <= 0)
        destination.contentLength = (juce::int64) numberProperty (best, "approxDurationMs") / 200; // rough

    if (destination.title.isEmpty())
        destination.title = "youtube-" + destination.videoId;

    return juce::Result::ok();
}

juce::Result resolve (const juce::String& videoId, Audio& destination)
{
    if (videoId.length() != 11)
        return juce::Result::fail ("That is not a YouTube video link.");

    juce::String lastError { "YouTube did not let this video's audio through. Try another video." };
    bool reached = false;

    for (const auto& client : clients)
    {
        const juce::String context =
            juce::String ("{\"client\":{\"clientName\":\"") + client.name
            + "\",\"clientVersion\":\"" + client.version + "\"," + client.extraFields
            + "\"hl\":\"en\",\"gl\":\"US\",\"userAgent\":\"" + client.userAgent + "\"}"
            + (client.embedded ? ",\"thirdParty\":{\"embedUrl\":\"https://www.youtube.com/\"}" : "")
            + "}";

        const juce::String body = "{\"context\":" + context
                                + ",\"videoId\":\"" + videoId
                                + "\",\"contentCheckOk\":true,\"racyCheckOk\":true}";

        const juce::URL url (playerEndpoint());
        const auto request = url.withPOSTData (body).createInputStream (
            juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                .withExtraHeaders ("Content-Type: application/json\r\nOrigin: https://www.youtube.com\r\n"
                                   "User-Agent: " + juce::String (client.userAgent) + "\r\n")
                .withConnectionTimeoutMs (20000)
                .withNumRedirectsToFollow (2));

        if (request == nullptr)
            continue;

        const auto text = request->readEntireStreamAsString();
        if (text.isEmpty())
            continue;

        reached = true;

        Audio candidate;
        const auto parsed = parsePlayer (text, candidate);
        if (parsed.wasOk())
        {
            std::cerr << "[yt] resolved via " << client.name << std::endl;
            destination = candidate;
            return juce::Result::ok();
        }

        std::cerr << "[yt] client " << client.name << " -> " << parsed.getErrorMessage()
                  << " (http body " << text.length() << " bytes)" << std::endl;
        std::cerr << "[yt] body: " << text.substring (0, 600) << std::endl;
    }

    if (! reached)
        return juce::Result::fail ("Could not reach YouTube.");

    return juce::Result::fail (lastError);
}

juce::Result download (const Audio& audio, juce::MemoryBlock& destination,
                       const std::function<void (double)>& onProgress,
                       const std::function<bool()>& isCancelled)
{
    if (audio.url.isEmpty())
        return juce::Result::fail ("There is nothing to download.");

    const auto total = audio.contentLength;
    destination.reset(); // appending grows it; JUCE's MemoryBlock::ensureSize would leave the
                         // uninitialised slack inside the block and put the container after it

    const juce::URL base (audio.url);
    juce::int64 position = 0;
    int emptyReads = 0;

    while (total <= 0 || position < total)
    {
        if (isCancelled != nullptr && isCancelled())
            return juce::Result::fail ("Cancelled.");

        const auto last = total > 0 ? juce::jmin (total - 1, position + chunkSize - 1)
                                    : position + chunkSize - 1;

        // A fresh request per chunk: YouTube throttles a single connection to about realtime, and
        // every new request starts at full speed again.
        const auto chunkUrl = base.withParameter ("range", juce::String (position) + "-" + juce::String (last));

        const auto stream = chunkUrl.createInputStream (
            juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                .withExtraHeaders ("User-Agent: " + juce::String (pageUserAgent) + "\r\nAccept: */*\r\n")
                .withConnectionTimeoutMs (20000));

        juce::int64 got = 0;

        if (stream != nullptr)
        {
            juce::HeapBlock<char> buffer (readBufferSize);
            auto lastData = juce::Time::getMillisecondCounter();

            for (;;)
            {
                const auto wanted = (int) juce::jmin<juce::int64> ((juce::int64) readBufferSize, last + 1 - position);
                if (wanted <= 0)
                    break;

                const auto read = stream->read (buffer.getData(), wanted);
                if (read <= 0)
                    break;

                destination.append (buffer.getData(), (size_t) read);
                position += read;
                got += read;
                lastData = juce::Time::getMillisecondCounter();

                if (onProgress != nullptr && total > 0)
                    onProgress (juce::jlimit (0.0, 1.0, (double) position / (double) total));

                if (isCancelled != nullptr && isCancelled())
                    return juce::Result::fail ("Cancelled.");

                if (stream->isExhausted() || position > last)
                    break;

                if (juce::Time::getMillisecondCounter() - lastData > (juce::uint32) stallMs)
                    break;
            }
        }

        if (got == 0)
        {
            if (++emptyReads >= chunkAttempts)
                return juce::Result::fail ("The audio download stalled.");
            juce::Thread::sleep (250 * emptyReads);
            continue;
        }

        emptyReads = 0;

        std::cerr << "[yt] chunk " << (position - got) << " len " << (last + 1 - (position - got))
                  << " got " << got << " total now " << position << std::endl;

        if (total <= 0 && got < chunkSize)
            break; // no length was advertised: a short read is the end
    }

    if (total > 0 && position < total)
        return juce::Result::fail ("The audio download ended early.");

    destination.setSize (destination.getSize(), true); // drop the slack the estimates reserved
    return juce::Result::ok();
}
} // namespace chop::tube
