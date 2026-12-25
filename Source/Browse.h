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
    juce::String pack, kind { "Drums" }, word, sub, kit, open, form { "all" }, q, key, order { "name" };
    void setCollection (Collection::Ptr);
    int stamp = 1;                                              // goes up when the sounds or favourites change

    const std::vector<Item>& list();
    int  sounds();                                              // how many in the list, without headings
    bool isNew();                                               // true once after moving to another place
    bool has (const juce::String& kind) { return count (kind) > 0; }
    int  count (const juce::String& kind);                      // how many fit in that kind ("" = all)
    // What to put above the list: id and name. In a pack that is the words of the kind you are on. Your own folders
    // and Favourites show their kinds first, and the words of the chosen kind in a second row.
    using Words = std::vector<std::pair<juce::String, juce::String>>;
    Words words(), more(); juce::String chosen (bool second) const { return second || facts().only.isNotEmpty() || facts().deep ? sub : word; } void pick (const juce::String& id, bool second);
    std::vector<std::pair<int, int>> bubbles() { list(); return sets; }
    bool inner (int row) const { return row >= in.first && row <= in.second; }
    bool canFold() const { return form == "all" && q.isEmpty() && kit.isEmpty() && ! ownList(); }
    std::vector<int> partsOf (int sound) const;
    juce::String partsText (int sound) const;

    bool ownList() const { return kind == "Fav" || kind == "Bad" || prefs.folder (kind) != nullptr; }
    juce::StringArray bag() const;
    bool filtered() const { return form != "all" || key.isNotEmpty() || order != "name"; }
    const Group* kitGroup() const; int findGroup (const juce::String& id) const;

    void settle();                                              // never leaves you without a kind

    // moving around
    void toKind (const juce::String& id); void toBag (const juce::String& id); void toPack (const juce::String& pack); void toSound (int); void search (const juce::String&); void unfilter() { form = "all"; key = {}; order = "name"; }
private:
    // what there is to choose from here, worked out once
    struct Facts { juce::String key; std::map<juce::String, std::set<juce::String>> bag; int sets = 0; juce::String only; bool deep = false; Words finer; };
    const Facts& facts() const; mutable Facts known;
    void refresh(); bool fits (const Sound&, bool anyPack) const; static bool found (const Sound&, const std::vector<std::string>&);
    std::vector<int> pool(); juce::String place() const, biggest() const; Words wordsOf (const juce::String& kind, std::function<bool (const char*)>) const;
    Prefs& prefs; std::vector<Item> items; std::vector<std::pair<int, int>> sets; std::pair<int, int> in { 1, 0 }; std::map<juce::String, int> counts; juce::String listKey, countKey, placeKey, wasKind { "Drums" }, wasWord; bool moved = true; int total = 0;
};
