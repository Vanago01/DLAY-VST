#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>

/** Telling the producer that a newer DLAY is out.

    When a window of the plug-in opens, it asks the VBEATS website which version is the newest
    (at most every six hours; the answer is remembered in between). The website reads that from
    the names of the installers it offers, so publishing an update there is all it takes. If the
    newest is newer than this one, the window shows a notice with two choices: Later (quiet for a
    day) and Update (opens the plug-in's page on the website, at the download).

    The question carries nothing about the producer: no account, no computer, no music. */
namespace dlay::update
{

/** One to four numbers of up to four digits, separated by dots: "1", "1.2", "1.2.0".
    (The rule the website uses for the versions in the installers' names.) */
bool isVersion (const juce::String& text);

/** Below zero if a is older than b, zero if they are the same ("1.2" and "1.2.0" are), above
    zero if a is newer. Part by part, as numbers: 1.10 is newer than 1.9. */
int compareVersions (const juce::String& a, const juce::String& b);

/** The system this build is for, as the website names it: "windows" or "macos". Empty where the
    website has no installers (Linux): there is nothing to tell. */
juce::String thisSystem();

/** The website's answer, read. */
struct Reply
{
    bool valid = false;         // an answer about DLAY (not, say, a hotel's sign-in page)
    juce::String newest;        // the newest version for the system asked about; empty if none
};

Reply readReply (const juce::String& text, const juce::String& system);

/** The page Update opens: the plug-in's page on the website, at the download, with the steps
    for this version. */
juce::URL updatePage (const juce::String& version);

/** Where the plug-in asks. */
juce::String latestAddress();

// =======================================================================================
/** What is remembered between sessions, in a small settings file of its own. */
struct Memory
{
    juce::int64 checkedAt = 0;          // when the website last answered, ms since 1970
    juce::String newest;                // what it said
    juce::int64 remindAfter = 0;        // Later was pressed: quiet until then
};

constexpr juce::int64 kCheckEvery = 6 * 60 * 60 * 1000;     // ask at most every six hours
constexpr juce::int64 kLater      = 24 * 60 * 60 * 1000;    // Later: quiet for a day
constexpr juce::int64 kRetryAfter = 30 * 60 * 1000;         // after no answer (offline), within a session

/** Whether the remembered answer is too old (or from a clock that has since been set back). */
bool shouldAsk (const Memory&, juce::int64 now);

/** The version to tell the producer about: newer than the one running, and not put off with
    Later. Empty if there is nothing to tell. */
juce::String toAnnounce (const Memory&, const juce::String& running, juce::int64 now);

// =======================================================================================
/** Asks the website on a thread of its own and remembers the answer. One is shared by every
    open window of the plug-in (hold it in a juce::SharedResourcePointer); listeners hear on the
    message thread whenever there is something new to show or to hide. */
class Checker : public juce::ChangeBroadcaster,
                private juce::Thread,
                private juce::AsyncUpdater
{
public:
    Checker();
    ~Checker() override;

    /** A window has opened: ask the website, unless the last answer is recent. */
    void windowOpened();

    /** The version to tell the producer about now, or empty. */
    juce::String announce() const;

    /** Later: quiet for a day, in every window and every session. */
    void later();

    /** The producer went to get the update: quiet for the rest of this session. */
    void updateChosen();

    /** Where the answer is remembered: updates.settings, next to DLAY's other settings
        (DLAY Audio/DLAY in the user's application data). */
    static juce::File memoryFile();

    // ---- for the tools and the tests ----------------------------------------------------
    /** Never ask the website, and show nothing: for the tools that measure and photograph the
        plug-in. Setting DLAY_NO_UPDATE_CHECK in the environment does the same (for hosts in
        tests, or for anyone who wants no update checks at all). */
    static inline bool offline = false;
    /** Ask here instead of the website. */
    static inline juce::String addressForTests;
    /** Remember in this file instead of the user's settings. */
    static inline juce::File memoryFileForTests;
    /** Pretend this is the version that is running. */
    static inline juce::String runningForTests;
    /** Pretend this is the system ("windows", "macos"). */
    static inline juce::String systemForTests;
    /** As if the plug-in had just been loaded: Update not chosen, no failed question. */
    static void forgetThisSession()     { chosenThisSession = false; lastAttempt = 0; }

    /** The version that is running (DLAY_VERSION_STRING, unless a test pretends otherwise). */
    static juce::String running();

    /** Blocks until the question in progress, if any, has been answered (or has failed). */
    bool waitForAnswer (int timeoutMs);
    /** Whether a question is on its way right now. */
    bool asking() const                 { return isThreadRunning(); }
    /** What is remembered, as it is now. */
    Memory memory() const               { return remembered; }

private:
    void run() override;
    void handleAsyncUpdate() override;

    void load();
    void save();
    static juce::String system();

    std::unique_ptr<juce::PropertiesFile> settings;
    Memory remembered;

    // handed from the thread to the message thread
    juce::CriticalSection lock;
    juce::WebInputStream* inFlight = nullptr;
    bool answered = false;
    juce::String answer;

    // for as long as the plug-in is loaded (message thread only): the producer chose Update,
    // and when the last question that got no answer was asked
    static inline bool chosenThisSession = false;
    static inline juce::int64 lastAttempt = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Checker)
};

} // namespace dlay::update
