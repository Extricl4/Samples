// The real window, clicked through by a robot:  obs_screens <where to put pictures> [samples folder]
#include "../Source/MainView.h"
#include "../Source/MainView.cpp"
#include <iostream>

static int fails = 0, good = 0;
static void check (bool ok, const String& s) { (ok ? good : fails)++; if (! ok) std::cout << "  FAILED: " << s << std::endl; }

struct Robot
{
    MainView& v; File out; double t = 1; int shots = 0; double worst = 0;
    void wait (double s = 0.6) { for (double e = t + s; t < e; t += 1 / 60.0) { v.frame (t); MessageManager::getInstance()->runDispatchLoopUntil (1); } }
    Image look() { return v.createComponentSnapshot (v.getLocalBounds(), true, 1.0f); }
    void shot (const String& n, float scale = 1) { const auto a = Time::getMillisecondCounterHiRes(); auto i = v.createComponentSnapshot (v.getLocalBounds(), true, scale); worst = jmax (worst, Time::getMillisecondCounterHiRes() - a); const File f = out.getChildFile (n + ".png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }
    MouseEvent event (Component& c, Point<float> p, ModifierKeys m, Point<float> from, bool moved = false, int clicks = 1) { return { Desktop::getInstance().getMainMouseSource(), p, m, 0, 0, 0, 0, 0, &c, &c, Time::getCurrentTime(), from, Time::getCurrentTime(), clicks, moved }; }
    void over (Component& c, Point<float> p) { c.mouseMove (event (c, p, {}, p)); }
    void click (Component& c, Point<float> p, int keys = 0) { const ModifierKeys m (ModifierKeys::leftButtonModifier | keys); over (c, p); c.mouseDown (event (c, p, m, p)); c.mouseUp (event (c, p, m, p)); wait (0.05); }
    void click (MainView::Panel& p, int id, int keys = 0) { const auto r = p.placeOf (id); check (! r.isEmpty(), "can't find button " + String (id)); if (! r.isEmpty()) click (p, r.getCentre(), keys); }
    void pull (MainView::Panel& p, int id) { const auto a = p.placeOf (id).getCentre(); p.mouseDown (event (p, a, ModifierKeys::leftButtonModifier, a)); p.mouseDrag (event (p, a + Point<float> (20, 5), ModifierKeys::leftButtonModifier, a, true)); }
    void wheel (Component& c, float notches) { MouseWheelDetails w; w.deltaX = 0; w.deltaY = notches * 120 / 256.0f; w.isReversed = w.isSmooth = w.isInertial = false; c.mouseWheelMove (event (c, c.getLocalBounds().toFloat().getCentre(), {}, {}), w); }
    void key (int k, int mods = 0) { v.keyPressed (KeyPress (k, mods, 0)); wait (0.05); }
    int rowOf (const String& part) { auto& l = v.where.list(); for (int i = 0; i < (int) l.size(); ++i) if (! l[(size_t) i].head() && v.where.all->sounds[(size_t) l[(size_t) i].sound]->title.containsIgnoreCase (part)) return i; return -1; }
};

static void tour (Robot& r)
{
    auto& v = r.v; using L = MainView::List; auto& w = v.where; auto nav = [&] (int i) { r.click (*v.side, MainView::Side::nav + i); };
    r.wait (1.5); r.shot ("01 drums"); check (w.sounds() > 1000, "drums listed"); check (v.selected != nullptr, "something is picked");
    r.click (*v.list, L::idOf (3, L::rowP)); r.wait (0.4); check (v.player.playing() || v.player.finished() > 0, "a click plays"); r.over (*v.list, v.list->geo (5).row.getCentre()); r.wait (0.3); r.shot ("02 clicked");
    // loops with parts
    nav (3); r.wait (1.2); r.shot ("03 melodies"); int row = -1; auto& l = w.list(); for (int i = 0; i < (int) l.size() && row < 0; ++i) if (! l[(size_t) i].head() && w.all->sounds[(size_t) l[(size_t) i].sound]->parts >= 4) row = i; check (row >= 0, "a loop with parts"); v.list->centre (row); r.wait (0.4); const int before = (int) w.list().size(); r.click (*v.list, L::idOf (row, L::chipP)); check ((int) w.list().size() > before, "parts open"); r.wait (0.12); r.shot ("04 opening"); r.wait (0.8); r.click (*v.list, L::idOf (row + 2, L::rowP)); r.wait (0.5); r.shot ("05 parts"); r.click (*v.list, L::idOf (row, L::chipP)); check ((int) w.list().size() == before, "parts close");
    // words above the list
    r.click (*v.words, MainView::Words::first + 2); check (w.word.isNotEmpty(), "a word is chosen"); r.wait (0.9); r.shot ("06 word"); r.click (*v.words, MainView::Words::first + 2); check (w.word.isEmpty(), "and let go");
    // search
    const String word = w.count ({}) > 5000 ? "dark" : "frost"; v.top->box.setText (word, true); r.wait (1.0); check (w.q == word && w.sounds() > 10, "search finds"); r.shot ("07 search"); const int all = w.sounds(); nav (3); r.wait (0.3); check (w.sounds() < all && w.kind == "Melody", "search inside a kind"); v.top->clear(); check (w.kind == "Melody" && w.q.isEmpty(), "clearing stays there"); v.top->box.setText ("zzqqx", true); r.wait (0.3); r.shot ("08 nothing"); v.top->clear();
    // packs
    v.openPop ("place"); r.wait (0.6); r.shot ("09 packs"); r.click (*v.pop, MainView::Pop::packBase + 4); r.wait (1.0); check (w.pack.isNotEmpty() && ! v.pop->isVisible(), "a pack is chosen"); r.shot ("10 in a pack"); r.click (*v.top, MainView::Top::out); check (w.pack.isEmpty(), "back to all packs");
    // filter
    v.openPop ("filter"); r.wait (0.4); r.click (*v.pop, MainView::Pop::formB + 2); r.wait (0.4); check (w.form == "loop", "only loops"); r.shot ("11 filter"); r.click (*v.pop, MainView::Pop::orderB + 1); r.wait (0.3); { double last = 0; bool sorted = true; for (auto& i : w.list()) { const double b = w.all->sounds[(size_t) i.sound]->bpm; if (b > 0) { sorted = sorted && b >= last; last = b; } } check (sorted, "slow to fast"); } r.click (*v.pop, MainView::Pop::unfilterB); check (! w.filtered(), "filter off");
    // options
    v.openPop ("opts"); r.wait (0.5); r.click (*v.pop, MainView::Pop::syncSw); r.click (*v.pop, MainView::Pop::higher); r.click (*v.pop, MainView::Pop::higher); r.wait (0.5); check (v.prefs.matchTempo && v.prefs.pitch == 2, "options change"); r.shot ("12 options"); r.click (*v.pop, MainView::Pop::zero); r.click (*v.pop, MainView::Pop::syncSw); r.click (*v.pop, Point<float> (5, 5)); check (! v.pop->isVisible(), "a click outside closes it");
    // favourites and folders
    nav (1); r.wait (0.4); for (int i : { 1, 2, 4 }) r.click (*v.list, L::idOf (i, L::starP)); check ((int) w.bag().size() == 0 && v.prefs.favourites().size() == 3, "three stars"); r.over (*v.side, v.side->placeOf (MainView::Side::add).getCentre()); r.wait (0.3); r.click (*v.side, MainView::Side::add); check (v.prefs.folders.size() == 1, "plus makes a folder"); r.wait (0.3); r.shot ("13 naming"); v.side->name.setText ("Drop ideas"); v.side->finish(); check (v.prefs.folders.size() == 1 && v.prefs.folders[0].name == "Drop ideas", "a folder is named");
    r.click (*v.list, L::idOf (3, L::rowP)); r.click (*v.list, L::idOf (6, L::rowP), ModifierKeys::shiftModifier); check (v.picked.size() == 4, "shift picks a row of sounds"); r.wait (0.3); r.pull (*v.list, L::idOf (4, L::rowP)); check (v.dragging && v.dragged.size() == 4, "all four are dragged"); const auto at = v.getLocalPoint (v.side.get(), v.side->folderAt (0).getCentre()); v.fileDragMove ({}, (int) at.x, (int) at.y); r.wait (0.4); r.shot ("14 dragging"); check (v.hot == v.prefs.folders[0].id, "the folder lights up"); v.filesDropped ({}, (int) at.x, (int) at.y); check (v.prefs.folders[0].sounds.size() == 4, "four sounds land in it"); r.wait (0.9); check (! v.dragging, "dragging is over");
    r.click (*v.side, MainView::Side::folderRow); r.wait (0.8); check (w.sounds() == 4, "the folder shows them"); r.over (*v.list, v.list->geo (1).row.getCentre()); r.wait (0.3); r.shot ("15 my folder"); r.click (*v.list, L::idOf (0, L::outP)); check (w.sounds() == 3, "one is taken out"); nav (0); r.wait (0.6); check (w.sounds() == 3, "favourites"); r.shot ("16 favourites");
    // same kit
    nav (1); row = -1; for (int i = 0; i < (int) w.list().size() && row < 0; ++i) if (! w.list()[(size_t) i].head()) { auto& s = *w.all->sounds[(size_t) w.list()[(size_t) i].sound]; if (s.group >= 0 && w.all->groups[(size_t) s.group].what == "Drum kit") row = i; } v.list->centre (row); r.wait (0.2); r.click (*v.list, L::idOf (row, L::rowP)); r.wait (0.2); r.click (*v.deck, MainView::Deck::kitB); r.wait (0.9); check (w.kitGroup() != nullptr, "same kit"); r.shot ("17 kit"); r.click (*v.words, MainView::Words::kitStar); check (v.prefs.isFav ("g|" + w.kit), "the kit is a favourite"); r.click (*v.words, MainView::Words::back); check (w.kit.isEmpty() && v.spot == row, "back to the same place"); nav (0); r.click (*v.words, MainView::Words::first + (int) w.words().size() - 1); r.wait (0.8); r.shot ("18 kits and sets"); check (w.word == "Sets" && w.sounds() > 3, "favourite sets");
    nav (8); r.wait (1.2); r.click (*v.list, L::idOf (1, L::rowP)); r.wait (0.5); r.shot ("19 midi"); nav (9); r.wait (1.0); r.shot ("20 more"); nav (6); r.wait (1.0); r.shot ("21 pads");
}

static void rolling (Robot& r)
{
    auto& v = r.v; r.click (*v.side, MainView::Side::nav + 1); r.wait (0.3); v.list->toTop(); r.wheel (*v.list, -1); r.wait (0.6); const float one = v.list->pos; check (one > 90 && one < 120, "one notch of the wheel moves two rows: " + String (one)); r.wait (1.5); check (v.list->pos == one, "and then it stays"); for (int i = 0; i < 10; ++i) { r.wheel (*v.list, -1); r.wait (0.03); } r.wait (0.8); check (std::abs (v.list->pos - 11 * one) < 1, "ten more: " + String (v.list->pos)); for (int i = 0; i < 11; ++i) r.wheel (*v.list, 1); r.wait (1); check (v.list->pos == 0, "back at the top");
    double worst = 0, sum = 0; int n = 0; for (int i = 0; i < 90; ++i) { r.wheel (*v.list, -2); r.wait (0.016); const auto a = Time::getMillisecondCounterHiRes(); auto im = v.list->createComponentSnapshot (v.list->getLocalBounds(), true, 1.0f); const double ms = Time::getMillisecondCounterHiRes() - a; worst = jmax (worst, ms); sum += ms; ++n; } std::cout << "  drawing the list while scrolling: " << String (sum / n, 1) << " ms on average, " << String (worst, 1) << " ms at most (without a graphics card)" << std::endl;
    r.wait (0.5); r.shot ("22 far down"); { const auto was = v.getBounds(); for (auto z : { Point<int> (760, 520), Point<int> (900, 560), Point<int> (1920, 1080) }) { v.setSize (z.x, z.y); r.wait (0.4); r.shot ("size " + String (z.x)); check (v.deck->nameR.getWidth() > 40 && v.deck->nameR.getRight() <= v.deck->timeR.getX() + 1, "the name fits at " + String (z.x)); check (v.list->getHeight() > 100, "the list fits at " + String (z.x)); for (auto id : { "place", "filter", "opts" }) { v.openPop (id); r.wait (0.3); check (v.pop->getLocalBounds().toFloat().contains (v.pop->card), String (id) + " fits at " + String (z.x)); if (z.x == 760) r.shot ("size 760 " + String (id)); v.openPop ({}); } } v.setSize (was.getWidth(), was.getHeight()); r.wait (0.3); } auto& bar = *v.list; const auto t = bar.thumb(); bar.mouseDown (r.event (bar, t.getCentre(), ModifierKeys::leftButtonModifier, t.getCentre())); bar.mouseDrag (r.event (bar, { t.getCentreX(), (float) bar.getHeight() }, ModifierKeys::leftButtonModifier, t.getCentre(), true)); bar.mouseUp (r.event (bar, { t.getCentreX(), (float) bar.getHeight() }, {}, t.getCentre(), true)); check (bar.pos == bar.maxScroll(), "the bar goes to the end"); r.wait (0.2);
    r.key (KeyPress::endKey); r.click (*v.side, MainView::Side::nav + 3); r.click (*v.side, MainView::Side::nav + 1); r.key (KeyPress::downKey); check (v.spot >= 0 && v.spot <= 2, "arrow keys begin at the top of a new list: " + String (v.spot));
    v.list->toTop(); r.click (*v.list, MainView::List::idOf (2, MainView::List::rowP)); const String first = v.selected->id; for (int i = 0; i < 40; ++i) r.key (KeyPress::downKey); check (v.spot >= 40, "arrow keys move"); r.wait (0.4); const float y = v.list->yOf (v.spot); check (y >= 0 && y + 52 <= (float) v.list->getHeight(), "and the row stays in view"); for (int i = 0; i < 60; ++i) r.key (KeyPress::upKey); check (v.spot <= 1, "up to the top " + String (v.spot)); r.wait (0.4); check (v.list->pos == 0, "with its heading"); r.key (KeyPress::endKey); check (v.spot == (int) v.where.list().size() - 1, "End"); r.key (KeyPress::homeKey); check (v.spot <= 1, "Home"); r.key (KeyPress::spaceKey); const bool a = v.player.playing(); r.key (KeyPress::spaceKey); check (a != v.player.playing(), "Space stops and starts"); const bool f = v.prefs.isFav (v.selected->id); r.key ('f'); check (v.prefs.isFav (v.selected->id) != f, "F stars"); r.key ('f');
}

// clicks everywhere, like a cat on the desk
static void monkey (Robot& r, int count)
{
    auto& v = r.v; Random x (7); const auto from = Time::getMillisecondCounterHiRes(); for (int i = 0; i < count; ++i)
    {
        MainView::Panel* all[] { v.side.get(), v.top.get(), v.words.get(), v.list.get(), v.list.get(), v.list.get(), v.deck.get() }; MainView::Panel* p = v.pop->isVisible() ? (MainView::Panel*) v.pop.get() : all[x.nextInt (7)]; auto z = p->zones(); if (z.empty()) { v.where.unfilter(); v.where.toKind ("Drums"); v.changed(); continue; } auto& q = z[(size_t) x.nextInt ((int) z.size())];
        if ((p == v.pop.get() && (q.id == MainView::Pop::addB || (q.id >= MainView::Pop::rootB && q.id < MainView::Pop::rootB + 10) || q.id == MainView::Pop::keyB || q.id == MainView::Pop::instB || q.id == MainView::Pop::deviceB)) || (p == v.top.get() && q.id == MainView::Top::add)) { if (p == v.pop.get()) v.openPop ({}); continue; }
        const int act = x.nextInt (12); if (act < 7) { const auto c = q.r.getCentre(); const ModifierKeys m (ModifierKeys::leftButtonModifier | (act == 0 ? ModifierKeys::shiftModifier : act == 1 ? ModifierKeys::ctrlModifier : 0)); p->mouseMove (r.event (*p, c, {}, c)); p->mouseDown (r.event (*p, c, m, c)); p->mouseUp (r.event (*p, c, m, c)); }
        else if (act == 7) { r.wheel (*p, (float) (x.nextInt (9) - 4)); } else if (act == 8 && ! v.pop->isVisible()) { const int k[] { KeyPress::downKey, KeyPress::upKey, KeyPress::pageDownKey, KeyPress::leftKey, KeyPress::rightKey, KeyPress::spaceKey, KeyPress::endKey, 'f' }; v.keyPressed (KeyPress (k[x.nextInt (8)])); } else if (act == 9) { const char* s[] { "", "dark", "kick", "140", "c#m", "snare hard", "x", "808 " }; v.top->box.setText (s[x.nextInt (8)], true); } else if (act == 10 && q.drag) { q.drag(); const String d[] { "Fav", "new", "", v.prefs.folders.empty() ? String() : v.prefs.folders.back().id }; v.dropOn (d[x.nextInt (4)]); if (v.editing.isNotEmpty()) v.side->finish(); } else if (act == 11) { v.setSize (760 + x.nextInt (900), 520 + x.nextInt (500)); }
        if (i % 4 == 0) r.wait (0.02); if (i % 12 == 0) { r.look(); } if (v.prefs.folders.size() > 30) v.deleteFolder (v.prefs.folders.front().id);
        const auto& l = v.where.list(); if (v.spot >= (int) l.size()) check (false, "the picked row is gone"); for (auto& it : l) if (it.sound >= (int) v.where.all->sounds.size()) check (false, "a row without a sound");
    }
    check (true, "monkey"); std::cout << "  " << count << " random clicks in " << String ((Time::getMillisecondCounterHiRes() - from) / 1000, 1) << " s, nothing broke" << std::endl;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const StringArray a (argv + 1, argc - 1); const File out = File::getCurrentWorkingDirectory().getChildFile (a[0]); out.createDirectory(); Library::dataFolder().getChildFile ("settings.json").deleteFile();
    {
        Shared shared; shared.prefs.first = false; Player player; player.prepare (48000, 512); std::atomic<bool> quit { false }; std::thread sound ([&] { AudioBuffer<float> b (2, 512); while (! quit) { b.clear(); player.process (b, {}); Thread::sleep (10); } });
        {
            MainView v ({ shared, player, a.contains ("plugin"), [&] { return a.contains ("plugin") ? 174.0 : 0.0; }, [] { return String ("Focusrite USB ASIO"); }, {} }); v.testing = true; Robot r { v, out }; v.setSize (1240, 800); v.setVisible (true); if (a.contains ("window")) v.addToDesktop (ComponentPeer::windowHasTitleBar);
            r.wait (0.5); r.shot ("00 first start"); if (a.size() > 1) { v.addFolders ({ File::getCurrentWorkingDirectory().getChildFile (a[1]).getFullPathName() }); r.wait (0.4); r.shot ("00 reading"); const auto t = Time::getMillisecondCounterHiRes(); while (shared.library.busy() || v.where.all->sounds.empty()) { r.wait (0.02); if (Time::getMillisecondCounterHiRes() - t > 90000) break; } std::cout << "  sounds: " << v.where.all->sounds.size() << std::endl;
                if (a.contains ("small")) { v.setSize (980, 680); } tour (r); rolling (r); if (! a.contains ("quick")) monkey (r, a.contains ("long") ? 30000 : 4000); }
        }
        quit = true; sound.join();
    }
    std::cout << (fails ? String (fails) + " FAILED, " : String ("ALL GOOD: ")) << good << " checks" << std::endl; return fails ? 1 : 0;
}
