#pragma once
#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <map>
#include <atomic>

// A tiny web server on this computer that plays GitHub, for testing updates.
struct Web : juce::Thread
{
    juce::StreamingSocket door; std::map<juce::String, juce::MemoryBlock> files; juce::CriticalSection lock; std::atomic<int> asked { 0 }, slow { 0 }; std::atomic<bool> cut { false };
    Web() : Thread ("web") { door.createListener (0, "127.0.0.1"); startThread(); }
    ~Web() override { signalThreadShouldExit(); door.close(); stopThread (4000); }
    juce::String at (const juce::String& name) const { return "http://127.0.0.1:" + juce::String (door.getBoundPort()) + "/" + name; }
    void put (const juce::String& name, const juce::MemoryBlock& b) { const juce::ScopedLock l (lock); files[name] = b; }
    void put (const juce::String& name, const juce::String& s) { put (name, juce::MemoryBlock (s.toRawUTF8(), s.getNumBytesAsUTF8())); }
    // a new version: the zip and the note about it
    static juce::MemoryBlock zip (const std::map<juce::String, juce::String>& parts) { juce::ZipFile::Builder z; for (auto& [n, t] : parts) z.addEntry (new juce::MemoryInputStream (t.toRawUTF8(), t.getNumBytesAsUTF8(), true), 6, n, juce::Time::getCurrentTime()); juce::MemoryOutputStream o; z.writeToStream (o, nullptr); return o.getMemoryBlock(); }
    void offer (int build, const juce::MemoryBlock& z, juce::String print = {}, juce::String url = {}, juce::StringArray notes = { "Buttons on the side of the mouse go back and forward.", "It can update itself." })
    {
        const juce::String name = "update-" + juce::String (build) + ".zip"; put (name, z); auto* o = new juce::DynamicObject(); const juce::var v (o); o->setProperty ("build", build); o->setProperty ("zip", url.isEmpty() ? name : url); o->setProperty ("sha256", print.isEmpty() ? juce::SHA256 (z).toHexString() : print); o->setProperty ("size", (juce::int64) z.getSize()); juce::Array<juce::var> n; for (auto& s : notes) n.add (s); o->setProperty ("notes", n); put ("update.json", juce::JSON::toString (v));
    }
    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> c (door.waitForNextConnection()); if (c == nullptr) { wait (20); continue; } juce::String head; char b; while (! threadShouldExit() && ! head.endsWith ("\r\n\r\n") && c->waitUntilReady (true, 2000) == 1 && c->read (&b, 1, true) == 1) head << juce::String::charToString ((juce::juce_wchar) (juce::uint8) b);
            const juce::String name = head.fromFirstOccurrenceOf (" /", false, false).upToFirstOccurrenceOf (" ", false, false); juce::MemoryBlock m; bool known; { const juce::ScopedLock l (lock); known = files.count (name) > 0; if (known) m = files[name]; } ++asked;
            const juce::String h = (known ? "HTTP/1.1 200 OK" : "HTTP/1.1 404 Not Found") + juce::String ("\r\nContent-Length: ") + juce::String ((int) m.getSize()) + "\r\nConnection: close\r\n\r\n"; c->write (h.toRawUTF8(), (int) h.getNumBytesAsUTF8());
            const int all = cut && name.endsWith (".zip") ? (int) m.getSize() / 2 : (int) m.getSize(); for (int i = 0; i < all && ! threadShouldExit();) { const int n = juce::jmin (slow > 0 ? 200 : 65536, all - i); if (c->write (juce::addBytesToPointer (m.getData(), i), n) != n) break; i += n; if (slow > 0) wait (slow); }
        }
    }
};
