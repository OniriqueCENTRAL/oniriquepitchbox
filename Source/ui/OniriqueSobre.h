#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../License/OniriqueTheme.h"
#include "../../License/LicenseTheme.h"

//==============================================================================
//  La charte sobre : fond sombre neutre, textes en casse normale, et la couleur de l'interface en rappel (barre du
//  haut, boutons actifs, graduations des potards, données des écrans). Le même fichier dans MODBOX, ECHOBOX,
//  DOUBLEBOX, PITCHBOX, METERBOX et RESOBOX.
//
//  Toutes les mesures sont en unités de la maquette (la fenêtre à 100 %) ; Sheet les met à l'échelle.
//==============================================================================
namespace onirique::sobre
{

using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
using juce::Point;
using juce::String;
using juce::Justification;

inline const Colour ink { 0xfff3eeee }, dim { 0xffa89fa1 }, low { 0xff7a7175 }, well { 0xff151316 }, frame { 0xff353034 },
                    grid { 0xff232023 }, axis { 0xff3b363a }, rule { 0xff2b272a }, ground { 0xff0c0b0d }, idle { 0xff484246 };

// ce qui prend la couleur de l'interface
inline Colour accent()     { return onirique::look::ember; }
inline Colour lit()        { return onirique::look::tint (0xff8a0f20); }   // un bouton actif
inline Colour data()       { return onirique::look::tint (0xffff9aa5); }   // le trait d'une donnée
inline Colour dataMid()    { return onirique::look::tint (0xffb32c3e); }   // le corps d'une donnée
inline Colour dataDeep()   { return onirique::look::tint (0xff5a0a14); }   // l'aplat sombre derrière

// ---- polices : Hanken Grotesk, JetBrains Mono, Unbounded ; `px` : la taille du corps
inline juce::Font sized (const juce::Typeface::Ptr& face, float px, float tracking)
{
    return juce::Font (juce::FontOptions (face).withPointHeight (px)).withExtraKerningFactor (tracking);
}
inline juce::Font text (float px, float tracking = 0.0f)   { onirique::license::theme::Fonts f; return sized (f->body, px, tracking); }
inline juce::Font mono (float px, float tracking = 0.0f)   { onirique::license::theme::Fonts f; return sized (f->mono, px, tracking); }
inline juce::Font title (float px, float tracking = 0.0f)  { onirique::license::theme::Fonts f; return sized (f->display, px, tracking); }

/** « OFF » devient « Off » : une valeur écrite en capitales, remise en casse normale. */
inline String sentence (const String& written)
{
    // « -0.0 dB » se lit « 0.0 dB »
    const auto s = written.startsWithChar ('-') && ! written.containsAnyOf ("123456789") ? written.substring (1) : written;

    if (s.length() < 2 || s != s.toUpperCase() || ! juce::CharacterFunctions::isLetter (s[0]) || ! juce::CharacterFunctions::isLetter (s[1]))
        return s;

    return s.substring (0, 1) + s.substring (1).toLowerCase();
}

/** Un texte posé sur sa ligne de base, comme sur la maquette : ancré à gauche, au milieu ou à droite de x. */
inline void write (Graphics& g, const String& s, float x, float baseline, const juce::Font& font, Colour colour,
                   Justification anchor = Justification::horizontallyCentred)
{
    const auto w = juce::GlyphArrangement::getStringWidth (font, s);
    const auto left = anchor.testFlags (Justification::left) ? x : anchor.testFlags (Justification::right) ? x - w : x - w * 0.5f;
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (font, s, left, baseline);
    g.setColour (colour);
    glyphs.draw (g);
}

inline void hline (Graphics& g, float x1, float x2, float y, Colour c = rule)   { g.setColour (c); g.fillRect (x1, y - 0.5f, x2 - x1, 1.0f); }
inline void vline (Graphics& g, float x, float y1, float y2, Colour c = rule)   { g.setColour (c); g.fillRect (x - 0.5f, y1, 1.0f, y2 - y1); }

/** Le fond de la fenêtre : presque noir, à peine teinté. */
inline void backdrop (Graphics& g, Rectangle<float> r)
{
    juce::ColourGradient gr (onirique::look::tint (0xff141013), 0.0f, r.getY(), onirique::look::tint (0xff0c0a0c), 0.0f, r.getBottom(), false);
    gr.addColour (0.55, onirique::look::tint (0xff0f0c0e));
    g.setGradientFill (gr);
    g.fillRect (r);
}

/** La barre du haut : la couleur derrière la marque, qui s'éteint vers la droite. */
inline void barGround (Graphics& g, Rectangle<float> r)
{
    juce::ColourGradient gr (onirique::look::tint (0xff3a0a12), r.getX(), 0.0f, onirique::look::tint (0xff170d10), r.getRight(), 0.0f, false);
    gr.addColour (0.32, onirique::look::tint (0xff560c17));
    gr.addColour (0.7, onirique::look::tint (0xff2e0a10));
    g.setGradientFill (gr);
    g.fillRect (r);
    hline (g, r.getX(), r.getRight(), r.getBottom() - 0.5f, Colour (0xff2c272a));
}

/** Le cadre d'un champ ou d'un bouton au repos. */
inline void box (Graphics& g, Rectangle<float> r, bool hover = false, float radius = 8.0f)
{
    g.setColour (well);
    g.fillRoundedRectangle (r, radius);
    g.setColour (hover ? idle.brighter (0.25f) : frame);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

/** Ce qui est actif : un aplat de la couleur et son filet. */
inline void litBox (Graphics& g, Rectangle<float> r, float radius = 8.0f)
{
    g.setColour (lit());
    g.fillRoundedRectangle (r, radius);
    g.setColour (accent());
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

/** Un bouton entier. */
inline void button (Graphics& g, Rectangle<float> r, const String& label, bool on, bool hover, bool enabled = true, float px = 12.0f)
{
    if (on) litBox (g, r); else box (g, r, hover && enabled);
    g.setColour (on ? juce::Colours::white : ! enabled ? low : hover ? ink : dim);
    g.setFont (text (px));
    g.drawText (label, r, Justification::centred, false);
}

/** Le chevron d'un menu. */
inline void chevron (Graphics& g, Point<float> c, Colour colour = dim, bool up = false)
{
    juce::Path p;
    const float k = up ? -1.0f : 1.0f;
    p.startNewSubPath (c.x - 4.0f, c.y - 2.0f * k);
    p.lineTo (c.x, c.y + 2.0f * k);
    p.lineTo (c.x + 4.0f, c.y - 2.0f * k);
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** Le potard, de rayon R, centré en c. Les traits s'allument de `origin` (0 : le début de la course) jusqu'à la
    valeur ; aucun n'est allumé quand le réglage ne fait rien. */
inline void knob (Graphics& g, Point<float> c, float R, float position, float startAngle, float endAngle, Colour colour,
                  float origin, bool hover, int ticks = 25)
{
    using namespace juce;
    const auto pos = jlimit (0.0f, 1.0f, position), from = jlimit (0.0f, 1.0f, origin);
    const auto lo = jmin (pos, from), hi = jmax (pos, from);
    const auto at = [c] (float a, float r) { return Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };
    const auto line = [&g] (Point<float> a, Point<float> b, float w)
    {
        Path p; p.startNewSubPath (a); p.lineTo (b);
        g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
    };

    for (int i = 0; i < ticks; ++i)
    {
        const auto q = (float) i / (float) (ticks - 1), a = startAngle + (endAngle - startAngle) * q;
        const auto on = hi - lo > 0.002f && q >= lo - 1.0e-4f && q <= hi + 1.0e-4f;
        const auto major = i % jmax (1, (ticks - 1) / 4) == 0;
        g.setColour (on ? colour : idle);
        line (at (a, R * 1.2f), at (a, R * (major ? 1.46f : 1.36f)), major ? 2.0f : 1.4f);
    }

    for (int k = 4; k >= 1; --k)
    {
        g.setColour (Colours::black.withAlpha (0.13f));
        g.fillEllipse (Rectangle<float> (2.0f * R, 2.0f * R).withCentre ({ c.x, c.y + R * 0.12f }).expanded (R * 0.04f * (float) k));
    }

    const auto cap = Rectangle<float> (2.0f * R, 2.0f * R).withCentre (c);
    ColourGradient body (Colour (hover ? 0xff575054 : 0xff4a4447), cap.getX() + 0.38f * 2.0f * R, cap.getY() + 0.25f * 2.0f * R,
                         Colour (0xff121012), cap.getX() + 0.38f * 2.0f * R, cap.getY() + 1.15f * 2.0f * R, true);
    body.addColour (0.5, Colour (hover ? 0xff2b2629 : 0xff231f21));
    g.setGradientFill (body);
    g.fillEllipse (cap);
    g.setColour (Colour (0xff4a4347));
    g.drawEllipse (cap.reduced (0.5f), 1.0f);

    const auto top = cap.reduced (R * 0.2f);
    g.setGradientFill (ColourGradient (Colour (0xff2c272a), 0.0f, top.getY(), Colour (0xff181518), 0.0f, top.getBottom(), false));
    g.fillEllipse (top);

    const auto a = startAngle + (endAngle - startAngle) * pos;
    g.setColour (Colours::white);
    line (at (a, R * 0.34f), at (a, R * 0.8f), jmax (2.0f, R * 0.075f));
}

/** Met la maquette à l'échelle de la fenêtre : `w` et `h` sont ses mesures à 100 %. La fenêtre peut être plus large ou
    plus haute que la maquette : width et height donnent alors la place en plus, à répartir. */
struct Sheet
{
    Sheet (juce::Component& e, float w, float h)
        : scale (juce::jmin ((float) e.getWidth() / w, (float) e.getHeight() / h)),
          width ((float) e.getWidth() / scale), height ((float) e.getHeight() / scale), designWidth (w), designHeight (h) {}

    float x (float v) const            { return v * width / designWidth; }      // la largeur en plus, répartie
    float dy() const                   { return height - designHeight; }        // la hauteur en plus
    juce::AffineTransform transform() const { return juce::AffineTransform::scale (scale); }

    void put (juce::Component& c, float left, float top, float w, float h) const
    {
        c.setTransform (transform());
        c.setBounds (juce::roundToInt (left), juce::roundToInt (top), juce::roundToInt (w), juce::roundToInt (h));
    }

    float scale, width, height, designWidth, designHeight;
};

} // namespace onirique::sobre
