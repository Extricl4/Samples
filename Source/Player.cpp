#include "Player.h"
#include "signalsmith-stretch/signalsmith-stretch.h"
using namespace juce;

struct Player::Clip
{
    AudioBuffer<float> audio; std::atomic<int> ready { 0 }; int total = 0; double rate = 44100;
};

// One playing sound. Everything it needs is made before the audio thread sees it.
struct Player::Voice
{
    std::shared_ptr<Clip> clip; double pos = 0, step = 1, startBeat = -1, bpm = 0, pitchStep = 1; double endAt = 0; bool repeat = false, wrap = false, matched = false, leaving = false, over = false; float fade = 1.0f, fadeStep = 0.0f, rise = 1.0f; int ticket = 0;
    using Stretch = signalsmith::stretch::SignalsmithStretch<float>; std::unique_ptr<Stretch> stretch; std::vector<float> inL, inR; double owed = 0; double heard = 0;

    float at (int ch, int64 i) const
    {
        const int n = clip->total; if (wrap) { i %= n; if (i < 0) i += n; } else if (i < 0 || i >= n) return 0.0f;
        return i < clip->ready.load (std::memory_order_acquire) ? clip->audio.getSample (ch, (int) i) : 0.0f;
    }
    void leave (double rate) { if (! leaving) { leaving = true; fadeStep = (float) (1.0 / (0.006 * rate)); } }
};

// a smooth 16-point filter for changing the speed, made once
struct Sinc
{
    static constexpr int points = 16, steps = 512; std::vector<float> t;
    Sinc() : t ((steps + 1) * points)
    {
        for (int s = 0; s <= steps; ++s) { double sum = 0; for (int p = 0; p < points; ++p) { const double x = p - (points / 2 - 1) - (double) s / steps, a = x / (points / 2.0), w = std::abs (a) >= 1 ? 0.0 : 0.42 + 0.5 * std::cos (MathConstants<double>::pi * a) + 0.08 * std::cos (2 * MathConstants<double>::pi * a), v = (std::abs (x) < 1e-9 ? 1.0 : std::sin (MathConstants<double>::pi * x * 0.96) / (MathConstants<double>::pi * x * 0.96)) * w; t[(size_t) (s * points + p)] = (float) v; sum += v; } for (int p = 0; p < points; ++p) t[(size_t) (s * points + p)] /= (float) sum; }
    }
};
static const Sinc& sinc() { static const Sinc s; return s; }

Player::Player() : Thread ("Obsidian Samples player") { for (auto& b : bin) b = nullptr; sinc(); startThread (Priority::high); }
Player::~Player() { stopThread (4000); for (auto* v : voices) delete v; delete incoming.exchange (nullptr); throwAway(); }
// called while no sound is running
void Player::prepare (double r, int b)
{
    ++ticket; for (auto& v : voices) { delete v; v = nullptr; } delete incoming.exchange (nullptr); showing = false; where = 0; sampleRate = r > 0 ? r : 48000; blockSize = jmax (16, b); expectBeat = -1; gain = 0;
}

void Player::play (Sound::Ptr show, Sound::Ptr hear, double from, const Settings& s)
{
    if (hear == nullptr || hear->bad) { stop(); return; }
    { const ScopedLock l (lock); next = std::make_unique<Order> (Order { show, hear, jlimit (0.0, 0.999, from), s, ++ticket }); last = *next; } where = from; showing = true; notify();
}
void Player::stop() { ++ticket; { const ScopedLock l (lock); next.reset(); } halt = true; showing = false; where = 0; }
void Player::change (const Settings& s) { Order o; { const ScopedLock l (lock); if (! showing || last.hear == nullptr) { last.set = s; return; } last.set = s; o = last; } play (o.show, o.hear, where, s); }
void Player::soon (std::vector<File> f) { { const ScopedLock l (lock); warm = std::move (f); } notify(); }
void Player::throwAway() { for (auto& b : bin) delete b.exchange (nullptr); }

void Player::run()
{
    while (! threadShouldExit())
    {
        throwAway(); std::unique_ptr<Order> o; { const ScopedLock l (lock); o = std::move (next); }
        if (o == nullptr && again.exchange (false)) { const ScopedLock l (lock); if (showing && last.hear != nullptr) { o = std::make_unique<Order> (last); o->ticket = ticket; } }
        if (o != nullptr) { make (*o); continue; }
        File f; { const ScopedLock l (lock); if (! warm.empty() && next == nullptr) { f = warm.back(); warm.pop_back(); } }
        if (f != File()) { FileInputStream in (f); if (in.openedOk()) { HeapBlock<char> b (262144); in.read (b, 262144); } } else wait (40);
    }
}

void Player::make (Order o)
{
    auto stale = [&] { return threadShouldExit() || o.ticket != ticket; };
    auto v = std::make_unique<Voice>(); v->ticket = o.ticket; v->clip = std::make_shared<Clip>(); auto clip = v->clip; const Sound& s = *o.hear; const double rate = sampleRate;
    const bool running = hostRuns; const double host = hostBpm, tempo = host > 0 ? host : o.set.tempo; v->repeat = v->wrap = o.set.repeat; double length = 0;
    auto beatIn = [&] (double ahead) { return hostBeat + (Time::getMillisecondCounterHiRes() * 0.001 - hostTime + ahead + blockSize / rate) * host / 60.0; };
    auto phase = [] (double beat, double whole) { const double p = std::fmod (beat, whole); return (p < 0 ? p + whole : p) / whole; };
    std::shared_ptr<AudioSource2> src; std::shared_ptr<MidiSong> song;
    // hands the voice over as soon as there is enough to start with
    std::unique_ptr<Voice>* mine = &v; auto send = [&] { if (*mine != nullptr && ! stale()) { seconds = length; halt = false; delete incoming.exchange (mine->release()); } };

    if (s.sec == "midi")
    {
        song = std::make_shared<MidiSong>(); String why; if (! readMidiSong (s.file, *song, why)) { if (! stale()) { showing = false; ++ends; } return; }
        const double bpm = o.set.matchTempo ? tempo : s.bpm > 0 ? s.bpm : song->bpm > 0 ? song->bpm : 120.0; clip->rate = rate; bool first = true; const bool inSong = o.set.matchTempo && running && o.from <= 0;
        renderNotes (*song, s, o.set.instrument, bpm, o.set.pitch, rate, [&] (int at, int count, const float* l, const float* r)
        {
            if (stale()) return false;
            if (first) { clip->total = (int) (length * rate); clip->audio.setSize (2, clip->total + 8); v->pos = o.from * clip->total; v->endAt = clip->total; v->bpm = bpm; v->matched = o.set.matchTempo; v->rise = o.from > 0 ? 0.0f : 1.0f; first = false; }
            count = jmin (count, clip->total - at); if (count > 0) { clip->audio.copyFrom (0, at, l, count); clip->audio.copyFrom (1, at, r, count); clip->ready.store (at + count, std::memory_order_release); }
            if (v != nullptr)
            {
                if (inSong) { const double beat = beatIn (0.03); v->startBeat = beat; v->pos = phase (beat, song->beats) * clip->total; v->wrap = true; v->endAt = v->repeat ? clip->total : v->pos + clip->total; }
                if (at + count > (int) v->pos + (int) (rate * 0.3)) send();
            }
            return true;
        }, length);
        send(); return;
    }

    src = std::make_shared<AudioSource2> (s.file); if (! src->ok()) { if (! stale()) { showing = false; ++ends; } return; }
    const auto& in = src->info(); const int n = (int) jmin<int64> (in.frames, (int64) in.rate * 60 * 20); clip->total = n; clip->rate = in.rate; clip->audio.setSize (2, n + 8);
    const bool loop = s.isLoop(); const bool match = o.set.matchTempo && loop; const double speed = match ? tempo / s.bpm : 1.0, note = std::pow (2.0, o.set.pitch / 12.0);
    v->bpm = match ? s.bpm : 0; double from = o.from * n;
    v->matched = match; v->rise = from > 0 ? 0.0f : 1.0f; const bool inSong = match && running && o.from <= 0; const double whole = jmax (1.0, std::round (n / (double) in.rate * s.bpm / 60.0));
    const bool bend = match ? (std::abs (speed - 1.0) > 0.0005 || o.set.pitch != 0) : loop && o.set.pitch != 0;
    v->pitchStep = note; v->step = in.rate / rate * (bend ? speed : speed * note); length = n / (double) in.rate / (bend ? speed : speed * note);

    // read: first what is needed to start, then the rest
    const int piece = 32768; auto fill = [&] (int a, int b) { for (int i = a; i < b && ! stale(); i += piece) { const int c = jmin (piece, b - i); src->read (i, c, clip->audio.getWritePointer (0, i), clip->audio.getWritePointer (1, i)); } };
    int start = 0;
    for (double ahead = 0.04; ; ahead *= 2.0)
    {
        if (inSong) { v->startBeat = beatIn (ahead); from = std::floor (jmin (n - 1.0, phase (v->startBeat, whole) * n)); v->wrap = true; }      // in step with the song: come in at the right place of the bar, once around
        v->pos = from; v->endAt = v->wrap && ! v->repeat ? from + n : n;
        const int upTo = jmin (n, (int) (from + in.rate * (bend ? 0.9 : 0.35) * jmax (1.0, speed * note))); if (upTo > start) { fill (start, upTo); if (stale()) return; start = upTo; clip->ready.store (start, std::memory_order_release); }
        if (bend)
        {
            if (v->stretch == nullptr) { v->stretch = std::make_unique<Voice::Stretch> (7); v->stretch->presetDefault (2, (float) rate, true); v->stretch->setTransposeFactor ((float) (note * in.rate / rate), (float) (8000.0 / rate)); const int room = (int) (blockSize * jmax (1.0, v->step) * 3.0) + 64; v->inL.resize ((size_t) room); v->inR.resize ((size_t) room); }
            const int lead = v->stretch->outputSeekLength ((float) v->step); std::vector<float> a ((size_t) lead), b ((size_t) lead); for (int i = 0; i < lead; ++i) { a[(size_t) i] = v->at (0, (int64) from + i); b[(size_t) i] = v->at (1, (int64) from + i); }
            float* w[2] = { a.data(), b.data() }; v->stretch->outputSeek (w, lead); v->heard = from; v->pos = from + lead;
        }
        if (! inSong || ahead > 0.5 || beatIn (0.0) < v->startBeat) break;
    }
    send(); for (int i = start; i < n && ! stale(); i += piece * 4) { fill (i, jmin (n, i + piece * 4)); clip->ready.store (jmin (n, i + piece * 4), std::memory_order_release); }
}

void Player::process (AudioBuffer<float>& out, const Host& h)
{
    ++calls; const int n = out.getNumSamples(); const double rate = sampleRate; auto toBin = [&] (Voice* v) { for (auto& b : bin) { Voice* none = nullptr; if (b.compare_exchange_strong (none, v)) return true; } return false; };
    // where the song is, and whether it jumped
    if (h.valid) { hostBpm = h.bpm; hostBeat = h.beat; hostTime = Time::getMillisecondCounterHiRes() * 0.001; const bool was = hostRuns; hostRuns = h.running; const bool jumped = h.running && (! was || (expectBeat >= 0 && std::abs (h.beat - expectBeat) > 0.06)); expectBeat = h.running ? h.beat + n / rate * h.bpm / 60.0 : -1; if (jumped) for (auto* v : voices) if (v != nullptr && v->matched && ! v->leaving && v->startBeat < h.beat + 0.25) again = true; }
    else { hostBpm = 0; hostRuns = false; }
    if (halt.exchange (false)) for (auto* v : voices) if (v != nullptr) v->leave (rate);
    if (auto* v = incoming.exchange (nullptr))
    {
        for (auto* o : voices) if (o != nullptr) o->leave (rate);
        Voice** slot = nullptr; for (auto& o : voices) if (o == nullptr) { slot = &o; break; }
        if (slot == nullptr) { for (auto& o : voices) if (o->leaving && toBin (o)) { o = nullptr; slot = &o; break; } }
        if (slot != nullptr) *slot = v; else toBin (v);
    }
    float* L = out.getWritePointer (0); float* R = out.getNumChannels() > 1 ? out.getWritePointer (1) : nullptr; const float target = volume.load() * volume.load(), glide = (float) (1.0 - std::exp (-1.0 / (0.01 * rate))); const float up = (float) (1.0 / (0.004 * rate));
    for (auto& slot : voices)
    {
        auto* v = slot; if (v == nullptr) continue; if (v->over) { if (toBin (v)) slot = nullptr; continue; } int from = 0; const int total = v->clip->total;
        if (v->startBeat >= 0 && h.valid && h.running && v->matched) { const double wait = (v->startBeat - h.beat) * 60.0 / h.bpm * rate; if (wait > 0 && wait < rate) { if (wait >= n) continue; from = (int) wait; } else if (v->stretch != nullptr) v->owed = jmin (-wait * v->step, v->inL.size() * 0.5); else v->pos += -wait * v->step; v->startBeat = -1; }
        if (v->stretch != nullptr)
        {
            if (v->matched && h.valid && h.bpm > 0 && v->bpm > 0) v->step = v->clip->rate / rate * h.bpm / v->bpm;
            for (int done = from; done < n;)
            {
                const int c = jmin (n - done, blockSize, 1024); v->owed += c * v->step; const int need = jmin ((int) v->owed, (int) v->inL.size()); v->owed -= need; for (int i = 0; i < need; ++i) { v->inL[(size_t) i] = v->at (0, (int64) v->pos + i); v->inR[(size_t) i] = v->at (1, (int64) v->pos + i); } v->pos += need;
                float a[1024], b[1024]; float* in[2] = { v->inL.data(), v->inR.data() }; float* o[2] = { a, b }; v->stretch->process (in, need, o, c);
                for (int i = 0; i < c; ++i) { L[done + i] += a[i] * v->fade * v->rise; if (R != nullptr) R[done + i] += b[i] * v->fade * v->rise; if (v->rise < 1.0f) v->rise = jmin (1.0f, v->rise + up); if (v->leaving) v->fade = jmax (0.0f, v->fade - v->fadeStep); }
                v->heard += c * v->step; done += c;
            }
            if (v->repeat && v->pos > total * 8.0) v->pos = std::fmod (v->pos, (double) total);
        }
        else
        {
            const auto& t = sinc().t; double p = v->pos; const double step = v->step; const bool plain = std::abs (step - 1.0) < 1e-9 && p == std::floor (p);
            for (int i = from; i < n; ++i, p += step)
            {
                if (! v->repeat && p >= v->endAt) break; if (v->repeat && p >= total) p -= total; float a = 0, b = 0;
                if (plain) { a = v->at (0, (int64) p); b = v->at (1, (int64) p); }
                else { const int64 base = (int64) p; const double f = (p - (double) base) * Sinc::steps; const int k = (int) f; const float m = (float) (f - k); const float* w = &t[(size_t) (k * Sinc::points)]; const float* x = w + Sinc::points; const int64 first = base - (Sinc::points / 2 - 1); const bool inside = first >= 0 && first + Sinc::points <= v->clip->ready.load (std::memory_order_acquire) && first + Sinc::points <= total; const float* cl = inside ? v->clip->audio.getReadPointer (0, (int) first) : nullptr; const float* cr = inside ? v->clip->audio.getReadPointer (1, (int) first) : nullptr; for (int q = 0; q < Sinc::points; ++q) { const float g = w[q] + (x[q] - w[q]) * m; a += g * (inside ? cl[q] : v->at (0, first + q)); b += g * (inside ? cr[q] : v->at (1, first + q)); } }
                L[i] += a * v->fade * v->rise; if (R != nullptr) R[i] += b * v->fade * v->rise; if (v->rise < 1.0f) v->rise = jmin (1.0f, v->rise + up); if (v->leaving) { v->fade -= v->fadeStep; if (v->fade <= 0) { v->fade = 0; break; } }
            }
            v->pos = p; v->heard = p;
        }
        const bool end = ! v->repeat && v->heard >= v->endAt; v->over = end || (v->leaving && v->fade <= 0); if (! v->leaving && v->ticket == ticket) { if (end) { showing = false; where = 0; ++ends; } else if (showing) where = std::fmod (jmax (0.0, v->heard), (double) total) / total; }
        if (v->over && toBin (v)) slot = nullptr;
    }
    for (int i = 0; i < n; ++i) { gain += (target - gain) * glide; L[i] *= gain; if (R != nullptr) R[i] *= gain; }
}

// ---------------------------------------------------------------- the MIDI instruments
struct Sine { float t[2050]; Sine() { for (int i = 0; i < 2050; ++i) t[i] = (float) std::sin (MathConstants<double>::twoPi * i / 2048.0); } float operator() (double cycles) const { const double x = (cycles - (double) (int64) cycles) * 2048.0; const int i = (int) x; return t[i] + (t[i + 1] - t[i]) * (float) (x - i); } };
static const Sine sine;
void Player::renderNotes (const MidiSong& song, const Sound& s, const String& inst, double bpm, int pitch, double rate, std::function<bool (int, int, const float*, const float*)> give, double& seconds)
{
    const double beat = 60.0 / bpm; const double full = song.beats * beat; seconds = jmin (full, 600.0); const int total = (int) (seconds * rate), piece = (int) (rate * 0.25); constexpr double tau = MathConstants<double>::twoPi;
    enum Kind { piano, lute, choir, saw, kick, snare, hat, clap }; const bool drums = s.sub == "Drum patterns"; const String words = (s.name + " " + s.shortName).toLowerCase(); struct Ringing { Kind kind; float amp[5] {}, fall[5] {}; double phase[4] {}, inc = 0, left = 0, low = 0, low2 = 0; int64 at = 0, length = 0, start = 0; float gain = 0, pan = 0; std::vector<float> string; size_t head = 0; Random r; };
    auto kindOf = [&] (int p) { if (! drums) return inst == "lute" ? lute : inst == "choir" ? choir : inst == "saw" ? saw : piano; if (words.contains ("kick") || words.contains ("bass drum")) return kick; if (words.contains ("snare") || words.contains ("rim")) return snare; if (words.contains ("clap") || words.contains ("snap")) return clap; if (words.contains ("hat") || words.contains ("shak") || words.contains ("ride") || words.contains ("cymbal")) return hat; const int q = p % 12; return p < 35 || q == 0 || p == 35 ? kick : q == 2 || q == 4 ? snare : q == 3 ? clap : hat; };
    std::vector<Ringing> on; size_t nextNote = 0; std::vector<float> l ((size_t) piece), r ((size_t) piece); Reverb room; Reverb::Parameters rp; rp.roomSize = 0.45f; rp.damping = 0.6f; rp.wetLevel = drums ? 0.05f : 0.13f; rp.dryLevel = 0.9f; rp.width = 1.0f; room.setParameters (rp); room.setSampleRate (rate);
    for (int at = 0; at < total; at += piece)
    {
        const int count = jmin (piece, total - at); std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f);
        while (nextNote < song.notes.size() && song.notes[nextNote].start * beat * rate < at + count)
        {
            const auto& n = song.notes[nextNote++]; Ringing v; v.kind = kindOf (n.pitch); const int p = n.pitch + (drums ? 0 : pitch); const double hz = 440.0 * std::pow (2.0, (p - 69) / 12.0); v.inc = hz / rate; v.start = (int64) (n.start * beat * rate); const double held = n.length * beat, vel = 0.25 + 0.75 * n.velocity / 127.0; v.r.setSeed (n.pitch * 7919 + (int64) nextNote); v.pan = drums ? 0.0f : jlimit (-0.35f, 0.35f, (float) (p - 62) / 60.0f);
            switch (v.kind) { case piano: v.length = (int64) ((jmin (held, 6.0) + 0.35) * rate); v.gain = (float) (0.30 * vel); { const double body = 1.0 / (0.35 + 90.0 / jmax (60.0, hz)), level[5] { 1.0, 0.5, 0.28, 0.14, 0.07 }, speed[5] { 1.0, 1.7, 2.6, 3.6, 5.0 }; for (int k = 0; k < 5; ++k) { v.amp[k] = (float) (level[k] * (hz > 1800 ? 0.7 : 1.0)); v.fall[k] = (float) std::exp (-body * speed[k] / rate); } } break; case lute: { v.length = (int64) (2.2 * rate); v.gain = (float) (0.55 * vel); v.string.resize ((size_t) jmax (2, (int) (rate / hz))); double y = 0; for (auto& x : v.string) { y += (v.r.nextDouble() * 2 - 1 - y) * 0.6; x = (float) y; } break; } case choir: v.length = (int64) ((held + 0.3) * rate); v.gain = (float) (0.16 * vel); break; case saw: v.length = (int64) ((held + 0.12) * rate); v.gain = (float) (0.17 * vel); v.phase[1] = 0.31; v.phase[2] = 0.67; break; case kick: v.length = (int64) (0.45 * rate); v.gain = (float) (0.9 * vel); break; case snare: v.length = (int64) (0.22 * rate); v.gain = (float) (0.6 * vel); break; case clap: v.length = (int64) (0.2 * rate); v.gain = (float) (0.6 * vel); break; case hat: v.length = (int64) (jlimit (0.05, 0.3, held) * rate); v.gain = (float) (0.28 * vel); break; }
            if (on.size() < 96) on.push_back (std::move (v));
        }
        for (auto& v : on)
        {
            const float gl = v.gain * (1.0f - jmax (0.0f, v.pan)), gr = v.gain * (1.0f + jmin (0.0f, v.pan)); const int first = (int) jmax<int64> (0, v.start - at); const double hz = v.inc * rate; const double tail = 0.3 * rate;
            for (int i = first; i < count && v.at < v.length; ++i, ++v.at)
            {
                const double t = v.at / rate, x = v.inc * (double) v.at, left = (double) (v.length - v.at); double y = 0;
                switch (v.kind)
                {
                    case piano: { static constexpr double part[5] { 1.0, 2.001, 3.004, 4.01, 5.02 }; float z = 0; for (int k = 0; k < 5; ++k) if (v.amp[k] > 0.0002f) { z += v.amp[k] * sine (part[k] * x); v.amp[k] *= v.fall[k]; } y = z; if (t < 0.02) y += (v.r.nextFloat() * 2 - 1) * 0.10 * (1 - t / 0.02); y *= jmin (1.0, t * 700.0, left / tail); break; }
                    case lute: { const size_t k = (v.head + 1) % v.string.size(); y = v.string[v.head]; v.string[v.head] = (float) (0.4985 * (y + v.string[k])); v.head = k; y *= jmin (1.0, left / tail); break; }
                    case choir: { const double w = x + 0.0035 * hz / 5.1 * (1.0 + sine (5.1 * t)); y = (sine (w) + 0.6 * sine (2 * w) + 0.5 * sine (3.003 * w) + 0.22 * sine (4 * w) + 0.12 * sine (5.01 * w)) * jmin (1.0, t / 0.18, left / (0.28 * rate)); break; }
                    case saw: { double a = 0; const double d[3] = { 1.0, 1.006, 0.994 }; for (int q = 0; q < 3; ++q) { v.phase[q] += v.inc * d[q]; v.phase[q] -= std::floor (v.phase[q]); a += v.phase[q] * 2 - 1; } const double c = jmin (0.6, (0.05 + 0.3 * std::exp (-t / 0.2)) * jmax (1.0, hz / 300.0)); v.low += (a * 0.45 - v.low) * c; v.low2 += (v.low - v.low2) * c; y = v.low2 * 1.6 * jmin (1.0, t * 300.0, left / (0.1 * rate)); break; }
                    case kick: { const double f = 48 + 160 * std::exp (-t / 0.028); v.phase[0] += f / rate; y = std::tanh (1.8 * std::sin (tau * v.phase[0])) * std::exp (-t / 0.14) * jmin (1.0, left / 400.0); break; }
                    case snare: { const double z = v.r.nextDouble() * 2 - 1; v.low += (z - v.low) * 0.35; y = (z - v.low) * std::exp (-t / 0.06) * 0.8 + std::sin (tau * 190 * t) * std::exp (-t / 0.05) * 0.7; break; }
                    case clap: { const double z = v.r.nextDouble() * 2 - 1; v.low += (z - v.low) * 0.25; const double e = t < 0.03 ? std::exp (-std::fmod (t, 0.01) / 0.004) : std::exp (-(t - 0.03) / 0.05); y = (z - v.low) * e * 0.9; break; }
                    case hat: { const double z = v.r.nextDouble() * 2 - 1; v.low += (z - v.low) * 0.7; y = (z - v.low) * std::exp (-t * 5.0 / jmax (0.05, v.length / rate)); break; }
                }
                l[(size_t) i] += (float) y * gl; r[(size_t) i] += (float) y * gr;
            }
        }
        on.erase (std::remove_if (on.begin(), on.end(), [] (auto& v) { return v.at >= v.length; }), on.end());
        room.processStereo (l.data(), r.data(), count); for (int i = 0; i < count; ++i) { l[(size_t) i] = std::tanh (l[(size_t) i]); r[(size_t) i] = std::tanh (r[(size_t) i]); }
        if (! give (at, count, l.data(), r.data())) return;
    }
}
