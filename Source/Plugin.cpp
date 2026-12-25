#include "MainView.h"
#include <juce_audio_processors/juce_audio_processors.h>
using namespace juce;

// The plugin: plays what you click in the window, in step with the song if you want.
class ObsidianSamplesPlugin : public AudioProcessor
{
public:
    ObsidianSamplesPlugin() : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)) {}
    const String getName() const override { return "Obsidian Samples"; }
    void prepareToPlay (double rate, int block) override { player.prepare (rate, block); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == AudioChannelSet::stereo() || l.getMainOutputChannelSet() == AudioChannelSet::mono(); }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; } double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }      // keeps Cubase from switching the plugin off while it is quiet
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {} const String getProgramName (int) override { return {}; } void changeProgramName (int, const String&) override {}

    using AudioProcessor::processBlock;
    void processBlock (AudioBuffer<float>& b, MidiBuffer& m) override
    {
        ScopedNoDenormals quick; m.clear(); b.clear(); Player::Host h; if (auto* p = getPlayHead()) if (const auto i = p->getPosition()) { if (const auto t = i->getBpm(); t && *t > 0) { h.valid = true; h.bpm = *t; tempo = *t; } if (const auto q = i->getPpqPosition()) h.beat = *q; h.running = h.valid && i->getIsPlaying(); }
        if (isNonRealtime()) return;                 // listening never ends up in your exported song
        player.process (b, h);
    }
    bool hasEditor() const override { return true; } AudioProcessorEditor* createEditor() override;
    void getStateInformation (MemoryBlock& b) override { const String s = JSON::toString (getView(), true); b.append (s.toRawUTF8(), s.getNumBytesAsUTF8()); }
    void setStateInformation (const void* d, int n) override { var v; if (JSON::parse (String::fromUTF8 (static_cast<const char*> (d), n), v).wasOk()) setView (v); }

    var getView() { const ScopedLock l (viewLock); return view; } void setView (const var& v) { const ScopedLock l (viewLock); view = v; }
    Player player; std::atomic<double> tempo { 0 };
private:
    var view; CriticalSection viewLock;
};

class ObsidianSamplesEditor : public AudioProcessorEditor, private Timer
{
public:
    explicit ObsidianSamplesEditor (ObsidianSamplesPlugin& p) : AudioProcessorEditor (p), plugin (p), main ({ *shared, p.player, true, [&p] { return p.tempo.load(); }, {}, {} })
    {
        addAndMakeVisible (main); const var v = p.getView(); main.loadState (v); setResizable (true, true); setResizeLimits (MainView::minWidth, MainView::minHeight, 2200, 1500); setSize (jlimit (MainView::minWidth, 2200, (int) v.getProperty ("w", 1060)), jlimit (MainView::minHeight, 1500, (int) v.getProperty ("h", 720))); if (resizableCorner != nullptr) resizableCorner->toFront (false); startTimer (700);
    }
    ~ObsidianSamplesEditor() override { stopTimer(); plugin.setView (main.saveState()); }
    void resized() override { main.setBounds (getLocalBounds()); }
    void paint (Graphics& g) override { g.fillAll (look::bg); }
private:
    void timerCallback() override { plugin.setView (main.saveState()); }          // so a saved project remembers where you were
    SharedResourcePointer<Shared> shared; ObsidianSamplesPlugin& plugin; MainView main;
};
AudioProcessorEditor* ObsidianSamplesPlugin::createEditor() { return new ObsidianSamplesEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ObsidianSamplesPlugin(); }
