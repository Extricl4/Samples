#pragma once
#include "Prefs.h"

// The kinds on the left, and the few words under each.
struct Kind { const char* id; const char* name; std::vector<const char*> words; };
const std::vector<Kind>& kinds();
juce::String kindName (const juce::String& id);

// Where you are, and which sounds that shows. No drawing in here.
class Browse
{
public:
    explicit Browse (Prefs& p) : prefs (p) {}
    struct Item { int sound = -1; juce::String name; int count = 0, set = -1; bool head() const { return sound < 0; } };

    Collection::Ptr all { new Collection() };
    juce::String pack, kind { "Drums" }, word, kit, open, form { "all" }, q, key, order { "name" };
    void setCollection (Collection::Ptr);
    int stamp = 1;                                              // goes up when the sounds or favourites change

    const std::vector<Item>& list();
    int  sounds();                                              // how many in the list, without headings
    bool isNew();                                               // true once after moving to another place
    bool has (const juce::String& kind) { return count (kind) > 0; }
    int  count (const juce::String& kind);                      // how many fit in that kind ("" = all)
    std::vector<std::pair<juce::String, juce::String>> words();  // what to put above the list: id, name
    std::vector<std::pair<int, int>> bubbles() { list(); return sets; }
    bool inner (int row) const { return row >= in.first && row <= in.second; }
    bool canFold() const { return form == "all" && q.isEmpty() && kit.isEmpty() && ! ownList(); }
    std::vector<int> partsOf (int sound) const;
    juce::String partsText (int sound) const;

    bool ownList() const { return kind == "Fav" || kind == "Bad" || prefs.folder (kind) != nullptr; }
    juce::StringArray bag() const;
    bool filtered() const { return form != "all" || key.isNotEmpty() || order != "name"; }
    const Group* kitGroup() const; int findGroup (const juce::String& id) const;

    // moving around
    void toKind (const juce::String& id); void toBag (const juce::String& id); void toPack (const juce::String& pack); void toSound (int); void search (const juce::String&); void unfilter() { form = "all"; key = {}; order = "name"; }
private:
    void refresh(); bool fits (const Sound&, bool anyPack) const; static bool found (const Sound&, const std::vector<std::string>&);
    std::vector<int> pool(); juce::String place() const;
    Prefs& prefs; std::vector<Item> items; std::vector<std::pair<int, int>> sets; std::pair<int, int> in { 1, 0 }; std::map<juce::String, int> counts; juce::String listKey, countKey, placeKey, wasKind { "Drums" }, wasWord; bool moved = true; int total = 0;
};
