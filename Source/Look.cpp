#include "Look.h"
#include <BinaryData.h>
using namespace juce;

namespace look
{
Font font (float px, int weight, float spacing)
{
    static const Typeface::Ptr faces[3] { Typeface::createSystemTypefaceFor (BinaryData::FigtreeMedium_ttf, BinaryData::FigtreeMedium_ttfSize), Typeface::createSystemTypefaceFor (BinaryData::FigtreeSemiBold_ttf, BinaryData::FigtreeSemiBold_ttfSize), Typeface::createSystemTypefaceFor (BinaryData::FigtreeBold_ttf, BinaryData::FigtreeBold_ttfSize) };
    return Font (FontOptions (faces[weight >= 700 ? 2 : weight >= 600 ? 1 : 0]).withPointHeight (px).withKerningFactor (spacing));
}
float width (const Font& f, const String& s) { return GlyphArrangement::getStringWidth (f, s); }
void words (Graphics& g, const String& s, Rectangle<float> r, const Font& f, Colour c, Justification j) { if (s.isEmpty() || r.getWidth() <= 0) return; g.setColour (c); g.setFont (f); g.drawText (s, r, j, true); }
void pill (Graphics& g, Rectangle<float> r, Colour c, float radius) { if (c.isTransparent()) return; g.setColour (c); g.fillRoundedRectangle (r, radius < 0 ? r.getHeight() * 0.5f : radius); }
void ring (Graphics& g, Rectangle<float> r, Colour c, float radius, float w) { g.setColour (c); g.drawRoundedRectangle (r.reduced (w * 0.5f), radius - w * 0.5f, w); }

static Path line (const char* d, float w) { Path p = Drawable::parseSVGPath (d), o; PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (o, p, {}, 8.0f); return o; }
// a filled shape with a rounded edge around it (kept apart: together they would cut holes in each other)
struct Shape { Path a, b; Shape (Path l) : a (std::move (l)) {} Shape (Path f, Path l) : a (std::move (f)), b (std::move (l)) {} void fill (Graphics& g, const AffineTransform& t) const { g.fillPath (a, t); if (! b.isEmpty()) g.fillPath (b, t); } };
static Shape solid (const char* d, float w) { return { Drawable::parseSVGPath (d), line (d, w) }; }

void draw (Graphics& g, Icon i, Rectangle<float> r, float size, Colour c, float turn)
{
    static const char* starD = "M12 3.5l2.6 5.4 5.9.8-4.3 4.1 1 5.9L12 16.9l-5.2 2.8 1-5.9-4.3-4.1 5.9-.8z";
    static const std::vector<Shape> paths {
        line (starD, 2.2f), solid (starD, 2.2f), line ("M5 5l14 14M19 5L5 19", 3), line ("M4 10.5a6.5 6.5 0 1 0 13 0a6.5 6.5 0 1 0 -13 0M15.5 15.5L21 21", 2.6f), line ("M4 7h16M7.5 12.5h9M10.5 18h3", 2.6f), line ("M5 9l7 7 7-7", 3), line ("M15 5l-7 7 7 7", 3), line ("M12 5v14M5 12h14", 2.8f),
        line ("M3 7a2 2 0 0 1 2-2h4l2.500 3H19a2 2 0 0 1 2 2v7a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z", 2.2f), line ("M4 20l1-5L16 4l4 4L9 19z", 2.4f), solid ("M8 5v14l11-7z", 3), solid ("M8 5v14l11-7z", 3), solid ("M7 7h10v10H7z", 3), Shape (Drawable::parseSVGPath ("M18 6v12l-9-6z"), line ("M18 6v12l-9-6zM6 6v12", 2)), Shape (Drawable::parseSVGPath ("M6 6v12l9-6z"), line ("M6 6v12l9-6zM18 6v12", 2)),
        line ("M11 5L6 9H3v6h3l5 4zM15.5 9a4 4 0 0 1 0 6", 2.4f), line ("M4 7h8M19 7h1M4 17h1M12 17h8M12.5 7a3 3 0 1 0 6 0a3 3 0 1 0 -6 0M5.5 17a3 3 0 1 0 6 0a3 3 0 1 0 -6 0", 2.4f), line ("M4 10v4M8 6v12M12 9v6M16 4v16M20 10v4", 2.8f), line ("M19 12a7 7 0 1 1-2.2-5.1M19.500 3.500V8H15", 2.6f) };
    g.setColour (c); const float s = size / 24.0f; paths[(size_t) i].fill (g, AffineTransform::translation (-12, -12).rotated (turn).scaled (s).translated (r.getCentre()));
}

void kind (Graphics& g, const String& id, Rectangle<float> r, Colour c)
{
    struct Pic { std::vector<Path> soft, full; };
    auto make = [] (const char* a, const char* b, const char* cc, const char* d, float w, float turn = 0) { Pic p; if (*a) p.soft.push_back (Drawable::parseSVGPath (a)); if (*cc) p.soft.push_back (line (cc, 4)); if (*b) { Path f = Drawable::parseSVGPath (b); f.setUsingNonZeroWinding (false); p.full.push_back (f); if (w > 0) p.full.push_back (line (b, w)); } if (*d) p.full.push_back (line (d, 4)); if (turn != 0) for (auto* v : { &p.soft, &p.full }) for (auto& x : *v) x.applyTransform (AffineTransform::rotation (turn, 24, 24)); return p; };
    static const std::map<String, Pic> pics {
        { "Fav", make ("", "M24 7l5.2 10.9 11.9 1.6-8.7 8.3 2.2 11.8L24 33.9l-10.6 5.7 2.2-11.8-8.7-8.3 11.9-1.6z", "", "", 4) },
        { "Drums", make ("M6 22v13c0 4 8 7 18 7s18-3 18-7V22z", "M6 22a18 7 0 1 0 36 0a18 7 0 1 0 -36 0z", "", "M7 5l11 11M41 5L30 16", 0) },
        { "Bass", make ("M17 3h14a8 8 0 0 1 8 8v26a8 8 0 0 1 -8 8h-14a8 8 0 0 1 -8 -8v-26a8 8 0 0 1 8 -8z", "M13.5 29a10.5 10.5 0 1 0 21 0a10.5 10.5 0 1 0 -21 0zM20 29a4 4 0 1 0 8 0a4 4 0 1 0 -8 0zM20.4 11.5a3.6 3.6 0 1 0 7.2 0a3.6 3.6 0 1 0 -7.2 0z", "", "", 0) },
        { "Melody", make ("", "M6.6 36a6.4 5.4 0 1 0 12.8 0a6.4 5.4 0 1 0 -12.8 0zM27.6 31a6.4 5.4 0 1 0 12.8 0a6.4 5.4 0 1 0 -12.8 0z", "M18 36V13l21-5v23", "", 0) },
        { "Guitar", make ("M12.5 36a11.5 11.5 0 1 0 23 0a11.5 11.5 0 1 0 -23 0zM15.5 24a8.5 8.5 0 1 0 17 0a8.5 8.5 0 1 0 -17 0z", "M22 1h4a2 2 0 0 1 2 2v5h-1.8v22h-4.4V8H20V3a2 2 0 0 1 2-2zM19.7 37.5h8.6a1.7 1.7 0 0 1 1.7 1.7v0a1.7 1.7 0 0 1 -1.7 1.7h-8.6a1.7 1.7 0 0 1 -1.7 -1.7v0a1.7 1.7 0 0 1 1.7 -1.7z", "", "", 0, degreesToRadians (42.0f)) },
        { "Vocal", make ("", "M24 3h0a8 8 0 0 1 8 8v10a8 8 0 0 1 -8 8h0a8 8 0 0 1 -8 -8v-10a8 8 0 0 1 8 -8z", "M8.5 22.5a15.5 15.5 0 0 0 31 0M24 38.5V45M16.5 45h15", "", 0) },
        { "Texture", make ("M23.5 16a9.5 9.5 0 1 0 19 0a9.5 9.5 0 1 0 -19 0z", "M14 40a10 10 0 0 1-1.4-19.9A13 13 0 0 1 37 24.2 8 8 0 0 1 36.500 40z", "", "", 0) },
        { "FX", make ("", "M27.500 5L10 27h11.500L19 43 38 20.500H26z", "", "", 3.5f) },
        { "MIDI", make ("M11 9h26a7 7 0 0 1 7 7v17a7 7 0 0 1 -7 7h-26a7 7 0 0 1 -7 -7v-17a7 7 0 0 1 7 -7z", "M12 9h7v17a2 2 0 0 1-2 2h-3a2 2 0 0 1-2-2zM29 9h7v17a2 2 0 0 1-2 2h-3a2 2 0 0 1-2-2z", "", "", 0) },
        { "More", make ("M12 7h5a5 5 0 0 1 5 5v5a5 5 0 0 1 -5 5h-5a5 5 0 0 1 -5 -5v-5a5 5 0 0 1 5 -5zM31 26h5a5 5 0 0 1 5 5v5a5 5 0 0 1 -5 5h-5a5 5 0 0 1 -5 -5v-5a5 5 0 0 1 5 -5z", "M31 7h5a5 5 0 0 1 5 5v5a5 5 0 0 1 -5 5h-5a5 5 0 0 1 -5 -5v-5a5 5 0 0 1 5 -5zM12 26h5a5 5 0 0 1 5 5v5a5 5 0 0 1 -5 5h-5a5 5 0 0 1 -5 -5v-5a5 5 0 0 1 5 -5z", "", "", 0) } };
    const auto i = pics.find (id); if (i == pics.end()) return; const auto t = AffineTransform::scale (r.getWidth() / 48.0f).translated (r.getPosition());
    g.setColour (c.withMultipliedAlpha (0.42f)); for (auto& p : i->second.soft) g.fillPath (p, t); g.setColour (c); for (auto& p : i->second.full) g.fillPath (p, t);
}

void logo (Graphics& g, Rectangle<float> r)
{
    const auto t = AffineTransform::scale (r.getHeight() / 32.0f).translated (r.getPosition()); auto f = [&] (std::initializer_list<Point<float>> p, uint32 c) { Path x; bool first = true; for (auto q : p) { if (first) x.startNewSubPath (q); else x.lineTo (q); first = false; } x.closeSubPath(); g.setColour (Colour (c)); g.fillPath (x, t); };
    f ({ { 15, 0 }, { 0, 16 }, { 15, 16 } }, 0xffbeb8aa); f ({ { 15, 0 }, { 30, 16 }, { 15, 16 } }, 0xfff3ead8); f ({ { 0, 16 }, { 15, 32 }, { 15, 16 } }, 0xff464440); f ({ { 30, 16 }, { 15, 32 }, { 15, 16 } }, 0xff78746c);
}

// a soft shadow, drawn small and stretched, so it costs nothing
Image shadow (int w, int h)
{
    Image i (Image::ARGB, (w + 160) / 4, (h + 160) / 4, true, SoftwareImageType()); { Graphics g (i); g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (20.0f, 20.0f, (float) w / 4, (float) h / 4, 7.0f); }
    ImageConvolutionKernel k (15); k.createGaussianBlur (5.0f); k.applyToImage (i, i.createCopy(), i.getBounds()); return i;
}

Theme::Theme()
{
    setColour (TextEditor::textColourId, text); setColour (TextEditor::highlightColourId, Colour (0xff5a5d61)); setColour (TextEditor::highlightedTextColourId, white); setColour (CaretComponent::caretColourId, cream); setColour (TextEditor::backgroundColourId, Colours::transparentBlack); setColour (PopupMenu::backgroundColourId, field); setDefaultSansSerifTypeface (font (15, 500).getTypefacePtr());
}
void Theme::drawPopupMenuBackgroundWithOptions (Graphics& g, int w, int h, const PopupMenu::Options&) { const Rectangle<float> r (0, 0, (float) w, (float) h); g.fillAll (card); pill (g, r, Colour (0xff33373b), 0.0f); ring (g, r, Colour (0xff464a50), 0.5f, 1.0f); }
void Theme::getIdealPopupMenuItemSizeWithOptions (const String& s, bool sep, int, int& w, int& h, const PopupMenu::Options&) { if (sep) { w = 60; h = 9; return; } w = roundToInt (look::width (font (15, 600), s)) + 64; h = 36; }
void Theme::drawPopupMenuItemWithOptions (Graphics& g, const Rectangle<int>& a, bool hot, const PopupMenu::Item& i, const PopupMenu::Options&)
{
    if (i.isSeparator) { g.setColour (Colour (0xff464a50)); g.fillRect (a.toFloat().withSizeKeepingCentre ((float) a.getWidth() - 28, 1)); return; }
    const auto r = a.toFloat().reduced (8, 1); if (i.isTicked) pill (g, r, cream, 12); else if (hot && i.isEnabled) pill (g, r, Colour (0xff474b51), 12); words (g, i.text, r.withTrimmedLeft (14).withTrimmedRight (8), font (15, 600), i.isTicked ? ink : i.isEnabled ? text : dim);
}
void Theme::drawPopupMenuSectionHeaderWithOptions (Graphics& g, const Rectangle<int>& a, const String& s, const PopupMenu::Options&) { words (g, s, a.toFloat().withTrimmedLeft (22), font (13, 600), dim); }
}
