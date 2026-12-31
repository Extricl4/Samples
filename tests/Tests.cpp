// Checks the engine without a screen:  obs_tests [folder with samples]
#include "../Source/Library.h"
#include "../Source/Prefs.h"
#include "../Source/Player.h"
#include "../Source/Updater.h"
#include "../Source/Browse.h"
#include "BinaryData.h"
#include <juce_javascript/juce_javascript.h>
#include "Made.h"
#include "Web.h"
#include <iostream>
using namespace juce;

static int fails = 0, passes = 0;
static void check (bool ok, const String& what) { (ok ? passes : fails)++; if (! ok) std::cout << "  FAILED: " << what << std::endl; }
static void say (const String& s) { std::cout << s << std::endl; }

// ---- makes WAV files of every kind
static File writeWav (const File& dir, const String& name, int bits, bool isFloat, int channels, int rate, double seconds, double hz, bool ext = false, bool junk = false, int cut = 0)
{
    const File f = dir.getChildFile (name); f.getParentDirectory().createDirectory(); f.deleteFile(); FileOutputStream o (f); const int frames = roundToInt (seconds * rate), block = channels * bits / 8, bytes = frames * block, fmt = ext ? 40 : 16;
    o.write ("RIFF", 4); o.writeInt (20 + fmt + bytes + (junk ? 36 : 0)); o.write ("WAVE", 4); if (junk) { o.write ("JUNK", 4); o.writeInt (27); o.writeRepeatedByte (7, 28); }
    o.write ("fmt ", 4); o.writeInt (fmt); o.writeShort ((short) (ext ? 0xfffe : isFloat ? 3 : 1)); o.writeShort ((short) channels); o.writeInt (rate); o.writeInt (rate * block); o.writeShort ((short) block); o.writeShort ((short) bits); if (ext) { o.writeShort (22); o.writeShort ((short) bits); o.writeInt (3); o.writeShort ((short) (isFloat ? 3 : 1)); o.writeRepeatedByte (0, 14); }
    o.write ("data", 4); o.writeInt (bytes);
    for (int i = 0; i < frames - cut; ++i) for (int c = 0; c < channels; ++c)
    {
        const double v = 0.5 * std::sin (MathConstants<double>::twoPi * hz * i / rate) * (c == 0 ? 1.0 : -1.0);
        if (isFloat && bits == 32) o.writeFloat ((float) v); else if (isFloat) o.writeDouble (v); else if (bits == 8) o.writeByte ((char) (uint8) (128 + roundToInt (v * 127))); else if (bits == 16) o.writeShort ((short) roundToInt (v * 32767)); else if (bits == 24) { const int x = roundToInt (v * 8388607); o.writeByte ((char) x); o.writeByte ((char) (x >> 8)); o.writeByte ((char) (x >> 16)); } else o.writeInt ((int) (v * 2147483000.0));
    }
    o.flush(); return f;
}
static File writeMidi (const File& dir, const String& name, double bpm, int notes)
{
    MidiMessageSequence s; s.addEvent (MidiMessage::tempoMetaEvent (roundToInt (60000000 / bpm)), 0); for (int i = 0; i < notes; ++i) { s.addEvent (MidiMessage::noteOn (1, 60 + i % 12, (uint8) 100), i * 480.0); s.addEvent (MidiMessage::noteOff (1, 60 + i % 12), i * 480.0 + 400); }
    MidiFile m; m.setTicksPerQuarterNote (480); m.addTrack (s); const File f = dir.getChildFile (name); f.getParentDirectory().createDirectory(); f.deleteFile(); FileOutputStream o (f); m.writeTo (o, 1); return f;
}

// ---- listens: how loud is it, how long, and at what pitch
struct Heard { std::vector<float> l, r; double rate = 0; };
static double loudness (const std::vector<float>& v, int a, int b) { double s = 0; a = jlimit (0, (int) v.size(), a); b = jlimit (a, (int) v.size(), b); for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return b > a ? std::sqrt (s / (b - a)) : 0; }
static double pitchOf (const std::vector<float>& v, int a, int b, double rate)
{
    double best = 0, at = 0; for (double hz = 60; hz < 2000; hz *= 1.004) { double x = 0, y = 0; for (int i = a; i < b; i += 2) { const double w = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * (i - a) / (b - a)), p = MathConstants<double>::twoPi * hz * i / rate; x += v[(size_t) i] * w * std::cos (p); y += v[(size_t) i] * w * std::sin (p); } const double m = x * x + y * y; if (m > best) { best = m; at = hz; } } return at;
}
static float biggestJump (const std::vector<float>& v) { float m = 0; for (size_t i = 1; i < v.size(); ++i) m = jmax (m, std::abs (v[i] - v[i - 1])); return m; }
// plays in real time (the player loads on its own thread)
static Heard listen (Player& p, double rate, double seconds, Player::Host h = {}, int block = 512, std::function<void (double)> during = {})
{
    Heard o; o.rate = rate; AudioBuffer<float> b (2, block); const auto start = Time::getMillisecondCounterHiRes(); int64 done = 0;
    while (done < seconds * rate) { b.clear(); p.process (b, h); for (int i = 0; i < block; ++i) { o.l.push_back (b.getSample (0, i)); o.r.push_back (b.getSample (1, i)); } done += block; if (h.running) h.beat += block / rate * h.bpm / 60.0; if (during) during (done / rate); const double ahead = done / rate * 1000 / 4 - (Time::getMillisecondCounterHiRes() - start); if (ahead > 1) Thread::sleep ((int) ahead); }
    return o;
}
static double heardLength (const Heard& h) { int a = -1, b = 0; for (int i = 0; i < (int) h.l.size(); ++i) if (std::abs (h.l[(size_t) i]) > 0.002f || std::abs (h.r[(size_t) i]) > 0.002f) { if (a < 0) a = i; b = i; } return a < 0 ? 0 : (b - a) / h.rate; }
static int firstSound (const Heard& h) { for (int i = 0; i < (int) h.l.size(); ++i) if (std::abs (h.l[(size_t) i]) > 0.002f) return i; return -1; }

static Sound::Ptr sound (const File& f, const String& sec, double bpm = 0) { Sound::Ptr s = new Sound(); s->file = f; s->sec = sec; s->bpm = bpm; s->type = "Melodies"; s->name = f.getFileNameWithoutExtension(); return s; }

static void testReading (const File& dir)
{
    say ("Reading every kind of WAV"); String why; AudioInfo a;
    for (int bits : { 8, 16, 24, 32 }) for (int ch : { 1, 2, 4 }) for (bool ext : { false, true })
    {
        const auto f = writeWav (dir, "k" + String (bits) + String (ch) + (ext ? "e" : "") + ".wav", bits, false, ch, 44100, 0.5, 440, ext, ch == 2); check (readAudioInfo (f, a, why) && a.frames == 22050 && a.channels == ch && a.bits == bits && a.rate == 44100, f.getFileName() + " " + why + " " + String (a.frames));
        AudioSource2 s (f); std::vector<float> l (22050), r (22050); check (s.ok() && s.read (0, 22050, l.data(), r.data()) == 22050, "read " + f.getFileName()); const float want = 0.5f * std::sin (MathConstants<float>::twoPi * 440 * 1000 / 44100); check (std::abs (l[1000] - want) < 0.01f, "values " + f.getFileName() + " " + String (l[1000]) + " / " + String (want)); check (std::abs (r[1000] - (ch > 1 ? -want : want)) < 0.01f, "right side " + f.getFileName());
    }
    for (int bits : { 32, 64 }) { const auto f = writeWav (dir, "f" + String (bits) + ".wav", bits, true, 2, 48000, 0.5, 440); AudioSource2 s (f); std::vector<float> l (24000), r (24000); check (s.ok() && s.read (0, 24000, l.data(), r.data()) == 24000 && std::abs (l[1000] - 0.5f * std::sin (MathConstants<float>::twoPi * 440 * 1000 / 48000)) < 0.001f, "float " + String (bits)); }
    { const auto f = writeWav (dir, "short.wav", 24, false, 2, 44100, 1.0, 440, false, false, 20000); check (readAudioInfo (f, a, why) && a.frames == 24100, "a file that was cut short plays what is there"); AudioSource2 s (f); std::vector<float> l (44100), r (44100); check (s.read (0, 44100, l.data(), r.data()) == 24100, "no reading past the end"); }
    dir.getChildFile ("empty.wav").replaceWithText (""); check (! readAudioInfo (dir.getChildFile ("empty.wav"), a, why), "an empty file is reported"); dir.getChildFile ("junk.wav").replaceWithText ("this is not a sound at all, just some text to be read"); check (! readAudioInfo (dir.getChildFile ("junk.wav"), a, why), "a text file is reported"); check (! readAudioInfo (dir.getChildFile ("nothere.wav"), a, why), "a missing file is reported");
    { MemoryBlock b; writeWav (dir, "ok.wav", 16, false, 2, 44100, 0.1, 440).loadFileAsData (b); Random r (5); for (int i = 0; i < 400; ++i) { MemoryBlock c (b.getData(), (size_t) (12 + r.nextInt ((int) b.getSize() - 12))); for (int k = 0; k < 6; ++k) c[(size_t) r.nextInt (jmin (60, (int) c.getSize()))] = (char) r.nextInt (256); const auto f = dir.getChildFile ("broken.wav"); f.replaceWithData (c.getData(), c.getSize()); AudioSource2 s (f); std::vector<float> l (1000), q (1000); if (s.ok()) s.read (0, 1000, l.data(), q.data()); } check (true, "400 damaged files, no crash"); }
    { MidiSong m; const auto f = writeMidi (dir, "a.mid", 140, 16); check (readMidiSong (f, m, why) && m.notes.size() == 16 && std::abs (m.bpm - 140) < 0.01 && m.beats == 16, "midi " + String (m.beats) + " " + String (m.bpm)); }
}

static void testPlayer (const File& dir)
{
    say ("Playing"); const auto loop = writeWav (dir, "loop 120.wav", 24, false, 2, 44100, 4.0, 220); const auto shot = writeWav (dir, "shot.wav", 16, false, 1, 48000, 0.5, 440);
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        const String at = " at " + String (rate); Player::Settings s;
        { Player p; p.prepare (rate, 512); p.play (sound (shot, "one"), sound (shot, "one"), 0, s); const auto h = listen (p, rate, 1.2); check (std::abs (heardLength (h) - 0.5) < 0.02, "one-shot length" + at + " " + String (heardLength (h))); check (std::abs (pitchOf (h.l, firstSound (h) + 2000, firstSound (h) + 14000, rate) / 440 - 1) < 0.006, "one-shot pitch" + at); check (firstSound (h) / rate < 0.35, "starts quickly" + at + " " + String (firstSound (h) / rate)); check (! p.playing() && p.finished() == 1, "knows it ended" + at); }
        { Player p; p.prepare (rate, 512); s.matchTempo = true; s.tempo = 150; auto x = sound (loop, "loop", 120); p.play (x, x, 0, s); const auto h = listen (p, rate, 4.6); check (std::abs (p.length() - 3.2) < 0.01, "matched length says" + at + " " + String (p.length())); check (std::abs (heardLength (h) - 3.2) < 0.12, "matched loop length" + at + " " + String (heardLength (h))); const double hz = pitchOf (h.l, (int) rate, (int) (rate * 1.4), rate); check (std::abs (hz / 220 - 1) < 0.01, "matched loop keeps its pitch" + at + " " + String (hz)); check (loudness (h.l, (int) rate, (int) (rate * 2)) > 0.08, "matched loop is loud enough" + at); }
        { Player p; p.prepare (rate, 512); s.matchTempo = false; s.pitch = 12; auto x = sound (loop, "loop", 120); p.play (x, x, 0, s); const auto h = listen (p, rate, 4.8); const double hz = pitchOf (h.l, (int) rate, (int) (rate * 1.4), rate); check (std::abs (hz / 440 - 1) < 0.01, "loop an octave up" + at + " " + String (hz)); check (std::abs (heardLength (h) - 4.0) < 0.12, "and still as long" + at + " " + String (heardLength (h))); }
        { Player p; p.prepare (rate, 512); s.pitch = -12; auto x = sound (shot, "one"); p.play (x, x, 0, s); const auto h = listen (p, rate, 1.6); check (std::abs (heardLength (h) - 1.0) < 0.03, "one-shot an octave down is twice as long" + at + " " + String (heardLength (h))); }
    }
    {
        Player p; p.prepare (48000, 512); Player::Settings s; s.repeat = true; auto x = sound (shot, "one"); p.play (x, x, 0, s); const auto h = listen (p, 48000, 2.0); check (heardLength (h) > 1.6 && p.playing() && p.finished() == 0, "repeat keeps going"); p.stop(); const auto q = listen (p, 48000, 0.3); check (loudness (q.l, 4800, 14400) < 0.0001 && ! p.playing(), "stop stops"); check (biggestJump (q.l) < 0.06f, "stop has no click " + String (biggestJump (q.l)));
    }
    {
        Player p; p.prepare (48000, 256); auto x = sound (loop, "loop", 120); p.play (x, x, 0.5, {}); const auto h = listen (p, 48000, 3.0); check (std::abs (heardLength (h) - 2.0) < 0.03, "starts from the middle " + String (heardLength (h)));
        // fast listening: a new sound every 60 ms
        std::vector<Sound::Ptr> many; for (int i = 0; i < 20; ++i) many.push_back (sound (writeWav (dir, "m" + String (i) + ".wav", 24, false, 2, 44100, 2.0, 200 + i * 20), "loop", 120)); double next = 0; int n = 0; auto q = listen (p, 48000, 4.0, {}, 256, [&] (double t) { if (t > next) { next = t + 0.06; auto& s = many[(size_t) (n++ % 20)]; p.play (s, s, 0, {}); } }); check (n > 50 && loudness (q.l, 24000, 190000) > 0.1, "jumping quickly between sounds keeps playing"); check (biggestJump (q.l) < 0.35f, "and does not crackle " + String (biggestJump (q.l)));
    }
    {   // inside a song: comes in where the beat is, at real speed
        for (double bpm : { 150.0, 120.0 }) for (int block : { 256, 1024 })
        {
            const String at = " at " + String (bpm) + " / " + String (block); Player p; p.prepare (48000, block); Player::Settings s; s.matchTempo = true; Player::Host h { true, true, bpm, 9.5 }; AudioBuffer<float> b (2, block); double now = Time::getMillisecondCounterHiRes(); std::vector<float> out; double heardFrom = -1; auto x = sound (loop, "loop", 120); int n = 0;
            while (h.beat < 9.5 + 2.6 * bpm / 60) { if (h.beat > 9.9 && ! p.playing() && n == 0) { p.play (x, x, 0, s); n = 1; } b.clear(); p.process (b, h); if (heardFrom < 0 && b.getMagnitude (0, block) > 0.001f) heardFrom = h.beat; h.beat += block / 48000.0 * bpm / 60; now += block / 48.0; const double w = now - Time::getMillisecondCounterHiRes(); if (w > 1) Thread::sleep ((int) w); }
            const double want = std::fmod (h.beat, 8.0) / 8.0; check (std::abs (p.position() - want) < 0.004, "follows the song" + at + ": " + String (p.position(), 4) + " / " + String (want, 4)); check (heardFrom > 0 && (heardFrom - 9.9) * 60 / bpm < 0.2, "and comes in at once" + at + " " + String ((heardFrom - 9.9) * 60 / bpm, 3));
        }
    }
    {   // the slowest thing: a long, full MIDI file
        MidiMessageSequence q; Random r (3); for (int i = 0; i < 3600; ++i) { const int k = 36 + r.nextInt (50); q.addEvent (MidiMessage::noteOn (1, k, (uint8) 90), i * 160.0); q.addEvent (MidiMessage::noteOff (1, k), i * 160.0 + 900); } MidiFile m; m.setTicksPerQuarterNote (480); m.addTrack (q); const File f = dir.getChildFile ("long.mid"); { FileOutputStream o (f); m.writeTo (o, 1); }
        MidiSong song; String why; readMidiSong (f, song, why); Sound::Ptr x = sound (f, "midi"); for (auto inst : { "piano", "lute", "choir", "saw" }) { const auto t = Time::getMillisecondCounterHiRes(); double secs = 0; Player::renderNotes (song, *x, inst, 120, 0, 48000, [] (int, int, const float*, const float*) { return true; }, secs); say ("  " + String (inst) + ": " + String (secs, 0) + " s of notes made in " + String ((Time::getMillisecondCounterHiRes() - t) / 1000, 2) + " s"); }
    }
    {
        say ("MIDI instruments"); const auto m = writeMidi (dir, "tune.mid", 120, 8); auto x = sound (m, "midi");
        for (auto inst : { "piano", "lute", "choir", "saw" }) { Player p; p.prepare (48000, 512); Player::Settings s; s.instrument = inst; p.play (x, x, 0, s); const auto h = listen (p, 48000, 4.6); check (std::abs (p.length() - 4.0) < 0.02, String (inst) + " length " + String (p.length())); check (loudness (h.l, 4800, 180000) > 0.01, String (inst) + " is heard"); const double hz = pitchOf (h.l, firstSound (h) + 2400, firstSound (h) + 19000, 48000); check (std::abs (hz / 261.63 - 1) < 0.02 || std::abs (hz / 523.25 - 1) < 0.02 || std::abs (hz / 784.9 - 1) < 0.02, String (inst) + " plays the right note " + String (hz)); check (h.l.end() == std::find_if (h.l.begin(), h.l.end(), [] (float v) { return ! std::isfinite (v) || std::abs (v) > 1.0f; }), String (inst) + " stays below full volume"); }
    }
}

static void testFolder (const File& dir)
{
    say ("Sorting " + dir.getFullPathName()); const auto t = Time::getMillisecondCounterHiRes(); double last = 0; auto c = Library::scanNow ({ dir.getFullPathName() }, [&] (int a, int b) { if (a == b) last = Time::getMillisecondCounterHiRes(); return true; }); check (c != nullptr, "sorted"); if (c == nullptr) return;
    say ("  " + String ((int) c->sounds.size()) + " sounds, " + String (c->packs.size()) + " packs, " + String ((int) c->groups.size()) + " sets, " + String (c->broken) + " can't be played; read in " + String ((last - t) / 1000, 2) + " s, sorted in " + String ((Time::getMillisecondCounterHiRes() - last) / 1000, 2) + " s");
    for (auto& s : c->sounds) if (s->bad) say ("  can't play: " + s->file.getFileName() + " (" + s->why + ")");
    if (const String to = SystemStats::getEnvironmentVariable ("OBS_DUMP", {}); to.isNotEmpty()) { String o; for (auto& s : c->sounds) o << StringArray { s->id, s->name, s->title, s->tile, s->pill, s->form, String (s->bpm), s->key, String (s->parts), s->group >= 0 ? c->groups[(size_t) s->group].name : String(), String (s->twin), String (s->seconds, 6), String (s->midiBpm, 3) }.joinIntoString ("\t") << "\n"; File (to).replaceWithText (o, false, false, "\n"); }
    std::map<String, int> tiles; int loops = 0, timed = 0, fit = 0; for (auto& s : c->sounds) { ++tiles[s->tile]; check (s->name.isNotEmpty() && s->pack.isNotEmpty() && s->tile.isNotEmpty(), "named " + s->id); if (s->isLoop()) { ++loops; if (s->seconds > 0) ++timed; if (s->fits) ++fit; } } String line; for (auto& x : tiles) line << x.first << " " << x.second << "  "; say ("  " + line); say ("  loops with a tempo " + String (loops) + ", checked by their length " + String (fit));
    // play a little of every single one
    const auto p0 = Time::getMillisecondCounterHiRes(); int silent = 0, played = 0; std::vector<float> l (48000), r (48000); for (auto& s : c->sounds) if (s->isAudio() && ! s->bad) { AudioSource2 a (s->file); bool ok = a.ok(); float top = 0; if (ok) { for (int64 at = 0; at < a.info().frames && top < 0.0005f; at += 48000) { const int n = a.read (at, 48000, l.data(), r.data()); if (n <= 0) { ok = false; break; } for (int i = 0; i < n; ++i) { top = jmax (top, std::abs (l[(size_t) i]), std::abs (r[(size_t) i])); if (! std::isfinite (l[(size_t) i])) ok = false; } } } check (ok, "plays " + s->file.getFileName()); ++played; if (top < 0.0005f) { ++silent; say ("  silent: " + s->file.getFileName()); } } say ("  played " + String (played) + " in " + String ((Time::getMillisecondCounterHiRes() - p0) / 1000, 1) + " s, silent " + String (silent));
    int notes = 0; for (auto& s : c->sounds) if (s->sec == "midi") { MidiSong m; String why; check (readMidiSong (s->file, m, why), "midi " + s->file.getFileName() + " " + why); notes += (int) m.notes.size(); } say ("  MIDI notes " + String (notes));
}

static void testLibrary (const File& dir, const File& tmp)
{
    say ("Finding, remembering and finding again"); ignoreUnused (tmp); Library::dataFolder().deleteRecursively();
    auto wait = [] (Library& l) { for (int i = 0; i < 4000 && (l.busy() || ! l.loadedOnce()); ++i) Thread::sleep (10); }; size_t n = 0; std::vector<String> before;
    { Library l; const auto t = Time::getMillisecondCounterHiRes(); l.setFolders ({ dir.getFullPathName() }); wait (l); n = l.get()->sounds.size(); say ("  first time " + String ((Time::getMillisecondCounterHiRes() - t) / 1000, 2) + " s, " + String ((int) n) + " sounds"); check (n > 0, "found sounds"); for (auto& s : l.get()->sounds) before.push_back (s->id + s->name + s->tile + String (s->bpm) + s->key + String (s->seconds) + String (s->group)); }
    { Library l; const auto t = Time::getMillisecondCounterHiRes(); l.setFolders ({ dir.getFullPathName() }); while (! l.loadedOnce()) Thread::sleep (2); say ("  next time shown after " + String ((Time::getMillisecondCounterHiRes() - t) / 1000, 2) + " s"); wait (l); say ("  and checked after " + String ((Time::getMillisecondCounterHiRes() - t) / 1000, 2) + " s, remembered in " + File::descriptionOfSizeInBytes (Library::dataFolder().getChildFile ("library.bin").getSize())); auto c = l.get(); bool same = c->sounds.size() == before.size(); for (size_t i = 0; same && i < before.size(); ++i) { auto& s = c->sounds[i]; same = before[i] == s->id + s->name + s->tile + String (s->bpm) + s->key + String (s->seconds) + String (s->group); } check (same, "remembers everything exactly");
      const auto extra = dir.getChildFile ("Zz New Pack/Kicks/ZNP_Kick_Test.wav"); writeWav (extra.getParentDirectory(), extra.getFileName(), 16, false, 1, 44100, 0.2, 60); l.lookAgain(); Thread::sleep (50); wait (l); check (l.get()->sounds.size() == n + 1, "a new file appears"); extra.getParentDirectory().getParentDirectory().deleteRecursively(); l.lookAgain(); Thread::sleep (50); wait (l); check (l.get()->sounds.size() == n, "and goes away again"); }
}

// the app's list of categories has to be the one the sorting uses
static void testKinds()
{
    say ("Categories"); JavascriptEngine js; js.execute (String::fromUTF8 (BinaryData::Sort_js, BinaryData::Sort_jsSize)); const var v = JSON::parse (js.evaluate ("tiles()").toString()); check (v.size() == (int) kinds().size(), "as many categories: " + String (v.size()) + " " + String ((int) kinds().size()));
    for (int i = 0; i < v.size(); ++i) { const var t = v[i]; bool found = false; for (auto& k : kinds()) if (t[0].toString() == k.id) { found = true; check (t[1].toString() == k.name, "same name for " + String (k.id)); StringArray a, b; for (int n = 0; n < t[2].size(); ++n) a.add (t[2][n].toString()); for (auto* w : k.words) b.add (w); check (a == b, "same sub categories in " + String (k.name) + ": " + a.joinIntoString (", ") + " | " + b.joinIntoString (", ")); } check (found, "the app knows " + t[0].toString()); }
}

static void testPrefs()
{
    say ("Favourites and folders"); Library::dataFolder().getChildFile ("settings.json").deleteFile(); { Prefs p; p.setFav ("a/b.wav", true); p.setFav ("p|Pack", true); p.folders.push_back ({ "f1", "My beat", { "a/b.wav", "c.wav" } }); p.tempo = 97.5; p.roots.add ("/x"); p.changed(); p.saveNow(); }
    { Prefs p; check (p.isFav ("a/b.wav") && p.isFav ("p|Pack") && ! p.isFav ("c.wav"), "favourites are kept"); check (p.folders.size() == 1 && p.folders[0].name == "My beat" && p.folders[0].sounds.size() == 2, "folders are kept"); check (p.tempo == 97.5 && p.roots.size() == 1, "settings are kept"); }
    Library::dataFolder().getChildFile ("settings.json").replaceWithText ("{ broken"); { Prefs p; check (p.folders.empty(), "a broken settings file does no harm"); }
}

static void testUpdates (const File& tmp)
{
    say ("Updates"); using U = Updater; const File keep = tmp.getChildFile ("update"), home = tmp.getChildFile ("my app"); home.createDirectory(); const File app = home.getChildFile ("Obsidian Samples.exe"); auto text = [] (const File& f) { return f.loadFileAsString(); };
    auto until = [] (Updater& u, std::initializer_list<U::State> s, int ms = 8000) { for (int i = 0; i < ms / 5; ++i) { for (auto x : s) if (u.state() == x) return true; Thread::sleep (5); } return false; }; const std::map<String, String> good { { "Obsidian Samples.exe", "new app" }, { "Obsidian Samples.vst3/Contents/x86_64-win/Obsidian Samples.vst3", "new plugin" }, { "READ ME.txt", "hello" } };
    Prefs prefs; prefs.app = app.getFullPathName(); Web web; const auto from = web.at ("update.json");
    { U u (prefs, 7, from, keep); u.look(); check (until (u, { U::offline }), "nothing there: says so"); }
    web.offer (7, Web::zip (good)); { U u (prefs, 7, from, keep); u.look(); check (until (u, { U::newest }) && ! u.waiting(), "the same version is the newest"); } web.offer (6, Web::zip (good)); { U u (prefs, 7, from, keep); u.look(); check (until (u, { U::newest }), "an older one is never offered"); }
    web.put ("update.json", String ("<html>no</html>")); { U u (prefs, 7, from, keep); u.look(); check (until (u, { U::newest }) && ! u.waiting(), "nonsense is ignored"); }
    web.offer (8, Web::zip (good), "http://127.0.0.1"); { U u (prefs, 7, from, keep); u.look(); check (until (u, { U::newest }), "a bad fingerprint is ignored"); }
    web.offer (8, Web::zip (good), {}, "http://example.com/update-8.zip"); { U u (prefs, 7, from, keep); u.look(); check (until (u, { U::newest }), "a download from anywhere else is ignored"); }
    web.offer (8, Web::zip (good), String::repeatedString ("ab", 32)); { U u (prefs, 7, from, keep); u.look(); check (until (u, { U::offline }) && ! keep.getChildFile ("8").exists(), "a changed download is thrown away"); }
    web.offer (8, Web::zip (good)); web.cut = true; { U u (prefs, 7, from, keep); u.look(); check (until (u, { U::offline }) && ! keep.getChildFile ("8").exists(), "half a download is thrown away"); } web.cut = false;
    { auto bad = good; bad["../../escaped.txt"] = "x"; web.offer (8, Web::zip (bad)); U u (prefs, 7, from, keep); u.look(); check (until (u, { U::offline }) && ! tmp.getChildFile ("escaped.txt").exists() && ! keep.getChildFile ("8").exists(), "a zip that writes elsewhere is refused"); }
    { auto bad = good; bad.erase ("Obsidian Samples.exe"); web.offer (8, Web::zip (bad)); U u (prefs, 7, from, keep); u.look(); check (until (u, { U::offline }), "a zip without the app is refused"); }
    { String big; Random x (3); for (int i = 0; i < 60000; ++i) big << String::charToString ((juce_wchar) ('a' + x.nextInt (26))); auto b = good; b["big"] = big; web.offer (8, Web::zip (b)); web.slow = 20; auto u = std::make_unique<U> (prefs, 7, from, keep); u->look(); check (until (*u, { U::getting }), "getting it"); Thread::sleep (300); const auto t = Time::getMillisecondCounterHiRes(); u.reset(); check (Time::getMillisecondCounterHiRes() - t < 1500, "closing in the middle of a download doesn't wait: " + String (Time::getMillisecondCounterHiRes() - t)); web.slow = 0; check (! keep.getChildFile ("8/complete.txt").exists(), "and nothing half is kept"); }
    web.offer (8, Web::zip (good)); app.replaceWithText ("old app"); { U u (prefs, 7, from, keep); u.isApp = true; u.look(); check (until (u, { U::ready }), "a newer one is fetched"); check (u.offered() == "1.8" && u.version() == "1.7" && u.notes().size() == 2, "with its number and what is new"); check (text (app) == "old app", "nothing changes before you press"); const int n = web.asked; u.look(); Thread::sleep (300); check (until (u, { U::ready }) && web.asked == n + 1, "looking again doesn't get it twice"); }
    { U u (prefs, 7, from, keep); u.isApp = true; const int n = web.asked; u.look(); check (until (u, { U::ready }) && web.asked == n + 1, "and it is still there the next time"); if (! U::plugin().exists()) { u.install(); check (until (u, { U::restart }) && text (app) == "new app", "the app is replaced: " + u.problem()); check (home.getNumberOfChildFiles (File::findFiles) == 1, "and leaves nothing behind"); U p (prefs, 7, from, keep); p.look(); check (until (p, { U::ready, U::restart }), "the plugin knows too"); } }
    { U u (prefs, 8, from, keep); u.look(); check (until (u, { U::newest }) && ! keep.getChildFile ("8").exists(), "afterwards the download is cleaned away"); }
    web.offer (9, Web::zip (good)); { U u (prefs, 8, from, keep); u.look(); check (until (u, { U::ready }), "the next one"); web.offer (10, Web::zip (good)); u.look(); check (until (u, { U::ready }) , "and one after that"); for (int i = 0; i < 400 && u.offered() != "1.10"; ++i) Thread::sleep (5); check (until (u, { U::ready }) && u.offered() == "1.10" && ! keep.getChildFile ("9").exists(), "only the newest is kept"); }
    { const File a = home.getChildFile ("a.txt"), b = home.getChildFile ("sub/b.txt"); a.replaceWithText ("A"); check (U::swap (a, b) && text (b) == "A", "a file into a new folder"); a.replaceWithText ("AA"); check (U::swap (a, b) && text (b) == "AA", "and over the old one"); check (! U::swap (home.getChildFile ("none"), b) && text (b) == "AA", "a missing file changes nothing"); }
}

// packs from Ghosthack have their own way of writing names; and one pack's wrong keys are put right
static void testGhosthack (const File& tmp)
{
    say ("Ghosthack names"); const File dir = tmp.getChildFile ("Ghosthack"); struct X { const char *file, *name, *tile, *pill, *key; int bpm; }; const X want[] {
        { "Ghosthack - Cinematic Essentials - Braams Vol. 2/Braams/Ghosthack-CE_Braaam_Key A#_Annihilate.wav", "Braam Annihilate", "FX", "Braams", "A#", 0 },
        { "Ghosthack - Cinematic Essentials - Drones Vol. 2/Drones/Ghosthack-CE_Drone_Apocalypse_Key Atonal.wav", "Drone Apocalypse", "Texture", "Drones", "", 0 },
        { "Ghosthack - Cinematic Essentials - Risers/Long/Ghosthack-CE_Riser_Black Hole.wav", "Riser Black Hole", "FX", "Going up", "", 0 },
        { "Ghosthack - Tension SFX Volume 2/Loops/Pulse Loops/Ghosthack-TSFX2_Pulse Loop_120_Compulsion_F.wav", "Pulse loop Compulsion", "FX", "Loops", "F", 120 },
        { "Ghosthack - Tension SFX Volume 2/One Shots/Synth SFX/Ghosthack-TSFX2_Synth_Emission_C(2).wav", "Synth Emission", "FX", "Abstract", "C", 0 },
        { "Ghosthack - Tension SFX Volume 2/One Shots/Atmospheres/Ghosthack-TSFX2_Atmosphere_Break Down_C.wav", "Atmosphere Break Down", "Texture", "Atmospheres", "C", 0 },
        { "Ghosthack - Trepidation Dark Horror FX/Loops (Bonus)/120_Dark Tension_F Minor_2.wav", "Dark Tension 2", "FX", "Loops", "Fm", 120 },
        { "Ghosthack - Trepidation Dark Horror FX/Tonal Drones/Rythmic Drone_C.wav", "Rhythmic Drone", "Texture", "Drones", "C", 0 },
        { "Ghosthack - Trepidation Dark Horror FX/Foley Ambience/Ambient Foley/Ambient Foley (12).wav", "Foley 12", "Texture", "Foley", "", 0 },
        { "Ghosthack - Cinematic Orchestra/Loops/Harp/GH_FS_Harp_ 10_120_Abmajor_Harp.wav", "Harp 10", "Melody", "Strings", "G#", 120 },
        { "Ghosthack - Cinematic Orchestra/Loops/Strings/GH_FS_Strings_ 33_120_Cm_Strings-1.wav", "Strings 33 (2)", "Melody", "Strings", "Em", 120 },
        { "Ghosthack - Cinematic Orchestra/One Hits/Piano/GH_FS_Piano One Hits_ 10_Dm6.wav", "Piano chord 10 C#m6", "Melody", "Piano", "C#m", 0 },
        { "Ghosthack - Cinematic Orchestra/One Hits/Guitar/GH_FS_Guitar One Hits_ 2_cma713.wav", "Guitar chord 2 Cmaj7/13", "Guitar", "Single notes", "C", 0 },
        { "Ghosthack - Cinematic Orchestra/Song Kits/Song Kit 05 - 140BPM Ebmaj/#GS_FS_ 140_Ebmaj_FULL TRACK.wav", "Orchestra song 5", "More", "Full tracks", "G#m", 140 },
        { "Ghosthack - Cinematic Orchestra/Song Kits/Song Kit 05 - 140BPM Ebmaj/GS_FS_ 140_Ebmaj_Brass-1.wav", "Orchestra song 5 Brass 2", "Melody", "Flutes & brass", "G#m", 140 } };
    for (auto& x : want) { const String f (x.file); writeWav (dir.getChildFile (f.upToLastOccurrenceOf ("/", false, false)), f.fromLastOccurrenceOf ("/", false, false), 24, false, 2, 48000, x.bpm == 120 ? 2.0 : 0.3, 200); } dir.getChildFile ("Ghosthack - Cinematic Orchestra/License.txt").replaceWithText ("x");
    auto look = [&] (const String& root, const String& from) { auto c = Library::scanNow ({ root }); check (c != nullptr && c->sounds.size() == (size_t) numElementsInArray (want), "all of them, " + from); if (c == nullptr) return; for (auto& x : want) { const String file = String (x.file).fromLastOccurrenceOf ("/", false, false); bool found = false; for (auto& s : c->sounds) if (s->file.getFileName() == file) { found = true; const String key = s->key; check (s->title == x.name && s->tile == x.tile && s->pill == x.pill && key == x.key && roundToInt (s->bpm) == x.bpm, from + ": " + file + " -> " + s->title + " | " + s->tile + " / " + s->pill + " | " + String (s->bpm) + " " + key); } check (found, "found " + file); } check (c->packs.size() == 6, "six packs, " + from + ": " + c->packs.joinIntoString (", ")); };
    look (dir.getFullPathName(), "the folder itself"); const File up = tmp.getChildFile ("Everything"); up.createDirectory(); dir.moveFileTo (up.getChildFile ("Ghosthack")); look (up.getFullPathName(), "a folder above it"); up.deleteRecursively();
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const File tmp = File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("obsidian samples test", {}); tmp.createDirectory(); StringArray args (argv + 1, argc - 1); const bool all = ! args.contains ("folder"); if (args[0] == "make") { const File f = File::getCurrentWorkingDirectory().getChildFile (args[1]); say ("made " + String (made::library (f)) + " sounds in " + f.getFullPathName()); return 0; }
    if (all) { testReading (tmp); testPlayer (tmp); testPrefs(); testKinds(); testUpdates (tmp); testGhosthack (tmp); }
    // a small pack made here, with a wrong tempo in one name
    const File made = tmp.getChildFile ("Samples"); for (auto n : { "Test Kit/Kicks/TK_Kick_01.wav", "Test Kit/Snares/TK_Snare_Hard.wav", "Test Kit/808s/TK_808_Deep_C.wav" }) writeWav (made, n, 24, false, 2, 44100, 0.6, 80); writeWav (made, "Test Kit/Melody Loops/TK_Night_140BPM_Amin.wav", 16, false, 2, 44100, 240.0 / 140 * 4, 220); writeWav (made, "Test Kit/Melody Loops/TK_Wrong_90BPM_C#min.wav", 16, false, 2, 44100, 240.0 / 89 * 8, 220); writeMidi (made, "Test Kit/MIDI/TK_Chords_120BPM_Dmin.mid", 120, 16); made.getChildFile ("Test Kit/Broken/TK_Broken.wav").create(); made.getChildFile ("Test Kit/readme.txt").replaceWithText ("hello");
    if (all)
    {
        auto c = Library::scanNow ({ made.getFullPathName() }); check (c != nullptr && c->sounds.size() == 7, "small pack: 7 sounds"); if (c != nullptr) for (auto& s : c->sounds) { say ("  " + s->name + " | " + s->tile + " / " + s->pill + " | " + s->sec + " | " + String (s->bpm) + " " + s->key + " | " + s->pack + (s->bad ? " | can't play" : "")); if (s->name.contains ("Wrong")) check (s->bpm == 89, "wrong tempo is put right"); if (s->name.contains ("Kick")) check (s->tile == "Drums", "kick is in Drums"); if (s->file.getFileName().contains ("Broken")) check (s->bad, "broken file is noticed"); }
        testLibrary (made, tmp);
    }
    for (auto& a : args) if (a != "folder") { const File f = File::getCurrentWorkingDirectory().getChildFile (a); testFolder (f); testLibrary (f, tmp); }
    tmp.deleteRecursively(); say (fails == 0 ? "ALL GOOD: " + String (passes) + " checks" : String (fails) + " FAILED, " + String (passes) + " good"); return fails == 0 ? 0 : 1;
}
