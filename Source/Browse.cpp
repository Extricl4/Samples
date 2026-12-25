#include "Browse.h"
using namespace juce;

const std::vector<Kind>& kinds()
{
    static const std::vector<Kind> k {
        { "Fav", "Favourites", {} },
        { "Drums", "Drums", { "Kicks", "Snares", "Claps", "Hats", "Cymbals", "Percussion", "Fills", "Loops" } },
        { "Bass", "Bass", { "808s", "Bass", "Growls" } },
        { "Melody", "Melodies", { "Full melodies", "Piano", "Bells", "Strings", "Flutes", "Synths", "Plucks", "Chords", "Asian" } },
        { "Guitar", "Guitars", { "Heavy", "Light", "Leads", "Grooves", "Single notes", "Noises", "Other" } },
        { "Vocal", "Vocals", { "Singing", "Loops", "Shouts", "Choirs" } },
        { "Texture", "Pads", { "Pads", "Textures", "Nature", "Vinyl" } },
        { "FX", "Effects", { "Going up", "Going down", "Sweeps", "Impacts", "Accents", "Glitches", "Other" } },
        { "MIDI", "MIDI", { "Melodies", "Chords", "Bass", "Drums", "Songs", "Moods", "Styles" } },
        { "More", "More", { "Full tracks", "Serum presets", "Other" } } };
    return k;
}
String kindName (const String& id) { for (auto& k : kinds()) if (id == k.id) return k.name; return id; }

static std::vector<std::string> split (const String& q) { std::vector<std::string> o; for (auto& w : StringArray::fromTokens (q.toLowerCase(), " \t", {})) if (w.isNotEmpty()) o.push_back (w.toStdString()); return o; }
bool Browse::found (const Sound& s, const std::vector<std::string>& w) { for (auto& x : w) if (s.low.find (x) == std::string::npos && s.look.find (" " + x) == std::string::npos) return false; return true; }

void Browse::setCollection (Collection::Ptr c)
{
    all = c; ++stamp; if (pack.isNotEmpty() && ! c->packs.contains (pack)) pack = {}; if (kit.isNotEmpty() && findGroup (kit) < 0) kit = {}; if (open.isNotEmpty() && c->find (open) < 0) open = {};
}
int Browse::findGroup (const String& id) const { for (size_t i = 0; i < all->groups.size(); ++i) if (all->groups[i].id == id) return (int) i; return -1; }
const Group* Browse::kitGroup() const { const int i = kit.isEmpty() ? -1 : findGroup (kit); return i < 0 ? nullptr : &all->groups[(size_t) i]; }

// Favourites and your own folders hold hand-picked sounds from any pack
StringArray Browse::bag() const
{
    StringArray o; if (kind == "Fav") { for (auto& f : prefs.favourites()) if (! f.first.startsWith ("g|") && ! f.first.startsWith ("p|")) o.add (f.first); } else if (kind == "Bad") { for (auto& s : all->sounds) if (s->bad) o.add (s->id); } else if (auto* f = prefs.folder (kind)) o = f->sounds; return o;
}

bool Browse::fits (const Sound& s, bool anyPack) const { return (anyPack || pack.isEmpty() || s.pack == pack) && (form == "all" || s.form == form) && (key.isEmpty() || s.key.upToLastOccurrenceOf ("m", false, false) == key || s.key == key); }

int Browse::count (const String& k)
{
    const String now = String (stamp) + "|" + pack + "|" + form + "|" + q + "|" + key;
    if (now != countKey) { countKey = now; counts.clear(); const auto w = split (q); std::map<std::pair<String, String>, int> n; for (auto& s : all->sounds) if (fits (*s, false) && found (*s, w)) ++n[{ s->tile, s->pill }]; for (auto& x : n) { counts[{}] += x.second; counts[x.first.first] += x.second; counts[x.first.first + "|" + x.first.second] = x.second; } }
    const auto i = counts.find (k); return i == counts.end() ? 0 : i->second;
}

// everything that fits, before a kind is chosen
std::vector<int> Browse::pool()
{
    std::vector<int> o; const auto w = split (q); const bool own = ownList(); if (own) { for (auto& id : bag()) if (const int i = all->find (id); i >= 0) { auto& s = *all->sounds[(size_t) i]; if (fits (s, true) && found (s, w)) o.push_back (i); } std::sort (o.begin(), o.end()); o.erase (std::unique (o.begin(), o.end()), o.end()); return o; }
    for (auto& s : all->sounds) if (fits (*s, false) && found (*s, w)) o.push_back (s->index); if (form != "all" || ! w.empty()) return o;
    // parts stay with their loop, unless they are all there is of that kind
    std::set<String> seen; for (int i : o) { auto& s = *all->sounds[(size_t) i]; if (! s.tucked) seen.insert (s.tile + "|" + s.pill); }
    o.erase (std::remove_if (o.begin(), o.end(), [&] (int i) { auto& s = *all->sounds[(size_t) i]; return s.tucked && seen.count (s.tile + "|" + s.pill) > 0; }), o.end()); return o;
}

std::vector<int> Browse::partsOf (int i) const { std::vector<int> o; auto& s = *all->sounds[(size_t) i]; if (s.group >= 0) for (int x : all->groups[(size_t) s.group].ids) if (all->sounds[(size_t) x]->parts == 0) o.push_back (x); return o; }
String Browse::partsText (int i) const
{
    auto& s = *all->sounds[(size_t) i]; if (s.parts > 1) return String (s.parts) + " parts"; const auto p = partsOf (i); if (p.empty()) return "+ 1 part"; auto& o = *all->sounds[(size_t) p.front()];
    return "+ " + (o.sec == "midi" ? String ("MIDI") : o.wet.isNotEmpty() ? o.wet : (" " + o.name.toLowerCase() + " ").contains (" tops ") ? String ("tops") : String ("1 part"));
}

String Browse::place() const { return String (stamp) + "|" + pack + "|" + kind + "|" + word + "|" + kit + "|" + form + "|" + q + "|" + key + "|" + order; }
bool Browse::isNew() { list(); const bool m = moved; moved = false; return m; }
int Browse::sounds() { list(); return total; }
const std::vector<Browse::Item>& Browse::list() { if (const String k = place() + "|" + open; k != listKey) { listKey = k; const String p = place().fromFirstOccurrenceOf ("|", false, false); if (p != placeKey) { placeKey = p; moved = true; } refresh(); } return items; }

void Browse::refresh()
{
    items.clear(); sets.clear(); in = { 1, 0 }; total = 0; const bool own = ownList(); const auto w = split (q); auto snd = [&] (int i) -> const Sound& { return *all->sounds[(size_t) i]; };
    // puts headings between groups, if there is more than one
    auto grouped = [&] (const std::vector<int>& l, std::function<String (const Sound&)> by) { std::vector<Item> o; int heads = 0, h = -1; String last; for (int i : l) { const String g = by (snd (i)); if (h < 0 || g != last) { last = g; h = (int) o.size(); o.push_back ({ -1, g, 0, -1 }); ++heads; } ++o[(size_t) h].count; o.push_back ({ i, {}, 0, -1 }); } if (heads < 2) o.erase (std::remove_if (o.begin(), o.end(), [] (auto& x) { return x.head(); }), o.end()); return o; };
    if (auto* g = kitGroup()) items = grouped (g->ids, [] (auto& s) { return s.pill; });
    else if (own && word == "Sets")
    {
        std::vector<int> f; for (size_t i = 0; i < all->groups.size(); ++i) if (prefs.isFav ("g|" + all->groups[i].id)) f.push_back ((int) i); std::sort (f.begin(), f.end(), [&] (int a, int b) { return all->groups[(size_t) a].sortKey < all->groups[(size_t) b].sortKey; });
        for (int i : f) { auto& x = all->groups[(size_t) i]; items.push_back ({ -1, x.name, (int) x.ids.size(), i }); const int a = (int) items.size(); for (int k : x.ids) items.push_back ({ k, {}, 0, -1 }); sets.push_back ({ a, (int) items.size() - 1 }); }
    }
    else
    {
        auto a = pool(); a.erase (std::remove_if (a.begin(), a.end(), [&] (int i) { auto& s = snd (i); return own ? word.isNotEmpty() && s.tile != word : (kind.isNotEmpty() && s.tile != kind) || (word.isNotEmpty() && s.pill != word); }), a.end());
        if (order != "name")
        {
            if (order == "bpm") std::sort (a.begin(), a.end(), [&] (int x, int y) { const double p = snd (x).bpm > 0 ? snd (x).bpm : 9999, r = snd (y).bpm > 0 ? snd (y).bpm : 9999; return p != r ? p < r : snd (x).rank < snd (y).rank; });
            else { auto k = [&] (int x) { static const StringArray keys { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; const String s = snd (x).key; const int n = keys.indexOf (s.trimCharactersAtEnd ("m")); return n < 0 ? 99 : n * 2 + (s.endsWithChar ('m') ? 1 : 0); }; std::sort (a.begin(), a.end(), [&] (int x, int y) { const int p = k (x), r = k (y); return p != r ? p < r : snd (x).rank < snd (y).rank; }); }
            for (int i : a) items.push_back ({ i, {}, 0, -1 });
        }
        else
        {
            const bool wide = kind.isEmpty() || own; struct Row { int r, hit, one, rank, i; }; std::vector<Row> rows; rows.reserve (a.size());
            for (int i : a) { auto& s = snd (i); bool inName = true; for (auto& x : w) inName = inName && s.low.find (x) != std::string::npos; rows.push_back ({ wide ? s.ord / 1000 : word.isNotEmpty() ? s.ord : s.ord / 20, inName ? 0 : 1, (s.tile == "Drums" || s.tile == "FX") && s.sec != "one" ? 1 : 0, s.rank, i }); }
            std::sort (rows.begin(), rows.end(), [] (auto& x, auto& y) { return std::tie (x.r, x.hit, x.one, x.rank) < std::tie (y.r, y.hit, y.one, y.rank); }); a.clear(); for (auto& r : rows) a.push_back (r.i);
            items = grouped (a, [&] (auto& s) { return wide ? kindName (s.tile) : word.isNotEmpty() ? s.sub : s.pill; });
        }
        // an opened loop shows its parts right under it
        if (open.isNotEmpty() && canFold()) if (const int id = all->find (open); id >= 0) for (size_t i = 0; i < items.size(); ++i) if (items[i].sound == id) { std::vector<Item> p; for (int x : partsOf (id)) p.push_back ({ x, {}, 0, -1 }); in = { (int) i + 1, (int) (i + p.size()) }; sets.push_back ({ (int) i, (int) (i + p.size()) }); items.insert (items.begin() + (int) i + 1, p.begin(), p.end()); break; }
    }
    for (auto& i : items) if (! i.head()) ++total;
}

std::vector<std::pair<String, String>> Browse::words()
{
    std::vector<std::pair<String, String>> o; if (kitGroup() != nullptr) return o;
    if (ownList())
    {
        std::set<String> f; for (auto& id : bag()) if (const int i = all->find (id); i >= 0) f.insert (all->sounds[(size_t) i]->tile); int favSets = 0; if (kind == "Fav") for (auto& g : all->groups) if (prefs.isFav ("g|" + g.id)) ++favSets;
        if ((int) f.size() + favSets > 1) { o.push_back ({ {}, "All" }); for (auto& k : kinds()) if (f.count (k.id)) o.push_back ({ k.id, k.name }); if (favSets) o.push_back ({ "Sets", "Kits and sets" }); }
    }
    else if (kind.isNotEmpty()) { o.push_back ({ {}, "All" }); for (auto& k : kinds()) if (kind == k.id) for (auto* p : k.words) if (count (kind + "|" + p) > 0) o.push_back ({ p, p }); if (o.size() < 2) o.clear(); }
    return o;
}

void Browse::toKind (const String& id) { kind = kind == id && kit.isEmpty() && word.isEmpty() && (q.isNotEmpty() || pack.isNotEmpty()) ? String() : id; word = kit = open = {}; }
void Browse::toBag (const String& id) { kind = id; word = kit = open = q = pack = {}; }
// moving to another pack keeps the kind you were on, if that pack has it
void Browse::toPack (const String& p)
{
    auto holds = [&] (const String& t, const String& w) { for (auto& s : all->sounds) if ((p.isEmpty() || s->pack == p) && s->tile == t && (w.isEmpty() || s->pill == w)) return true; return false; };
    pack = p; const String t = kind.isNotEmpty() && holds (kind, {}) ? kind : p.isEmpty() ? String ("Drums") : String(); word = t.isNotEmpty() && t == kind && word.isNotEmpty() && holds (t, word) ? word : String(); kind = t; kit = open = q = {};
}
void Browse::toSound (int i) { if (i < 0) return; auto& s = *all->sounds[(size_t) i]; unfilter(); pack = s.pack; kind = s.tile; word = s.pill; kit = open = q = {}; }
// searching looks through every kind of sound; clearing it puts you back where you were
void Browse::search (const String& t)
{
    if (t.isNotEmpty() && q.isEmpty()) { wasKind = kind; wasWord = word; kind = word = {}; } else if (t.isEmpty() && q.isNotEmpty() && kind.isEmpty()) { kind = wasKind; word = wasWord; } q = t; kit = open = {};
}
