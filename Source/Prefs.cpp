#include "Prefs.h"
using namespace juce;

Prefs::Prefs() { first = ! file().existsAsFile(); load(); startTimer (400); }
Prefs::~Prefs() { stopTimer(); if (dirty) saveNow(); }
File Prefs::file() const { return Library::dataFolder().getChildFile ("settings.json"); }
Prefs::Folder* Prefs::folder (const String& id) { for (auto& f : folders) if (f.id == id) return &f; return nullptr; }
void Prefs::setFav (const String& id, bool on) { if (on) favs[id] = 1; else favs.erase (id); changed(); }
void Prefs::changed() { dirty = true; wait = 1; sendChangeMessage(); }

var Prefs::toVar() const
{
    auto* o = new DynamicObject(); var all (o); o->setProperty ("version", 1); auto strings = [] (const StringArray& a) { Array<var> v; for (auto& s : a) v.add (s); return var (v); };
    o->setProperty ("samples", strings (roots)); StringArray f; for (auto& x : favs) f.add (x.first); o->setProperty ("favourites", strings (f));
    Array<var> fs; for (auto& x : folders) { auto* d = new DynamicObject(); d->setProperty ("id", x.id); d->setProperty ("name", x.name); d->setProperty ("sounds", strings (x.sounds)); fs.add (var (d)); } o->setProperty ("folders", fs);
    o->setProperty ("autoPlay", autoPlay); o->setProperty ("keepGoing", keepGoing); o->setProperty ("repeat", repeat); o->setProperty ("matchTempo", matchTempo); o->setProperty ("showWaves", showWaves); o->setProperty ("tempo", tempo); o->setProperty ("pitch", pitch); o->setProperty ("volume", volume); o->setProperty ("instrument", instrument); o->setProperty ("window", window); o->setProperty ("audio", audio); o->setProperty ("app", app);
    return all;
}

void Prefs::load()
{
    const File f = file(); seen = f.getLastModificationTime(); var v; if (! f.existsAsFile() || JSON::parse (f.loadFileAsString(), v).failed() || ! v.isObject()) return;
    auto strings = [] (const var& a) { StringArray s; if (auto* l = a.getArray()) for (auto& x : *l) s.add (x.toString()); return s; };
    roots = strings (v["samples"]); favs.clear(); for (auto& x : strings (v["favourites"])) favs[x] = 1; folders.clear(); if (auto* l = v["folders"].getArray()) for (auto& x : *l) folders.push_back ({ x["id"].toString(), x["name"].toString(), strings (x["sounds"]) });
    autoPlay = v.getProperty ("autoPlay", true); keepGoing = v.getProperty ("keepGoing", false); repeat = v.getProperty ("repeat", false); matchTempo = v.getProperty ("matchTempo", false); showWaves = v.getProperty ("showWaves", true); tempo = jlimit (40.0, 300.0, (double) v.getProperty ("tempo", 140.0)); pitch = jlimit (-24, 24, (int) v.getProperty ("pitch", 0)); volume = jlimit (0, 100, (int) v.getProperty ("volume", 80)); instrument = v.getProperty ("instrument", "piano").toString(); window = v["window"].toString(); audio = v["audio"].toString(); app = v["app"].toString();
}

void Prefs::saveNow()
{
    const File f = file(); f.getParentDirectory().createDirectory(); TemporaryFile temp (f);
    if (temp.getFile().replaceWithText (JSON::toString (toVar())) && temp.overwriteTargetFileWithTemporary()) { dirty = false; seen = f.getLastModificationTime(); }
}

// saves a moment after the last change, and picks up what another window saved
void Prefs::timerCallback()
{
    if (dirty) { if (--wait < 0) saveNow(); return; }
    const Time t = file().getLastModificationTime(); if (t != seen && t.toMilliseconds() != 0) { load(); sendChangeMessage(); }
}
