#include "UpdateCheck.h"

// Both come from CMakeLists.txt; these are only for a build without it.
#ifndef DLAY_SITE_URL
 #define DLAY_SITE_URL "https://beat-website-q7eq.vercel.app"
#endif
#ifndef DLAY_VERSION_STRING
 #define DLAY_VERSION_STRING "0.0.0"
#endif

namespace dlay::update
{

bool isVersion (const juce::String& text)
{
    int parts = 1, digits = 0;

    for (auto p = text.getCharPointer(); ! p.isEmpty();)
    {
        const auto c = p.getAndAdvance();

        if (c == '.')
        {
            if (digits == 0 || ++parts > 4)
                return false;

            digits = 0;
        }
        else if (c >= '0' && c <= '9')
        {
            if (++digits > 4)
                return false;
        }
        else
        {
            return false;
        }
    }

    return digits > 0;
}

int compareVersions (const juce::String& a, const juce::String& b)
{
    juce::StringArray left, right;
    left.addTokens (a, ".", "");
    right.addTokens (b, ".", "");

    for (int i = 0; i < juce::jmax (left.size(), right.size()); ++i)
    {
        const int l = i < left.size() ? left[i].getIntValue() : 0;
        const int r = i < right.size() ? right[i].getIntValue() : 0;

        if (l != r)
            return l < r ? -1 : 1;
    }

    return 0;
}

juce::String thisSystem()
{
   #if JUCE_WINDOWS
    return "windows";
   #elif JUCE_MAC
    return "macos";
   #else
    return {};
   #endif
}

Reply readReply (const juce::String& text, const juce::String& system)
{
    Reply reply;
    const auto answer = juce::JSON::parse (text);

    if (! answer.isObject() || answer.getProperty ("plugin", {}).toString() != "dlay")
        return reply;

    reply.valid = true;

    if (system.isNotEmpty())
    {
        // the version for this system: the other one may be ahead (an update only for Macs)
        const auto version = answer.getProperty ("versions", {}).getProperty (juce::Identifier (system), {});

        if (version.isString() && isVersion (version.toString()))
            reply.newest = version.toString();
    }

    return reply;
}

juce::URL updatePage (const juce::String& version)
{
    return juce::URL (juce::String (DLAY_SITE_URL) + "/plugins/dlay")
             .withParameter ("update", version)
             .withAnchor ("download");
}

juce::String latestAddress()
{
    return Checker::addressForTests.isNotEmpty() ? Checker::addressForTests
                                                 : juce::String (DLAY_SITE_URL) + "/api/plugins/dlay/latest";
}

bool shouldAsk (const Memory& m, juce::int64 now)
{
    return m.checkedAt <= 0 || now - m.checkedAt >= kCheckEvery || now < m.checkedAt;
}

juce::String toAnnounce (const Memory& m, const juce::String& running, juce::int64 now)
{
    if (! isVersion (m.newest) || ! isVersion (running) || compareVersions (m.newest, running) <= 0)
        return {};

    // put off with Later (a date further ahead than Later goes is a clock that was set back)
    if (now < m.remindAfter && m.remindAfter - now <= kLater)
        return {};

    return m.newest;
}

// =======================================================================================
Checker::Checker() : juce::Thread ("DLAY update check") {}

Checker::~Checker()
{
    signalThreadShouldExit();

    {
        // a question on its way is called off: closing the last window must not wait for it
        const juce::ScopedLock sl (lock);

        if (inFlight != nullptr)
            inFlight->cancel();
    }

    stopThread (15000);
    cancelPendingUpdate();
}

juce::String Checker::running()     { return runningForTests.isNotEmpty() ? runningForTests : juce::String (DLAY_VERSION_STRING); }
juce::String Checker::system()      { return systemForTests.isNotEmpty() ? systemForTests : thisSystem(); }

juce::File Checker::memoryFile()
{
    if (memoryFileForTests != juce::File())
        return memoryFileForTests;

    // the same folder as the presets' (see PresetManager::getUserPresetDirectory)
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);

   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif

    return base.getChildFile ("DLAY Audio").getChildFile ("DLAY").getChildFile ("updates.settings");
}

void Checker::load()
{
    if (settings == nullptr)
    {
        juce::PropertiesFile::Options options;
        options.millisecondsBeforeSaving = -1;      // written by save(), when something changes
        settings = std::make_unique<juce::PropertiesFile> (memoryFile(), options);
    }
    else
    {
        settings->reload();     // another session may have asked since, or pressed Later
    }

    remembered.checkedAt = settings->getValue ("checkedAt").getLargeIntValue();
    remembered.newest = settings->getValue ("newest");
    remembered.remindAfter = settings->getValue ("remindAfter").getLargeIntValue();
}

void Checker::save()
{
    if (settings == nullptr)
        return;

    settings->setValue ("checkedAt", juce::String (remembered.checkedAt));
    settings->setValue ("newest", remembered.newest);
    settings->setValue ("remindAfter", juce::String (remembered.remindAfter));
    settings->saveIfNeeded();
}

void Checker::windowOpened()
{
    JUCE_ASSERT_MESSAGE_THREAD

    // turned off (the tools, hosts in tests): no question, and no notice from an earlier answer
    if (offline || juce::SystemStats::getEnvironmentVariable ("DLAY_NO_UPDATE_CHECK", {}).isNotEmpty())
        return;

    load();

    if (system().isEmpty() || isThreadRunning())
        return;

    const auto now = juce::Time::currentTimeMillis();

    if (! shouldAsk (remembered, now))
        return;

    // no answer a moment ago (offline): not again with every window that opens
    if (lastAttempt > 0 && now >= lastAttempt && now - lastAttempt < kRetryAfter)
        return;

    lastAttempt = now;
    startThread (juce::Thread::Priority::low);
}

juce::String Checker::announce() const
{
    if (chosenThisSession)
        return {};

    return toAnnounce (remembered, running(), juce::Time::currentTimeMillis());
}

void Checker::later()
{
    load();
    remembered.remindAfter = juce::Time::currentTimeMillis() + kLater;
    save();
    sendSynchronousChangeMessage();
}

void Checker::updateChosen()
{
    chosenThisSession = true;
    sendSynchronousChangeMessage();
}

bool Checker::waitForAnswer (int timeoutMs)
{
    if (! waitForThreadToExit (timeoutMs))
        return false;

    handleUpdateNowIfNeeded();
    return true;
}

void Checker::run()
{
    juce::WebInputStream stream (juce::URL (latestAddress()), false);

    // Only the question: which version is the newest. (Named, so that what the computer's
    // own network library would add about it is not sent.)
    stream.withConnectionTimeout (8000)
          .withNumRedirectsToFollow (3)
          .withExtraHeaders ("User-Agent: DLAY\r\nAccept: application/json");

    {
        const juce::ScopedLock sl (lock);

        if (threadShouldExit())
            return;

        inFlight = &stream;
    }

    Reply reply;

    if (stream.connect (nullptr) && ! threadShouldExit() && stream.getStatusCode() == 200)
    {
        // a few hundred bytes are expected; more than that is not an answer from the website
        juce::MemoryOutputStream body;
        char buffer[2048];

        while (! threadShouldExit() && body.getDataSize() <= 16384)
        {
            const auto n = stream.read (buffer, (int) sizeof (buffer));

            if (n <= 0)
                break;

            body.write (buffer, (size_t) n);
        }

        if (! threadShouldExit() && ! stream.isError() && body.getDataSize() <= 16384)
            reply = readReply (body.toUTF8(), system());
    }

    {
        const juce::ScopedLock sl (lock);
        inFlight = nullptr;
        answered = reply.valid;
        answer = reply.newest;
    }

    if (! threadShouldExit())
        triggerAsyncUpdate();
}

void Checker::handleAsyncUpdate()
{
    bool valid = false;
    juce::String newest;

    {
        const juce::ScopedLock sl (lock);
        std::swap (valid, answered);
        newest = answer;
    }

    if (valid)
    {
        load();
        remembered.checkedAt = juce::Time::currentTimeMillis();
        remembered.newest = newest;
        save();
        lastAttempt = 0;
    }

    sendSynchronousChangeMessage();
}

} // namespace dlay::update
