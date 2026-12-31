#pragma once
#include "Library.h"

// Favourites, folders and settings. Kept in one small file that the plugin and the app share.
class Prefs : public juce::ChangeBroadcaster, private juce::Timer
{
public:
    struct Folder { juce::String id, name; juce::StringArray sounds; };
    Prefs(); ~Prefs() override;

    juce::StringArray roots;                       // where the samples are
    std::vector<Folder> folders;
    bool isFav (const juce::String& id) const { return favs.find (id) != favs.end(); }     // sound id, "g|set" or "p|pack"
    void setFav (const juce::String& id, bool);
    const std::map<juce::String, int>& favourites() const { return favs; }
    Folder* folder (const juce::String& id);

    bool autoPlay = true, keepGoing = false, repeat = false, matchTempo = false, showWaves = true;
    double tempo = 140; int pitch = 0, volume = 80; juce::String instrument = "piano", window, audio, app;     // app: where the app was last started from

    bool first = false;                            // nothing was ever saved before
    void changed();                                // call after changing anything above
    void saveNow();
private:
    void timerCallback() override; void load(); juce::File file() const; juce::var toVar() const;
    std::map<juce::String, int> favs; juce::Time seen; bool dirty = false; int wait = 0;
};
