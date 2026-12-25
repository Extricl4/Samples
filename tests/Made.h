#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
// A made-up sample library, so everything can be tested without anyone's real sounds.
namespace made
{
using namespace juce;
inline void sound (const File& f, double seconds, double bpm, int seed)
{
    const int rate = 8000, n = jmax (200, roundToInt (seconds * rate)); Random r (seed); const double hz = 50 + r.nextInt (350), fall = seconds * (0.12 + 0.3 * r.nextDouble()), beat = bpm > 0 ? 60 / bpm / (1 + r.nextInt (2)) : 0; f.getParentDirectory().createDirectory(); f.deleteFile(); FileOutputStream o (f); MemoryOutputStream m;
    m.write ("RIFF", 4); m.writeInt (36 + n + (n & 1)); m.write ("WAVEfmt ", 8); m.writeInt (16); m.writeShort (1); m.writeShort (1); m.writeInt (rate); m.writeInt (rate); m.writeShort (1); m.writeShort (8); m.write ("data", 4); m.writeInt (n);
    for (int i = 0; i < n; ++i) { const double t = i / (double) rate, e = beat > 0 ? std::exp (-std::fmod (t, beat) / beat * 4) * (0.5 + 0.5 * (((int) (t / beat) * 7 + seed) % 3) / 2.0) : std::exp (-t / jmax (0.05, fall)); m.writeByte ((char) (uint8) (128 + roundToInt (e * 110 * (0.7 * std::sin (6.28318 * hz * t) + 0.3 * (r.nextDouble() * 2 - 1))))); } if (n & 1) m.writeByte ((char) 128); o.write (m.getData(), m.getDataSize());
}
inline void midi (const File& f, double bpm, int notes, int seed) { Random r (seed); MidiMessageSequence s; s.addEvent (MidiMessage::tempoMetaEvent (roundToInt (60000000 / bpm)), 0); for (int i = 0; i < notes; ++i) { const int k = 48 + r.nextInt (30); s.addEvent (MidiMessage::noteOn (1, k, (uint8) (60 + r.nextInt (60))), i * 240.0); s.addEvent (MidiMessage::noteOff (1, k), i * 240.0 + 200); } MidiFile m; m.setTicksPerQuarterNote (480); m.addTrack (s); f.getParentDirectory().createDirectory(); f.deleteFile(); FileOutputStream o (f); m.writeTo (o, 1); }
inline int library (const File& root)
{
    int n = 0; const char* packs[] { "NORDLYS Collection", "Fjord Drums", "Midnight Tape", "RAVN", "Stormkast", "Glass Garden" }; const char* words[] { "Amber", "Birch", "Cinder", "Dusk", "Ember", "Frost", "Gale", "Hollow", "Iris", "Juniper", "Kelp", "Lantern", "Moss", "Nebula", "Ochre", "Pine", "Quartz", "Raven", "Slate", "Tundra" }; const char* keys[] { "Cmin", "D#min", "F#min", "Amin", "Gmaj", "Emin" };
    for (auto* p : packs)
    {
        const File d = root.getChildFile (p); const int bpm = 90 + (int) (String (p).hashCode() & 63); for (auto k : { "Kick", "Snare", "Clap", "Hi Hat", "Open Hat", "Crash", "Perc", "808" }) for (int i = 0; i < 40; ++i, ++n) sound (d.getChildFile (String ("Drum Kit/") + k + "s/" + k + " " + words[i % 20] + (i >= 20 ? " 2" : "") + ".wav"), 0.15 + (i % 7) * 0.13, 0, n);
        for (int i = 0; i < 20; ++i, ++n) { const double b = bpm + i % 5; const String name = String (words[i]) + " " + String ((int) b) + "BPM " + keys[i % 6]; sound (d.getChildFile ("Melody Loops/" + name + ".wav"), 240 / b * 4, b, n); if (i % 2 == 0) for (auto part : { "Bass", "Chords", "Lead", "Pad", "Piano" }) sound (d.getChildFile ("Melody Loops/STEMS/" + name + "/" + words[i] + " " + part + " " + String ((int) b) + "BPM.wav"), 240 / b * 4, b, ++n); midi (d.getChildFile ("MIDI/" + String (words[i]) + " Melody " + String ((int) b) + "BPM " + keys[i % 6] + ".mid"), b, 32, n++); }
        for (int i = 0; i < 14; ++i, ++n) { sound (d.getChildFile (String ("Drum Loops/Drum Loop ") + words[i] + " " + String (bpm) + "BPM.wav"), 240.0 / bpm * 2, bpm, n); sound (d.getChildFile (String ("Vocals/Vocal ") + words[i] + " " + String (bpm) + "BPM " + keys[i % 6] + ".wav"), 240.0 / bpm * 2, bpm, ++n); sound (d.getChildFile (String ("Pads/Pad ") + words[i] + " " + keys[i % 6] + ".wav"), 3, 0, ++n); sound (d.getChildFile (String ("FX/Riser ") + words[i] + ".wav"), 2, 0, ++n); sound (d.getChildFile (String ("FX/Impact ") + words[i] + ".wav"), 1.5, 0, ++n); sound (d.getChildFile (String ("Guitar Loops/Heavy Guitar Riff ") + words[i] + " " + String (bpm) + "BPM " + keys[i % 6] + ".wav"), 240.0 / bpm * 4, bpm, ++n); }
        for (int i = 0; i < 5; ++i, ++n) { const File f = d.getChildFile (String ("Serum Presets/Bass ") + words[i] + ".SerumPreset"); f.getParentDirectory().createDirectory(); f.replaceWithText (String::repeatedString ("preset ", 40)); }
    }
    return n;
}
}
