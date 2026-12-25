#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include <map>
#include <set>
#include <numeric>

// What the header of an audio file says, and how to read its samples.
struct AudioInfo
{
    int channels = 0, rate = 0, bits = 0;
    bool isFloat = false, isWav = false;
    juce::int64 dataAt = 0, frames = 0;
    double seconds() const { return rate > 0 ? (double) frames / rate : 0.0; }
};

// Reads a WAV header by itself (all the usual kinds); anything else goes through JUCE.
bool readAudioInfo (const juce::File&, AudioInfo&, juce::String& why);

// Gives out samples of any audio file as stereo floats, in pieces.
class AudioSource2
{
public:
    explicit AudioSource2 (const juce::File&);
    bool ok() const { return good; }
    const AudioInfo& info() const { return inf; }
    int read (juce::int64 frame, int count, float* left, float* right);
private:
    AudioInfo inf; bool good = false;
    std::unique_ptr<juce::MemoryMappedFile> map;
    std::unique_ptr<juce::AudioFormatReader> reader;
    juce::AudioBuffer<float> tmp;
};

struct MidiNote { float start, length; juce::uint8 pitch, velocity; };       // in beats
struct MidiSong { std::vector<MidiNote> notes; double beats = 0, bpm = 0; int lowest = 127, highest = 0; };
bool readMidiSong (const juce::File&, MidiSong&, juce::String& why);

struct Sound : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Sound>;
    juce::File file;
    juce::String id, pack, type, sub, tile, pill, sec, form, key, wet, name, title, shortName, sortKey, hay;
    double bpm = 0, seconds = 0, beats = 0, midiBpm = 0;
    int ord = 0, group = -1, parts = 0, twin = -1, rate = 0, bits = 0, channels = 0, index = 0;
    int rank = 0;                        // place in the alphabet, numbers in the right order
    std::string low, look;               // for searching: the name, and everything about it
    bool isPart = false, tucked = false, bad = false, fits = false;
    juce::String why;
    bool isAudio() const  { return sec != "midi" && sec != "preset"; }
    bool isLoop() const   { return (sec == "loop" || sec == "stem") && bpm > 0 && type != "Track"; }

    // the picture of the sound, 1 wide and 1 high: the upper and lower half, or the notes
    struct Shape { juce::Path up, down; };
    std::shared_ptr<const Shape> small() const { const juce::SpinLock::ScopedLockType l (lock); return smallShape; }
    std::shared_ptr<const Shape> big() const   { const juce::SpinLock::ScopedLockType l (lock); return bigShape; }
    void setShape (std::shared_ptr<const Shape> s, bool isBig) { const juce::SpinLock::ScopedLockType l (lock); (isBig ? bigShape : smallShape) = std::move (s); }
    std::atomic<int> asked { 0 };        // 1 = small wanted, 2 = big wanted
private:
    mutable juce::SpinLock lock; std::shared_ptr<const Shape> smallShape, bigShape;
};

struct Group { juce::String id, name, what, pack, sortKey; std::vector<int> ids; double bpm = 0; };

// One finished, unchanging picture of all the sounds.
struct Collection : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Collection>;
    std::vector<Sound::Ptr> sounds; std::vector<Group> groups;
    juce::StringArray packs, packNames;
    std::unordered_map<juce::String, int> byId;
    int broken = 0, corrected = 0;
    juce::String packName (const juce::String& p) const { const int i = packs.indexOf (p); return i < 0 ? p : packNames[i]; }
    void finish();                       // called once, after filling
    int find (const juce::String& id) const { auto i = byId.find (id); return i == byId.end() ? -1 : i->second; }
};

// Finds, reads, sorts and remembers the sounds. Shared by every window of the plugin in one program.
class Library : public juce::ChangeBroadcaster, private juce::Thread, private juce::AsyncUpdater
{
public:
    Library();
    ~Library() override;

    Collection::Ptr get() const { const juce::ScopedLock l (lock); return current; }
    void setFolders (const juce::StringArray&);          // looks through them in the background
    void lookAgain() { again = true; notify(); }
    bool busy() const { return working; }
    int  done() const { return count; }
    int  total() const { return outOf; }
    bool loadedOnce() const { return ready; }

    void wantShape (Sound*, bool big);                   // drawn later, on another thread
    std::atomic<int> shapes { 0 };                       // goes up whenever a new shape is ready

    static juce::File dataFolder();
    static bool isSound (const juce::File&);
    // Everything at once, for the tests
    static Collection::Ptr scanNow (const juce::StringArray& folders, std::function<bool (int, int)> progress = {});
    static std::shared_ptr<const Sound::Shape> makeShape (const Sound&, int columns);

private:
    void run() override;
    void handleAsyncUpdate() override { sendChangeMessage(); }
    struct Found { juce::File file; juce::String path; juce::int64 size, time; };
    struct Facts { double seconds = 0, beats = 0, bpm = 0; int rate = 0, bits = 0, channels = 0; bool bad = false; juce::String why; };
    static std::vector<Found> findFiles (const juce::StringArray&, juce::Thread*);
    static juce::String stamp (const std::vector<Found>&);
    static Facts readFacts (const Found&);
    static Collection::Ptr sort (const std::vector<Found>&, const std::vector<Facts>&, juce::Thread*);
    bool loadCache (const juce::String& key); void saveCache (const juce::String& key, const std::vector<Found>&, const std::vector<Facts>&, const Collection&);
    static Collection::Ptr assemble (const juce::var& json, const std::vector<Found>&, const std::vector<Facts>&, const juce::StringArray& ids);

    juce::CriticalSection lock; Collection::Ptr current; juce::StringArray folders;
    std::atomic<bool> working { false }, again { false }, ready { false }; std::atomic<int> count { 0 }, outOf { 0 };
    std::unordered_map<juce::String, std::pair<juce::String, Facts>> known;      // path -> (size and date, facts)
    juce::String shownStamp;
    struct Want { Sound::Ptr sound; bool big; }; std::vector<Want> wanted; juce::CriticalSection wantLock; void paintOne();
    juce::ThreadPool painters;
};
