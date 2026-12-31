#pragma once
#include "Browse.h"
#include "Player.h"
#include "Updater.h"
#include "Look.h"

// What the plugin and the app share, once per program.
struct Shared { Prefs prefs; Library library; Updater updater { prefs }; };

// The whole window. Used by the plugin and by the app.
class MainView : public juce::Component, public juce::DragAndDropContainer, public juce::FileDragAndDropTarget, private juce::ChangeListener
{
public:
    struct Setup
    {
        Shared& shared; Player& player; bool plugin = false;
        std::function<double()> songTempo;                              // plugin: the tempo of the project, 0 if unknown
        std::function<juce::String()> deviceName; std::function<void (juce::PopupMenu&)> deviceMenu;     // app: sound output
        std::function<void()> restart;                                  // app: close and start again
    };
    explicit MainView (Setup); ~MainView() override;

    void resized() override; void paint (juce::Graphics&) override; void paintOverChildren (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override; void fileDragMove (const juce::StringArray&, int, int) override; void fileDragExit (const juce::StringArray&) override; void filesDropped (const juce::StringArray&, int, int) override;

    juce::var saveState() const; void loadState (const juce::var&);
    static constexpr int minWidth = 760, minHeight = 520;

    class Panel; class Side; class Top; class Words; class List; class Deck; class Pop; class Tip;

    // ---- what you can do
    Browse& browse() { return where; }
    const Sound* now() const { return selected; }
    void choose (int row, const juce::ModifierKeys&, bool force = false); bool move (int by, bool force = false); void play (double from = 0); void stop(); void flip(); void again();
    void fold (const juce::String& id); void star (const juce::String& id); void openPop (const juce::String&); void changed (bool jump = false);
    void go (int by);                                  // back (-1) and forward (1), like in a browser
    void addSamples(); void addFolders (const juce::StringArray&); void removeFolder (const juce::String&);
    void grab (juce::StringArray ids, juce::Component*); void dropOn (const juce::String& where); void newFolder (const juce::StringArray&); void renameFolder (const juce::String& id, const juce::String& name); void deleteFolder (const juce::String& id);
    double tempo() const; Player::Settings settings() const; bool mid() const { return getWidth() < 1120; }
    float rowHeight() const { return juce::jlimit (35.0f, 46.0f, (float) getHeight() * 0.052f); }

    void frame (double seconds);                       // one step of all movement; called by the screen, or by the tests
    Setup setup; Prefs& prefs; Library& library; Player& player; Browse where; Sound::Ptr selected; juce::StringArray picked; int spot = -1; juce::String popName, editing;
    juce::StringArray dragged; bool dragging = false, dropHint = false, hop = false; juce::String hot, flash; double flashUntil = 0, clock = 0; int opened = 0;
    std::unique_ptr<Side> side; std::unique_ptr<Top> top; std::unique_ptr<Words> words, subs; std::unique_ptr<List> list; std::unique_ptr<Deck> deck; std::unique_ptr<Pop> pop; std::unique_ptr<Tip> tip;
    int spotIn(); void showMenu (juce::PopupMenu, juce::Rectangle<int> under, std::function<void (int)>);
    bool testing = false, noSound = false;             // noSound: nobody is asking the player for sound
    // where you have been, for back and forward
    struct Step { juce::String pack, kind, word, sub, kit, q, open; float at = 0; bool operator== (const Step& o) const { return pack == o.pack && kind == o.kind && word == o.word && sub == o.sub && kit == o.kit && q == o.q; } };
    std::vector<Step> path; int here = -1; bool travelling = false;
    struct SideButtons : juce::MouseListener { explicit SideButtons (MainView& v) : ui (v) {} void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isBackButtonDown()) ui.go (-1); else if (e.mods.isForwardButtonDown()) ui.go (1); } MainView& ui; } sideButtons { *this };
private:
    Step stepNow() const; void noteStep();
    void arrange(); float subsNow = 0, subsWant = 0; bool restart = false; void changeListenerCallback (juce::ChangeBroadcaster*) override; void takeSounds(); void pickFirst(); void lookAhead();
    look::Theme theme; int endings = 0, shapes = 0, pulse = 0; double nextAt = 0, pulseAt = 0; double last = 0; std::unique_ptr<juce::FileChooser> chooser; juce::String goTo; juce::VBlankAttachment screen;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainView)
};
