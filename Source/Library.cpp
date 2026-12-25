#include "Library.h"
#include <juce_javascript/juce_javascript.h>
#include <BinaryData.h>

using namespace juce;

// ---------------------------------------------------------------- audio files
static bool readWavHeader (InputStream& in, AudioInfo& o, String& why)
{
    char tag[4]; const int64 size = in.getTotalLength();
    auto is = [&] (const char* t) { return std::memcmp (tag, t, 4) == 0; };
    if (in.read (tag, 4) != 4 || ! (is ("RIFF") || is ("RF64"))) { why = "not a WAV file"; return false; }
    in.readInt(); if (in.read (tag, 4) != 4 || ! is ("WAVE")) { why = "not a WAV file"; return false; }
    int block = 0, format = 0; int64 bytes = -1, big = 0;
    while (in.getPosition() + 8 <= size)
    {
        if (in.read (tag, 4) != 4) break;
        const int64 length = (uint32) in.readInt(), start = in.getPosition();
        if (is ("ds64")) { in.readInt64(); big = in.readInt64(); }
        else if (is ("fmt "))
        {
            format = (uint16) in.readShort(); o.channels = (uint16) in.readShort(); o.rate = in.readInt(); in.readInt(); block = (uint16) in.readShort(); o.bits = (uint16) in.readShort();
            if (format == 0xfffe && length >= 26) { in.readShort(); in.readShort(); in.readInt(); format = (uint16) in.readShort(); }
        }
        else if (is ("data")) { o.dataAt = start; bytes = length == 0xffffffffLL && big > 0 ? big : length; if (block > 0) break; }
        if (length <= 0 && ! is ("data")) { if (! in.setPosition (start)) break; continue; }
        if (! in.setPosition (start + length + (length & 1))) break;
    }
    if (bytes < 0 || block <= 0 || o.rate <= 0 || o.channels <= 0) { why = "the file is damaged"; return false; }
    bytes = jmin (bytes, size - o.dataAt);                     // a file cut short still plays what is there
    o.isFloat = format == 3; o.isWav = (format == 1 && (o.bits == 8 || o.bits == 16 || o.bits == 24 || o.bits == 32)) || (format == 3 && (o.bits == 32 || o.bits == 64));
    if (o.isWav && block != o.channels * o.bits / 8) o.isWav = false;
    o.frames = bytes / block; if (o.frames <= 0) { why = "the file has no sound in it"; return false; }
    return true;
}

static AudioFormatManager& formats() { static AudioFormatManager m; static const bool once = [] { m.registerBasicFormats(); return true; }(); ignoreUnused (once); return m; }

bool readAudioInfo (const File& f, AudioInfo& o, String& why)
{
    if (f.hasFileExtension ("wav"))
    {
        FileInputStream raw (f); if (! raw.openedOk()) { why = "the file can't be opened"; return false; }
        BufferedInputStream in (&raw, 4096, false); if (! readWavHeader (in, o, why)) return false; if (o.isWav) return true;
    }
    static CriticalSection one; std::unique_ptr<AudioFormatReader> r; { const ScopedLock l (one); r.reset (formats().createReaderFor (f)); }
    if (r == nullptr || r->lengthInSamples <= 0) { if (why.isEmpty()) why = "this kind of file can't be played"; return false; }
    o.channels = (int) r->numChannels; o.rate = (int) r->sampleRate; o.bits = (int) r->bitsPerSample; o.frames = r->lengthInSamples; o.isWav = false; return true;
}

AudioSource2::AudioSource2 (const File& f)
{
    String why; if (! readAudioInfo (f, inf, why)) return;
    if (inf.isWav) { map = std::make_unique<MemoryMappedFile> (f, MemoryMappedFile::readOnly); good = map->getData() != nullptr && (int64) map->getSize() >= inf.dataAt + inf.frames * inf.channels * (inf.bits / 8); }
    if (! good) { map.reset(); inf.isWav = false; static CriticalSection one; const ScopedLock l (one); reader.reset (formats().createReaderFor (f)); good = reader != nullptr; }
}

int AudioSource2::read (int64 frame, int count, float* left, float* right)
{
    if (! good || frame < 0) return 0; count = (int) jlimit<int64> (0, count, inf.frames - frame); if (count <= 0) return 0;
    if (map == nullptr)
    {
        tmp.setSize (jmax (2, inf.channels), count, false, false, true); tmp.clear(); reader->read (&tmp, 0, count, frame, true, true);
        FloatVectorOperations::copy (left, tmp.getReadPointer (0), count); FloatVectorOperations::copy (right, tmp.getReadPointer (inf.channels > 1 ? 1 : 0), count); return count;
    }
    const int width = inf.bits / 8, step = width * inf.channels; const auto* p = static_cast<const uint8*> (map->getData()) + inf.dataAt + frame * step; const int second = inf.channels > 1 ? width : 0;
    auto each = [&] (auto get) { for (int i = 0; i < count; ++i, p += step) { left[i] = get (p); right[i] = second ? get (p + second) : left[i]; } };
    if (inf.isFloat && width == 4) each ([] (const uint8* q) { float v; std::memcpy (&v, q, 4); return std::isfinite (v) ? v : 0.0f; });
    else if (inf.isFloat)          each ([] (const uint8* q) { double v; std::memcpy (&v, q, 8); return std::isfinite (v) ? (float) v : 0.0f; });
    else if (width == 3)           each ([] (const uint8* q) { return (float) ((int32) ((uint32) q[0] << 8 | (uint32) q[1] << 16 | (uint32) q[2] << 24)) * (1.0f / 2147483648.0f); });
    else if (width == 2)           each ([] (const uint8* q) { return (float) (int16) (q[0] | q[1] << 8) * (1.0f / 32768.0f); });
    else if (width == 4)           each ([] (const uint8* q) { int32 v; std::memcpy (&v, q, 4); return (float) v * (1.0f / 2147483648.0f); });
    else                           each ([] (const uint8* q) { return ((float) q[0] - 128.0f) * (1.0f / 128.0f); });
    return count;
}

// ---------------------------------------------------------------- MIDI files
bool readMidiSong (const File& f, MidiSong& o, String& why)
{
    FileInputStream in (f); MidiFile m; if (! in.openedOk() || ! m.readFrom (in)) { why = "the MIDI file is damaged"; return false; }
    const double ticks = m.getTimeFormat() > 0 ? m.getTimeFormat() : 480.0;
    for (int t = 0; t < m.getNumTracks(); ++t)
    {
        double at[16][128]; uint8 vel[16][128]; for (auto& c : at) for (auto& n : c) n = -1.0;
        auto close = [&] (int c, int n, double when) { if (at[c][n] < 0) return; o.notes.push_back ({ (float) (at[c][n] / ticks), (float) jmax (0.05, (when - at[c][n]) / ticks), (uint8) n, vel[c][n] }); o.beats = jmax (o.beats, when / ticks); at[c][n] = -1.0; };
        double last = 0;
        for (auto* e : *m.getTrack (t))
        {
            const auto& msg = e->message; const double when = msg.getTimeStamp(); last = jmax (last, when);
            if (msg.isTempoMetaEvent() && o.bpm <= 0) { const double s = msg.getTempoSecondsPerQuarterNote(); if (s > 0) o.bpm = 60.0 / s; }
            if (msg.isNoteOnOrOff()) { const int c = msg.getChannel() - 1, n = msg.getNoteNumber(); close (c, n, when); if (msg.isNoteOn()) { at[c][n] = when; vel[c][n] = (uint8) msg.getVelocity(); } }
        }
        for (int c = 0; c < 16; ++c) for (int n = 0; n < 128; ++n) close (c, n, last);
    }
    if (o.notes.empty()) { why = "there are no notes in it"; return false; }
    std::sort (o.notes.begin(), o.notes.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    for (auto& n : o.notes) { o.lowest = jmin (o.lowest, (int) n.pitch); o.highest = jmax (o.highest, (int) n.pitch); }
    o.beats = std::ceil (jmax (1.0, o.beats) - 0.01); return true;
}

// ---------------------------------------------------------------- shapes
std::shared_ptr<const Sound::Shape> Library::makeShape (const Sound& s, int columns)
{
    auto o = std::make_shared<Sound::Shape>(); String why;
    if (s.sec == "midi")
    {
        MidiSong m; if (! readMidiSong (s.file, m, why)) return o; std::map<std::pair<int, int>, MidiNote> seen; const double grid = columns < 200 ? 160.0 : 2000.0;      // only notes that can be told apart
        for (auto& n : m.notes) { auto& k = seen.try_emplace ({ roundToInt (n.start / m.beats * grid), n.pitch }, n).first->second; k.length = jmax (k.length, n.length); }
        const int span = m.highest - m.lowest + 1, rows = jmax (12, span); const float pad = (float) (rows - span) * 0.5f, h = 1.0f / (float) rows;
        for (auto& k : seen) { auto& n = k.second; o->up.addRectangle ((float) (n.start / m.beats), ((float) (m.highest - n.pitch) + pad) * h + h * 0.08f, jmax (0.004f, (float) (n.length / m.beats * 0.93)), h * 0.84f); } return o;
    }
    AudioSource2 src (s.file); if (! src.ok()) return o; const int64 n = src.info().frames; std::vector<float> l (4096), r (4096), up ((size_t) columns), down ((size_t) columns); float top = 0.0001f;
    // long files are looked at in slices, so even a full track is quick
    const int64 per = jmax<int64> (1, n / columns); const int look = (int) jmin<int64> (per, columns > 200 ? 2048 : 3072);
    for (int c = 0; c < columns; ++c)
    {
        const int64 from = n * c / columns, to = jmax (from + 1, n * (c + 1) / columns); float hi = 0, lo = 0;
        const int slices = per > look ? 3 : 1; for (int k = 0; k < slices; ++k)
        {
            int64 at = from + (to - from) * k / slices; int64 left = jmin<int64> (to - at, slices > 1 ? look / 2 : to - from);
            while (left > 0) { const int got = src.read (at, (int) jmin<int64> (left, 4096), l.data(), r.data()); if (got <= 0) break; for (int i = 0; i < got; ++i) { const float a = 0.5f * (l[(size_t) i] + r[(size_t) i]), b = std::abs (l[(size_t) i]) > std::abs (r[(size_t) i]) ? l[(size_t) i] : r[(size_t) i], v = std::abs (a) > 0.5f * std::abs (b) ? a : b; hi = jmax (hi, v); lo = jmin (lo, v); } at += got; left -= got; }
        }
        up[(size_t) c] = hi; down[(size_t) c] = -lo; top = jmax (top, hi, -lo);
    }
    const float g = 0.475f / jmax (top, 0.02f); o->up.startNewSubPath (0, 0.5f); o->down.startNewSubPath (0, 0.5f);
    for (int c = 0; c < columns; ++c) { const float x = (float) c / (float) (columns - 1); o->up.lineTo (x, 0.49f - up[(size_t) c] * g); o->down.lineTo (x, 0.51f + down[(size_t) c] * g); }
    for (auto* p : { &o->up, &o->down }) { p->lineTo (1, 0.5f); p->closeSubPath(); }
    return o;
}

// the newest wish comes first, and rows that were only scrolled past are forgotten
void Library::wantShape (Sound* s, bool big)
{
    if (s == nullptr || s->bad || s->sec == "preset") return; const int bit = big ? 2 : 1; if ((s->asked.fetch_or (bit) & bit) != 0) return;
    { const ScopedLock l (wantLock); wanted.push_back ({ s, big }); if (wanted.size() > 60) { auto& old = wanted.front(); old.sound->asked &= ~(old.big ? 2 : 1); wanted.erase (wanted.begin()); } }
    painters.addJob ([this] { paintOne(); });
}

void Library::paintOne()
{
    Want w; { const ScopedLock l (wantLock); if (wanted.empty()) return; w = wanted.back(); wanted.pop_back(); }
    if (auto shape = makeShape (*w.sound, w.big ? 420 : 140)) { w.sound->setShape (shape, w.big); ++shapes; }
}

// ---------------------------------------------------------------- finding
File Library::dataFolder() { return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Obsidian Samples"); }
bool Library::isSound (const File& f) { return f.hasFileExtension ("wav;aif;aiff;mp3;flac;ogg;mid;midi;serumpreset;fxp;vital") && ! f.getFileName().startsWithChar ('.'); }

std::vector<Library::Found> Library::findFiles (const StringArray& roots, Thread* t)
{
    std::vector<Found> all; std::unordered_map<String, bool> seen;
    for (auto& path : roots)
    {
        const File root (path); std::vector<Found> here; StringArray names;
        auto take = [&] (const File& f, const String& rel, int64 size, int64 time) { here.push_back ({ f, {}, size, time }); names.add (rel); };
        if (root.existsAsFile()) { if (isSound (root)) take (root, root.getFileName(), root.getSize(), root.getLastModificationTime().toMilliseconds()); }
        else for (const auto& e : RangedDirectoryIterator (root, true, "*", File::findFiles, File::FollowSymlinks::no))
        {
            if (t != nullptr && t->threadShouldExit()) return {}; const File f = e.getFile(); if (! isSound (f)) continue;
            take (f, root.getFileName() + "/" + f.getRelativePathFrom (root).replaceCharacter ('\\', '/'), e.getFileSize(), e.getModificationTime().toMilliseconds());
        }
        std::vector<int> order (here.size()); std::iota (order.begin(), order.end(), 0); std::sort (order.begin(), order.end(), [&] (int a, int b) { return names[a].compareNatural (names[b]) < 0; });
        for (int i : order) { auto f = here[(size_t) i]; f.path = names[i]; if (seen.emplace (f.file.getFullPathName(), true).second) all.push_back (f); }
    }
    return all;
}

String Library::stamp (const std::vector<Found>& f) { uint64 h = 1469598103934665603ull; auto mix = [&] (uint64 v) { h = (h ^ v) * 1099511628211ull; }; for (auto& x : f) { mix ((uint64) x.path.hashCode64()); mix ((uint64) x.size); mix ((uint64) x.time); } return String::toHexString ((int64) h) + "-" + String ((int) f.size()); }

Library::Facts Library::readFacts (const Found& f)
{
    Facts o; if (f.file.hasFileExtension ("mid;midi")) { MidiSong m; if (readMidiSong (f.file, m, o.why)) { o.beats = m.beats; o.bpm = m.bpm; } else o.bad = true; return o; }
    if (f.file.hasFileExtension ("serumpreset;fxp;vital")) { o.bad = f.size < 32; if (o.bad) o.why = "the preset is empty"; return o; }
    AudioInfo a; if (readAudioInfo (f.file, a, o.why)) { o.seconds = a.seconds(); o.rate = a.rate; o.bits = a.bits; o.channels = a.channels; } else o.bad = true; return o;
}

// ---------------------------------------------------------------- sorting
Collection::Ptr Library::sort (const std::vector<Found>& f, const std::vector<Facts>& facts, Thread* t)
{
    JavascriptEngine js; js.maximumExecutionTime = RelativeTime::minutes (5); if (js.execute (String::fromUTF8 (BinaryData::Sort_js, BinaryData::Sort_jsSize)).failed()) { jassertfalse; return {}; }
    auto call = [&] (const char* fn, const String& arg) { const var a (arg); return js.callFunction (fn, var::NativeFunctionArgs (var(), &a, 1)); };
    // each chosen folder is looked at by itself, so one can be a single pack and another a folder of packs
    StringArray ids; for (size_t i = 0; i < f.size();) { const String root = f[i].path.upToFirstOccurrenceOf ("/", false, false); StringArray part; size_t k = i; for (; k < f.size() && f[k].path.upToFirstOccurrenceOf ("/", false, false) == root; ++k) part.add (f[k].path); ids.addTokens (call ("begin", part.joinIntoString ("\n")).toString(), "\n", {}); i = k; }
    if (ids.size() != (int) f.size()) { jassertfalse; return {}; }
    { std::unordered_map<String, int> used; for (auto& id : ids) if (const int n = used[id]++) { id = id.upToLastOccurrenceOf (".", false, false) + " (" + String (n + 1) + ")" + id.fromLastOccurrenceOf (".", true, false); } }
    call ("reset", {}); for (int i = 0; i < ids.size(); i += 200) { if (t != nullptr && t->threadShouldExit()) return {}; StringArray part; for (int k = i; k < jmin (ids.size(), i + 200); ++k) part.add (ids[k]); call ("add", part.joinIntoString ("\n")); }
    StringArray lens; for (auto& x : facts) lens.add (String (x.seconds, 6) + " " + String (x.bpm, 3)); const String out = call ("finish", lens.joinIntoString ("\n")).toString();
    return assemble (JSON::parse (out), f, facts, ids);
}

Collection::Ptr Library::assemble (const var& json, const std::vector<Found>& f, const std::vector<Facts>& facts, const StringArray& ids)
{
    auto* list = json["s"].getArray(); if (list == nullptr || list->size() != (int) f.size()) return {}; Collection::Ptr c = new Collection();
    std::unordered_map<String, String> pool; auto same = [&] (const var& v) { const String s = v.toString(); return pool.emplace (s, s).first->second; };
    c->sounds.reserve (f.size());
    for (int i = 0; i < list->size(); ++i)
    {
        const auto& v = *list->getReference (i).getArray(); Sound::Ptr s = new Sound(); const auto& x = facts[(size_t) i];
        s->index = i; s->file = f[(size_t) i].file; s->id = ids[i]; s->pack = same (v[0]); s->type = same (v[1]); s->sub = same (v[2]); s->tile = same (v[3]); s->pill = same (v[4]); s->ord = v[5]; s->sec = same (v[6]); s->form = same (v[7]); s->bpm = v[8]; s->key = same (v[9].toString() + ((int) v[10] && v[9].toString().isNotEmpty() ? "m" : "")); s->wet = same (v[11]);
        s->name = v[12].toString(); s->title = v[13].toString(); s->shortName = v[14].toString(); s->sortKey = v[15].toString(); s->group = v[16]; s->isPart = (int) v[17] != 0; s->tucked = (int) v[18] != 0; s->parts = v[19]; s->fits = (int) v[20] != 0; s->twin = v[21]; s->hay = v[22].toString();
        s->seconds = x.seconds; s->beats = x.beats; s->midiBpm = x.bpm; s->rate = x.rate; s->bits = x.bits; s->channels = x.channels; s->bad = x.bad; s->why = x.why; if (x.bad) ++c->broken;
        c->byId.emplace (s->id, i); c->sounds.push_back (s);
    }
    if (auto* gs = json["g"].getArray()) for (auto& g : *gs) { Group o; o.id = g[0].toString(); o.name = g[1].toString(); o.what = g[2].toString(); o.pack = g[3].toString(); o.sortKey = g[4].toString(); if (auto* a = g[5].getArray()) for (auto& i : *a) o.ids.push_back ((int) i); c->groups.push_back (std::move (o)); }
    if (auto* ps = json["p"].getArray()) for (auto& p : *ps) { c->packs.add (p[0].toString()); c->packNames.add (p[1].toString()); }
    c->finish(); return c;
}

void Collection::finish()
{
    std::vector<std::pair<std::string, int>> order; order.reserve (sounds.size()); for (auto& s : sounds) { s->low = s->title.toLowerCase().toStdString(); s->look = s->hay.toStdString(); order.emplace_back (s->sortKey.toStdString(), s->index); }
    std::sort (order.begin(), order.end()); for (size_t i = 0; i < order.size(); ++i) sounds[(size_t) order[i].second]->rank = (int) i;
}

Collection::Ptr Library::scanNow (const StringArray& roots, std::function<bool (int, int)> progress)
{
    const auto f = findFiles (roots, nullptr); std::vector<Facts> facts (f.size()); for (size_t i = 0; i < f.size(); ++i) { facts[i] = readFacts (f[i]); if (progress && ! progress ((int) i + 1, (int) f.size())) return {}; }
    return f.empty() ? Collection::Ptr (new Collection()) : sort (f, facts, nullptr);
}

// ---------------------------------------------------------------- remembering
static const int cacheVersion = 3;

void Library::saveCache (const String& key, const std::vector<Found>& f, const std::vector<Facts>& facts, const Collection& c)
{
    const File file = dataFolder().getChildFile ("library.bin"); file.getParentDirectory().createDirectory(); TemporaryFile temp (file);
    {
        FileOutputStream raw (temp.getFile()); if (! raw.openedOk()) return; GZIPCompressorOutputStream o (&raw, 3, false);
        o.writeInt (cacheVersion); o.writeString (key); o.writeInt ((int) f.size());
        for (size_t i = 0; i < f.size(); ++i)
        {
            const auto& s = *c.sounds[i]; const auto& x = facts[i]; o.writeString (f[i].file.getFullPathName()); o.writeString (f[i].path); o.writeInt64 (f[i].size); o.writeInt64 (f[i].time);
            o.writeDouble (x.seconds); o.writeDouble (x.beats); o.writeDouble (x.bpm); o.writeInt (x.rate); o.writeInt (x.bits); o.writeInt (x.channels); o.writeBool (x.bad); o.writeString (x.why);
            for (auto* t : { &s.id, &s.pack, &s.type, &s.sub, &s.tile, &s.pill, &s.sec, &s.form, &s.key, &s.wet, &s.name, &s.title, &s.shortName, &s.sortKey, &s.hay }) o.writeString (*t);
            o.writeDouble (s.bpm); o.writeInt (s.ord); o.writeInt (s.group); o.writeInt (s.parts); o.writeInt (s.twin); o.writeByte ((char) ((s.isPart ? 1 : 0) | (s.tucked ? 2 : 0) | (s.fits ? 4 : 0)));
        }
        o.writeInt ((int) c.groups.size()); for (auto& g : c.groups) { for (auto* t : { &g.id, &g.name, &g.what, &g.pack, &g.sortKey }) o.writeString (*t); o.writeInt ((int) g.ids.size()); for (int i : g.ids) o.writeInt (i); }
        o.writeInt (c.packs.size()); for (int i = 0; i < c.packs.size(); ++i) { o.writeString (c.packs[i]); o.writeString (c.packNames[i]); } o.writeInt (0x0b51d1a);
    }
    temp.overwriteTargetFileWithTemporary();
}

bool Library::loadCache (const String& key)
{
    FileInputStream raw (dataFolder().getChildFile ("library.bin")); if (! raw.openedOk()) return false; BufferedInputStream buffered (&raw, 1 << 16, false); GZIPDecompressorInputStream z (&buffered, false); MemoryBlock all; z.readIntoMemoryBlock (all); MemoryInputStream o (all, false);
    if (o.readInt() != cacheVersion || o.readString() != key) return false; const int n = o.readInt(); if (n < 0 || n > 4000000) return false; Collection::Ptr c = new Collection(); std::vector<Found> f; std::unordered_map<String, std::pair<String, Facts>> facts;
    std::unordered_map<String, String> pool; auto same = [&] { const String s = o.readString(); return pool.emplace (s, s).first->second; };
    for (int i = 0; i < n && ! o.isExhausted(); ++i)
    {
        Found a; Facts x; Sound::Ptr s = new Sound(); a.file = File (o.readString()); a.path = o.readString(); a.size = o.readInt64(); a.time = o.readInt64();
        x.seconds = o.readDouble(); x.beats = o.readDouble(); x.bpm = o.readDouble(); x.rate = o.readInt(); x.bits = o.readInt(); x.channels = o.readInt(); x.bad = o.readBool(); x.why = o.readString();
        s->index = i; s->file = a.file; s->id = o.readString(); s->pack = same(); s->type = same(); s->sub = same(); s->tile = same(); s->pill = same(); s->sec = same(); s->form = same(); s->key = same(); s->wet = same(); s->name = o.readString(); s->title = o.readString(); s->shortName = o.readString(); s->sortKey = o.readString(); s->hay = o.readString();
        s->bpm = o.readDouble(); s->ord = o.readInt(); s->group = o.readInt(); s->parts = o.readInt(); s->twin = o.readInt(); const int bits = o.readByte(); s->isPart = bits & 1; s->tucked = bits & 2; s->fits = bits & 4;
        s->seconds = x.seconds; s->beats = x.beats; s->midiBpm = x.bpm; s->rate = x.rate; s->bits = x.bits; s->channels = x.channels; s->bad = x.bad; s->why = x.why; if (x.bad) ++c->broken;
        c->byId.emplace (s->id, i); c->sounds.push_back (s); facts.emplace (a.file.getFullPathName(), std::make_pair (String (a.size) + "/" + String (a.time), x)); f.push_back (std::move (a));
    }
    const int gs = o.readInt(); for (int i = 0; i < gs && ! o.isExhausted(); ++i) { Group g; for (auto* t : { &g.id, &g.name, &g.what, &g.pack, &g.sortKey }) *t = o.readString(); const int k = o.readInt(); for (int j = 0; j < k && ! o.isExhausted(); ++j) g.ids.push_back (jlimit (0, jmax (0, n - 1), o.readInt())); c->groups.push_back (std::move (g)); }
    const int ps = o.readInt(); for (int i = 0; i < ps && ! o.isExhausted(); ++i) { c->packs.add (o.readString()); c->packNames.add (o.readString()); } if (o.readInt() != 0x0b51d1a) return false;
    for (auto& s : c->sounds) if (s->group >= (int) c->groups.size() || s->twin >= (int) c->sounds.size()) return false; c->finish();
    known = std::move (facts); shownStamp = stamp (f); { const ScopedLock l (lock); current = c; } return true;
}

// ---------------------------------------------------------------- the background thread
Library::Library() : Thread ("Obsidian Samples library"), current (new Collection()), painters (ThreadPoolOptions{}.withThreadName ("Obsidian Samples shapes").withNumberOfThreads (jlimit (2, 4, SystemStats::getNumCpus() / 2)).withDesiredThreadPriority (Thread::Priority::low)) { formats(); }
Library::~Library() { cancelPendingUpdate(); painters.removeAllJobs (true, 4000); stopThread (8000); }

void Library::setFolders (const StringArray& f)
{
    { const ScopedLock l (lock); if (f == folders && isThreadRunning()) return; folders = f; } again = true; working = true; if (! isThreadRunning()) startThread (Priority::normal); else notify();
}

void Library::run()
{
    while (! threadShouldExit())
    {
        if (! again.exchange (false)) { wait (-1); continue; }
        StringArray roots; { const ScopedLock l (lock); roots = folders; } const String key = roots.joinIntoString ("|"); working = true; count = 0; outOf = 0;
        if (roots.isEmpty()) { { const ScopedLock l (lock); current = new Collection(); } shownStamp = {}; }
        else
        {
            if (shownStamp.isEmpty() && loadCache (key)) { ready = true; triggerAsyncUpdate(); }        // last time's result, at once
            StringArray there; for (auto& r : roots) if (File (r).exists()) there.add (r);                     // an unplugged drive keeps its sounds listed
            const auto f = findFiles (there, this); if (threadShouldExit()) return; const String now = stamp (f);
            if (there.size() == roots.size() && now != shownStamp)
            {
                outOf = (int) f.size(); triggerAsyncUpdate(); std::vector<Facts> facts (f.size()); std::atomic<int> next { 0 }; const int workers = jlimit (2, 8, SystemStats::getNumCpus());
                {
                    ThreadPool readers (ThreadPoolOptions{}.withNumberOfThreads (workers)); std::atomic<int> left { workers };
                    for (int w = 0; w < workers; ++w) readers.addJob ([&] { for (;;) { const int i = next++; if (i >= (int) f.size() || threadShouldExit()) break; const auto k = known.find (f[(size_t) i].file.getFullPathName()); facts[(size_t) i] = k != known.end() && k->second.first == String (f[(size_t) i].size) + "/" + String (f[(size_t) i].time) ? k->second.second : readFacts (f[(size_t) i]); ++count; } --left; });
                    while (left > 0) Thread::sleep (15);
                }
                if (threadShouldExit()) return; auto c = f.empty() ? Collection::Ptr (new Collection()) : sort (f, facts, this); if (threadShouldExit()) return;
                if (c != nullptr)
                {
                    { // shapes that are already drawn stay
                        const ScopedLock l (lock); for (auto& s : c->sounds) { const int o = current->find (s->id); if (o >= 0 && current->sounds[(size_t) o]->file == s->file) { auto& old = *current->sounds[(size_t) o]; if (auto a = old.small()) { s->setShape (a, false); s->asked |= 1; } } } current = c;
                    }
                    known.clear(); for (size_t i = 0; i < f.size(); ++i) known.emplace (f[i].file.getFullPathName(), std::make_pair (String (f[i].size) + "/" + String (f[i].time), facts[i])); shownStamp = now; if (! f.empty()) saveCache (key, f, facts, *c);
                }
            }
        }
        if (again) continue; working = false; ready = true; triggerAsyncUpdate();
    }
}
