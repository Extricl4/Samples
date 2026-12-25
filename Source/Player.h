#pragma once
#include "Library.h"

// Plays one sound at a time. Starts at once, reads the rest while it plays, and never blocks the audio.
class Player : private juce::Thread
{
public:
    Player(); ~Player() override;

    struct Settings { bool repeat = false, matchTempo = false; double tempo = 120; int pitch = 0; juce::String instrument = "piano"; };
    void prepare (double rate, int block);
    void play (Sound::Ptr toShow, Sound::Ptr toHear, double from, const Settings&);     // from = 0..1
    void stop();
    void change (const Settings&);                    // while it is playing
    void soon (std::vector<juce::File>);              // sounds that may be next, so they start at once
    void setVolume (float v) { volume = v; }

    bool playing() const { return showing; }
    double position() const { return where; }         // 0..1
    double length() const { return seconds; }         // as it is heard
    int pulse() const { return calls; }               // goes up whenever sound is being asked for
    int finished() const { return ends; }             // goes up each time a sound reaches its end by itself

    struct Host { bool running = false, valid = false; double bpm = 0, beat = 0; };
    void process (juce::AudioBuffer<float>&, const Host&);

    // The instruments that play MIDI, also used by the tests
    static void renderNotes (const MidiSong&, const Sound&, const juce::String& instrument, double bpm, int pitch, double rate, std::function<bool (int at, int count, const float* l, const float* r)>, double& seconds);
private:
    struct Clip; struct Voice; struct Order { Sound::Ptr show, hear; double from = 0; Settings set; int ticket = 0; };
    void run() override; void make (Order); void throwAway();
    juce::CriticalSection lock; std::unique_ptr<Order> next; Order last; std::vector<juce::File> warm; std::atomic<int> ticket { 0 };
    std::atomic<Voice*> incoming { nullptr }; std::array<Voice*, 6> voices {}; std::array<std::atomic<Voice*>, 32> bin;
    std::atomic<bool> showing { false }, halt { false }, again { false }; std::atomic<double> where { 0 }, seconds { 0 }, hostBpm { 0 }, hostBeat { 0 }, hostTime { 0 }; std::atomic<bool> hostRuns { false }; std::atomic<int> ends { 0 }, calls { 0 };
    std::atomic<float> volume { 0.8f }; float gain = 0.0f; double sampleRate = 48000; int blockSize = 512; double expectBeat = -1; juce::int64 clock = 0;
};
