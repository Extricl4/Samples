#pragma once
#include "Prefs.h"

// Looks for a newer version on GitHub, gets it quietly, and puts it in place when you say so.
// Only builds that passed every test are offered, and a download is used only if its fingerprint matches.
class Updater : public juce::ChangeBroadcaster, private juce::Thread, private juce::Timer
{
public:
    enum State { idle, checking, newest, offline, getting, ready, installing, refused, failed, restart, done };
    explicit Updater (Prefs&); Updater (Prefs&, int build, juce::String address, juce::File folder); ~Updater() override;

    void begin();                                   // first look a few seconds from now, then a few times a day
    void look();                                    // now
    void install();                                 // the downloaded version: the plugin (Windows asks for a yes) and the app
    State state() const { return now; }
    int progress() const { return percent; }        // while getting it, 0..100
    juce::String version() const, offered() const; juce::StringArray notes() const; juce::String problem() const;
    bool waiting() const { const State s = now; return s == ready || s == installing || s == refused || s == failed || s == restart || s == done; }
    bool isApp = false;                             // set by the app; the plugin leaves it

    static int thisBuild(); static juce::String title (int build) { return "1." + juce::String (build); }
    static juce::File plugin();                     // where Windows keeps it
    static bool swap (const juce::File& from, const juce::File& to);     // replaces a file, even one that is running
    static void tidy (const juce::File& folder);    // removes what swap had to leave behind
    static int installHere (Prefs&, bool plugin, bool app);              // run by the new exe itself, as administrator
private:
    struct Offer { int build = 0; juce::String zip, print; juce::int64 size = 0; juce::StringArray notes; };
    void run() override; void timerCallback() override; void set (State, const juce::String& why = {}); bool fetch (const juce::String& url, juce::MemoryBlock&, juce::int64 expected); void check(); void put();
    juce::File staged (int build) const { return folder.getChildFile (juce::String (build)); } int installed (const char* what) const; void noteInstalled (bool plugin, bool app, int build) const;
    Prefs& prefs; const int build; const juce::String address; const juce::File folder; std::atomic<State> now { idle }; std::atomic<int> percent { 0 }; std::atomic<bool> wantLook { false }, wantInstall { false }; juce::CriticalSection lock; Offer offer; juce::WebInputStream* web = nullptr; juce::String why; bool begun = false;
};
