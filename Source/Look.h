#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace look
{
    using juce::Colour;
    inline const Colour bg { 0xff18191b }, sidebar { 0xff1f2124 }, up { 0xff222427 }, hi { 0xff2c2f33 }, cream { 0xfff3ead8 }, ink { 0xff1b1c1e }, text { 0xffecedee }, dim { 0xffa4a7ac }, soft { 0xffcfd1d4 }, icon { 0xffc9cbcf }, chosen { 0xff3a3d42 }, card { 0xff292c30 }, field { 0xff363a3f }, found { 0xffffd48f }, white { 0xffffffff };

    // px and weight as in the design: 500, 600 or 700
    juce::Font font (float px, int weight, float spacing = 0.0f);
    float width (const juce::Font&, const juce::String&);
    void words (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&, Colour, juce::Justification = juce::Justification::centredLeft);
    void pill (juce::Graphics&, juce::Rectangle<float>, Colour, float radius = -1.0f);
    void ring (juce::Graphics&, juce::Rectangle<float>, Colour, float radius, float width);
    inline Colour mix (Colour a, Colour b, float t) { return a.interpolatedWith (b, juce::jlimit (0.0f, 1.0f, t)); }

    // line icons, 24 wide
    enum Icon { star, starFull, close, search, filter, down, back, plus, folder, pencil, playSmall, playBig, stopBig, previous, next, volume, options, wave, refresh };
    void draw (juce::Graphics&, Icon, juce::Rectangle<float> middleOf, float size, Colour, float turn = 0.0f);
    // the pictures on the left, 48 wide
    void kind (juce::Graphics&, const juce::String& id, juce::Rectangle<float>, Colour);
    void logo (juce::Graphics&, juce::Rectangle<float>);
    juce::Image shadow (int w, int h);

    class Theme : public juce::LookAndFeel_V4
    {
    public:
        Theme();
        juce::Font getPopupMenuFont() override { return font (15, 600); }
        void drawPopupMenuBackgroundWithOptions (juce::Graphics&, int, int, const juce::PopupMenu::Options&) override;
        void drawPopupMenuItemWithOptions (juce::Graphics&, const juce::Rectangle<int>&, bool, const juce::PopupMenu::Item&, const juce::PopupMenu::Options&) override;
        void getIdealPopupMenuItemSizeWithOptions (const juce::String&, bool, int, int&, int&, const juce::PopupMenu::Options&) override;
        void drawPopupMenuSectionHeaderWithOptions (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&, const juce::PopupMenu::Options&) override;
        int getPopupMenuBorderSizeWithOptions (const juce::PopupMenu::Options&) override { return 8; }
        void fillTextEditorBackground (juce::Graphics&, int, int, juce::TextEditor&) override {}
        void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override {}
    };
}
