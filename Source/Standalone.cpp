// The app. Only built into "Obsidian Samples.exe", not into the plugin.
#include <juce_core/system/juce_TargetPlatform.h>
#if JucePlugin_Build_Standalone
#include "MainView.h"
#include <juce_audio_devices/juce_audio_devices.h>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <dwmapi.h>
 #pragma comment(lib, "dwmapi.lib")
#endif
using namespace juce;

class ObsidianSamplesApp : public JUCEApplication, private AudioIODeviceCallback, private ChangeListener
{
public:
    const String getApplicationName() override { return "Obsidian Samples"; } const String getApplicationVersion() override { return JucePlugin_VersionString; } bool moreThanOneInstanceAllowed() override { return false; }
    void initialise (const String& line) override
    {
        std::unique_ptr<XmlElement> saved (shared->prefs.audio.isEmpty() ? nullptr : XmlDocument::parse (shared->prefs.audio).release()); devices.initialise (0, 2, saved.get(), true); if (devices.getCurrentAudioDevice() == nullptr) devices.initialiseWithDefaultDevices (0, 2); devices.addAudioCallback (this); devices.addChangeListener (this);
        window = std::make_unique<Window> (*this); anotherInstanceStarted (line);
    }
    void shutdown() override { devices.removeChangeListener (this); devices.removeAudioCallback (this); if (window != nullptr) { shared->prefs.window = window->getWindowStateAsString(); shared->prefs.saveNow(); } window = nullptr; devices.closeAudioDevice(); }
    void systemRequestedQuit() override { quit(); }
    void anotherInstanceStarted (const String& line) override { if (window == nullptr) return; window->toFront (true); StringArray f; for (auto& a : StringArray::fromTokens (line, " ", "\"")) if (File::isAbsolutePath (a.unquoted())) f.add (a.unquoted()); if (! f.isEmpty()) window->main().addFolders (f); }

private:
    struct Window : DocumentWindow
    {
        explicit Window (ObsidianSamplesApp& a) : DocumentWindow ("Obsidian Samples", look::sidebar, allButtons), app (a)
        {
            auto* v = new MainView ({ *a.shared, a.player, false, {}, [&a] { return a.device(); }, [&a] (PopupMenu& m) { a.deviceMenu (m); } }); setUsingNativeTitleBar (true); setContentOwned (v, true); setResizable (true, false); setResizeLimits (MainView::minWidth, MainView::minHeight, 10000, 10000);
            if (! restoreWindowStateFromString (a.shared->prefs.window)) { juce::Rectangle<int> room (1240, 800); if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) room = d->userBounds.toNearestInt().reduced (20, 30); centreWithSize (jmin (1240, room.getWidth()), jmin (800, room.getHeight())); } setVisible (true); dark(); v->grabKeyboardFocus();
        }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
        MainView& main() { return *static_cast<MainView*> (getContentComponent()); }
        // a dark title bar that melts into the window
        void dark()
        {
           #if JUCE_WINDOWS
            if (auto* h = (HWND) getWindowHandle()) { const BOOL on = TRUE; DwmSetWindowAttribute (h, 20, &on, sizeof (on)); const COLORREF c = RGB (0x18, 0x19, 0x1b); DwmSetWindowAttribute (h, 35, &c, sizeof (c)); }
           #endif
        }
        ObsidianSamplesApp& app;
    };

    // ---- the sound output
    String device() { auto* d = devices.getCurrentAudioDevice(); return d != nullptr ? d->getName() : String ("No sound output"); }
    void use (const String& type, const String& name) { devices.setCurrentAudioDeviceType (type, true); auto s = devices.getAudioDeviceSetup(); s.outputDeviceName = name; s.inputDeviceName = {}; s.useDefaultInputChannels = s.useDefaultOutputChannels = true; const String e = devices.setAudioDeviceSetup (s, true); if (e.isNotEmpty()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Obsidian Samples", name + " can't be used right now.\n" + e); }
    void deviceMenu (PopupMenu& m)
    {
        auto* now = devices.getCurrentAudioDevice(); for (auto* t : devices.getAvailableDeviceTypes()) { t->scanForDevices(); const auto names = t->getDeviceNames (false); if (names.isEmpty()) continue; const String type = t->getTypeName(); m.addSectionHeader (type); for (auto& n : names) m.addItem (n, true, now != nullptr && now->getName() == n && devices.getCurrentAudioDeviceType() == type, [this, type, n] { use (type, n); }); }
        if (now != nullptr && now->hasControlPanel()) { m.addSeparator(); m.addItem ("Device settings", [this] { if (auto* d = devices.getCurrentAudioDevice()) if (d->showControlPanel()) devices.restartLastAudioDevice(); }); }
    }
    void changeListenerCallback (ChangeBroadcaster*) override { if (auto x = devices.createStateXml()) { shared->prefs.audio = x->toString(); shared->prefs.changed(); } }
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* out, int channels, int n, const AudioIODeviceCallbackContext&) override
    {
        for (int c = 0; c < channels; ++c) if (out[c] != nullptr) FloatVectorOperations::clear (out[c], n); float* two[2] { nullptr, nullptr }; int k = 0; for (int c = 0; c < channels && k < 2; ++c) if (out[c] != nullptr) two[k++] = out[c]; if (k == 0) return; ScopedNoDenormals quick; AudioBuffer<float> b (two, k, n); player.process (b, {});
    }
    void audioDeviceAboutToStart (AudioIODevice* d) override { player.prepare (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples()); }
    void audioDeviceStopped() override {}

    SharedResourcePointer<Shared> shared; Player player; AudioDeviceManager devices; std::unique_ptr<Window> window;
};
JUCE_CREATE_APPLICATION_DEFINE (ObsidianSamplesApp)
#endif
