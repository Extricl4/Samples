#include "Updater.h"
#include <juce_cryptography/juce_cryptography.h>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <shellapi.h>
 #include <objbase.h>
#endif
#ifndef OBS_BUILD
 #define OBS_BUILD 0
#endif
using namespace juce;

static const char* const home = "https://raw.githubusercontent.com/Extricl4/Samples/windows-build/update.json";
static const char* const exeName = "Obsidian Samples.exe"; static const char* const pluginName = "Obsidian Samples.vst3";

// the tests may point it at this computer, never anywhere else
static String startAddress() { const String t = SystemStats::getEnvironmentVariable ("OBS_UPDATE_TEST", {}); return t.startsWith ("http://127.0.0.1:") ? t : String (home); }

int Updater::thisBuild() { return OBS_BUILD; }
Updater::Updater (Prefs& p) : Updater (p, thisBuild(), startAddress(), Library::dataFolder().getChildFile ("update")) {}
Updater::Updater (Prefs& p, int b, String a, File f) : Thread ("Obsidian Samples updates"), prefs (p), build (b), address (a), folder (f) {}
Updater::~Updater() { stopTimer(); signalThreadShouldExit(); { const ScopedLock l (lock); if (web != nullptr) web->cancel(); } stopThread (20000); }      // closing never waits for the internet

String Updater::version() const { return title (build); }
String Updater::offered() const { const ScopedLock l (lock); return title (offer.build); }
StringArray Updater::notes() const { const ScopedLock l (lock); return offer.notes; }
String Updater::problem() const { const ScopedLock l (lock); return why; }
void Updater::set (State s, const String& w) { { const ScopedLock l (lock); why = w; } now = s; sendChangeMessage(); }

void Updater::begin()
{
    if (begun || build <= 0) return; begun = true; if (isApp && installed ("app") > build) noteInstalled (false, true, build);      // an older copy was started: what was noted isn't this one
    startTimer (4000);
}
void Updater::timerCallback() { startTimer (6 * 60 * 60 * 1000); if (now == idle || now == newest || now == offline || now == ready) look(); }
void Updater::look() { if (now == checking || now == getting || now == installing) return; wantLook = true; if (! isThreadRunning()) startThread (Priority::low); else notify(); }
void Updater::install() { if (now != ready && now != refused && now != failed) return; set (installing); wantInstall = true; if (! isThreadRunning()) startThread(); else notify(); }
void Updater::run() { while (! threadShouldExit()) { if (wantLook.exchange (false)) check(); if (wantInstall.exchange (false)) put(); if (! wantLook && ! wantInstall) wait (-1); } }

// ---------------------------------------------------------------- finding and getting
bool Updater::fetch (const String& url, MemoryBlock& out, int64 expected)
{
    WebInputStream in (URL (url), false); in.withConnectionTimeout (15000).withExtraHeaders ("Cache-Control: no-cache"); { const ScopedLock l (lock); if (threadShouldExit()) return false; web = &in; } const ScopeGuard gone { [this] { const ScopedLock l (lock); web = nullptr; } }; if (! in.connect (nullptr) || in.getStatusCode() != 200) return false;
    HeapBlock<char> b (65536); out.reset(); const int64 limit = expected > 0 ? expected : 1 << 20;
    while (! threadShouldExit()) { const int n = in.read (b, 65536); if (n <= 0) break; out.append (b, (size_t) n); if ((int64) out.getSize() > limit) return false; if (expected > 0) { const int p = (int) (100 * (int64) out.getSize() / expected); if (p != percent) { percent = p; sendChangeMessage(); } } }
    return ! threadShouldExit() && (expected <= 0 || (int64) out.getSize() == expected);
}

int Updater::installed (const char* what) const { var v; return JSON::parse (folder.getChildFile ("installed.json").loadFileAsString(), v).wasOk() ? (int) v.getProperty (what, 0) : 0; }
void Updater::noteInstalled (bool plug, bool app, int b) const { auto* o = new DynamicObject(); var v (o); o->setProperty ("plugin", plug ? b : installed ("plugin")); o->setProperty ("app", app ? b : installed ("app")); folder.getChildFile ("installed.json").replaceWithText (JSON::toString (v)); }

void Updater::check()
{
    const State before = now; if (before != ready) set (checking); MemoryBlock text; if (! fetch (address, text, 0)) { if (! threadShouldExit() && before != ready) set (offline); return; }
    auto clear = [this] { for (auto& d : folder.findChildFiles (File::findDirectories, false)) d.deleteRecursively(); };
    var v; Offer o; if (JSON::parse (text.toString(), v).wasOk() && v.isObject()) { o.build = v["build"]; o.zip = v["zip"].toString(); o.print = v["sha256"].toString().toLowerCase(); o.size = (int64) v["size"]; if (auto* a = v["notes"].getArray()) for (auto& n : *a) o.notes.add (n.toString().substring (0, 300)); }
    // only a file name: the download comes from the same place as the list, never from anywhere else
    if (o.build <= build || o.size <= 0 || o.size > 200 << 20 || o.print.length() != 64 || o.zip.isEmpty() || o.zip.containsAnyOf ("/\\:?#%")) { clear(); set (newest); return; }
    { const ScopedLock l (lock); offer = o; } const File dir = staged (o.build), mark = dir.getChildFile ("complete.txt");
    if (installed (isApp ? "app" : "plugin") >= o.build) { set (restart); return; }                 // the other one already put it in place
    if (mark.loadFileAsString() == o.print && dir.getChildFile (exeName).existsAsFile()) { set (ready); return; }

    InterProcessLock one ("Obsidian Samples update"); percent = 0; set (getting);                 // the app and the plugin don't both download
    if (! one.enter (0)) { for (int i = 0; i < 240 && ! threadShouldExit(); ++i) { wait (500); if (mark.loadFileAsString() == o.print) { set (ready); return; } } set (idle); return; }
    MemoryBlock zip; if (! fetch (address.upToLastOccurrenceOf ("/", true, false) + o.zip, zip, o.size)) { if (! threadShouldExit()) set (offline); return; }
    if (SHA256 (zip).toHexString() != o.print) { set (offline); return; }                            // half a download, or not ours: not used
    clear(); dir.createDirectory(); MemoryInputStream in (zip, false); ZipFile z (in);
    for (int i = 0; i < z.getNumEntries(); ++i) { const String name = z.getEntry (i)->filename.replaceCharacter ('\\', '/'); if (name.contains ("..") || name.startsWithChar ('/') || name.containsChar (':') || z.uncompressEntry (i, dir).failed()) { dir.deleteRecursively(); set (offline); return; } }
    if (! dir.getChildFile (exeName).existsAsFile() || ! dir.getChildFile (pluginName).isDirectory()) { dir.deleteRecursively(); set (offline); return; }
    mark.replaceWithText (o.print); set (ready);
}

// ---------------------------------------------------------------- putting it in place
File Updater::plugin()
{
   #if JUCE_WINDOWS
    return File::getSpecialLocation (File::windowsProgramFilesCommon).getChildFile ("VST3").getChildFile (pluginName);
   #else
    return File::getSpecialLocation (File::userHomeDirectory).getChildFile (".vst3").getChildFile (pluginName);
   #endif
}

bool Updater::swap (const File& from, const File& to)
{
    if (! from.existsAsFile() || ! to.getParentDirectory().createDirectory().wasOk()) return false;
    const File fresh = to.getSiblingFile (to.getFileName() + ".new"), old = to.getSiblingFile (to.getFileName() + "." + String::toHexString (Random::getSystemRandom().nextInt()) + ".old"); fresh.deleteFile(); if (! from.copyFileTo (fresh) || fresh.getSize() != from.getSize()) { fresh.deleteFile(); return false; }
    const bool had = to.existsAsFile(); if (had && ! to.moveFileTo (old)) { fresh.deleteFile(); return false; }     // a running program can't be deleted, but it can be renamed
    if (! fresh.moveFileTo (to)) { if (had) old.moveFileTo (to); fresh.deleteFile(); return false; }
    if (had) old.deleteFile(); return true;
}
void Updater::tidy (const File& dir) { for (auto& f : dir.findChildFiles (File::findFiles, false, "Obsidian Samples.*.old")) f.deleteFile(); }

int Updater::installHere (Prefs& p, bool plug, bool app)
{
    const File here = File::getSpecialLocation (File::currentExecutableFile).getParentDirectory(), from = here.getChildFile (pluginName), to = plugin();
    if (plug) for (auto& f : from.findChildFiles (File::findFiles, true)) { const File target = to.getChildFile (f.getRelativePathFrom (from)); tidy (target.getParentDirectory()); if (! swap (f, target)) return 2; }
    if (app) { const File target (p.app); if (target.getFileName() != exeName || ! swap (here.getChildFile (exeName), target)) return 3; } return 0;
}

void Updater::put()
{
    int b; { const ScopedLock l (lock); b = offer.build; } const File dir = staged (b), exe = dir.getChildFile (exeName); if (! exe.existsAsFile()) { set (idle); look(); return; }
    const File app = File::isAbsolutePath (prefs.app) ? File (prefs.app) : File(); const bool hasApp = app.existsAsFile() && app.getFileName() == exeName, hasPlugin = plugin().exists(), locked = hasApp && ! app.getParentDirectory().hasWriteAccess(); bool ok = true;
   #if JUCE_WINDOWS
    if (hasPlugin || locked)
    {
        const HRESULT com = CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED); const String line = String (hasPlugin ? "--install-plugin " : "") + (locked ? "--install-app" : ""); SHELLEXECUTEINFOW s {}; s.cbSize = sizeof (s); s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC; s.hwnd = GetForegroundWindow(); s.lpVerb = L"runas"; const String path = exe.getFullPathName(), where = dir.getFullPathName(); s.lpFile = path.toWideCharPointer(); s.lpParameters = line.toWideCharPointer(); s.lpDirectory = where.toWideCharPointer(); s.nShow = SW_HIDE;
        const bool started = ShellExecuteExW (&s) != 0; const DWORD error = started ? 0 : GetLastError(); DWORD code = 1; if (started && s.hProcess != nullptr) { for (int i = 0; i < 600 && ! threadShouldExit() && WaitForSingleObject (s.hProcess, 200) != WAIT_OBJECT_0; ++i) {} if (! GetExitCodeProcess (s.hProcess, &code)) code = 1; CloseHandle (s.hProcess); } if (SUCCEEDED (com)) CoUninitialize();
        if (error == ERROR_CANCELLED) { set (refused); return; } ok = started && code == 0; if (! ok) { set (failed, "The new files couldn't be put in place (" + String ((int) (started ? code : error)) + ")."); return; }
    }
   #endif
    if (hasApp && ! locked) { ok = swap (exe, app); if (! ok) { if (hasPlugin) noteInstalled (true, false, b); set (failed, "The app itself couldn't be replaced."); return; } }
    noteInstalled (hasPlugin, hasApp, b); set (isApp ? restart : done);
}
