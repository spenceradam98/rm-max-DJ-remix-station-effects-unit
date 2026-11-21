#include "Themes.h"

using namespace juce;

const std::vector<Theme>& allThemes()
{
    static const std::vector<Theme> t = [] {
        std::vector<Theme> v;
        auto add = [&] (const char* name, uint32 bg, uint32 panel, uint32 panel2, uint32 edge, uint32 text, uint32 dim, uint32 accent,
                        uint32 knob, uint32 cap, uint32 display, uint32 dispText, Theme::Finish f, Theme::KnobStyle k, bool ring)
        {
            Theme th;
            th.name = name;
            th.bg = Colour (bg); th.panel = Colour (panel); th.panel2 = Colour (panel2); th.edge = Colour (edge);
            th.text = Colour (text); th.dim = Colour (dim); th.accent = Colour (accent);
            th.knob = Colour (knob); th.knobCap = Colour (cap); th.display = Colour (display); th.displayText = Colour (dispText);
            th.finish = f; th.knobStyle = k; th.lightRing = ring;
            v.push_back (th);
        };
        //   name              bg          panel       panel2      edge        text        dim         accent      knob        cap         display     dispText
        add ("Black Panel",    0xff050608, 0xff15171b, 0xff0c0d10, 0xff2c3038, 0xffe8ecf2, 0xff7d8594, 0xff2f9bff, 0xff22252b, 0xff3a3f48, 0xff02060c, 0xff58c8ff, Theme::Gloss, Theme::CapRing, true);
        add ("White Panel",    0xffd9dce0, 0xfff4f5f7, 0xffe6e8eb, 0xffb7bcc4, 0xff1d2128, 0xff6a717c, 0xff1e7be0, 0xffdfe2e6, 0xfff9fafb, 0xff0d1116, 0xff6fd3ff, Theme::Gloss, Theme::Skirted, true);
        add ("Platinum",       0xff2a2b2e, 0xffb9bcc1, 0xff9fa3a9, 0xff6c7077, 0xff15171a, 0xff4b5058, 0xffd9a42a, 0xff8e9298, 0xffd5d8dc, 0xff121008, 0xffffc44a, Theme::Brushed, Theme::Skirted, true);
        add ("Neon Club",      0xff07040e, 0xff0e0919, 0xff0a0612, 0xff3b1f66, 0xfff3e9ff, 0xff8f7bb3, 0xffff2fb4, 0xff140d24, 0xff241640, 0xff05020a, 0xff2ff3ff, Theme::Neon, Theme::LedRing, true);
        add ("Booth Daylight", 0xffefe7d6, 0xfffffaf0, 0xfff3ead8, 0xff2a2620, 0xff16130f, 0xff5c5448, 0xffe0461b, 0xff2a2620, 0xff2a2620, 0xff16130f, 0xffb6f25a, Theme::Flat, Theme::FlatDot, false);
        return v;
    }();
    return t;
}

const Theme& themeByName (const String& name)
{
    for (auto& t : allThemes()) if (t.name == name) return t;
    return allThemes().front();
}

Colour sceneColour (int i)
{
    static const uint32 c[11] = { 0xff808080,
        0xff35c7ff, 0xff3a86ff, 0xffe8e8e8, 0xffb46bff, 0xff2fe0a6,     // build-up row
        0xffff8a2a, 0xffff4d4d, 0xffffd23a, 0xffff5fb0, 0xff6de05a };   // break-down row
    return Colour (c[jlimit (0, 10, i)]);
}

Colour sectionColour (int s)
{
    static const uint32 c[5] = { 0xff2f9bff, 0xff2fe0a6, 0xffff8a2a, 0xffff4d4d, 0xffffd23a };
    return Colour (c[jlimit (0, 4, s)]);
}

StationLookAndFeel::StationLookAndFeel() { setTheme (allThemes().front()); }

void StationLookAndFeel::setTheme (const Theme& t)
{
    th = &t;
    setColour (ComboBox::backgroundColourId, t.panel2);
    setColour (ComboBox::textColourId, t.text);
    setColour (ComboBox::outlineColourId, t.edge);
    setColour (ComboBox::arrowColourId, t.dim);
    setColour (PopupMenu::backgroundColourId, t.panel2);
    setColour (PopupMenu::textColourId, t.text);
    setColour (PopupMenu::headerTextColourId, t.accent);
    setColour (PopupMenu::highlightedBackgroundColourId, t.accent.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, t.text);
    setColour (TextButton::textColourOffId, t.text);
    setColour (TextButton::textColourOnId, t.text);
    setColour (TextButton::buttonColourId, t.panel2);
    setColour (Label::textColourId, t.text);
    setColour (TooltipWindow::backgroundColourId, t.panel2);
    setColour (TooltipWindow::textColourId, t.text);
    setColour (BubbleComponent::backgroundColourId, t.panel2);
    setColour (BubbleComponent::outlineColourId, t.edge);
    setColour (Slider::textBoxTextColourId, t.text);
    setColour (AlertWindow::backgroundColourId, t.panel2);
    setColour (AlertWindow::textColourId, t.text);
}

Font StationLookAndFeel::getComboBoxFont (ComboBox&) { return Font (FontOptions (13.0f)); }
Font StationLookAndFeel::getPopupMenuFont() { return Font (FontOptions (14.0f)); }
Font StationLookAndFeel::getTextButtonFont (TextButton& b, int h)
{
    const float sz = b.getProperties().contains ("fontSize") ? (float) b.getProperties()["fontSize"] : jmin (13.0f, h * 0.42f);
    return Font (FontOptions (sz, Font::bold));
}

void StationLookAndFeel::drawSection (Graphics& g, Rectangle<float> r, const String& title, Colour tint)
{
    const auto& t = *th;
    const float rad = t.finish == Theme::Flat ? 4.0f : 10.0f;
    switch (t.finish)
    {
        case Theme::Gloss:
        {
            ColourGradient grad (t.panel.brighter (0.08f), r.getX(), r.getY(), t.panel2, r.getX(), r.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, rad);
            // glossy highlight across the top third
            ColourGradient hi (Colours::white.withAlpha (0.07f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.35f, false);
            g.setGradientFill (hi);
            g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.35f), rad);
            g.setColour (t.edge);
            g.drawRoundedRectangle (r, rad, 1.2f);
            break;
        }
        case Theme::Brushed:
        {
            g.setColour (t.panel);
            g.fillRoundedRectangle (r, rad);
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (r.toNearestInt());
            Random rnd (11);
            for (float y = r.getY(); y < r.getBottom(); y += 1.5f)
            {
                g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.035f + 0.04f * rnd.nextFloat()));
                g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
            }
            g.setColour (t.edge);
            g.drawRoundedRectangle (r, rad, 1.5f);
            g.setColour (Colours::white.withAlpha (0.4f));
            g.drawLine (r.getX() + rad, r.getY() + 1, r.getRight() - rad, r.getY() + 1, 1.0f);
            break;
        }
        case Theme::Flat:
            g.setColour (t.panel);
            g.fillRoundedRectangle (r, rad);
            g.setColour (t.edge);
            g.drawRoundedRectangle (r, rad, 2.0f);
            break;
        case Theme::Neon:
            g.setColour (t.panel);
            g.fillRoundedRectangle (r, rad);
            for (int i = 3; i >= 1; --i)
            {
                g.setColour (tint.withAlpha (0.07f * (float) (4 - i)));
                g.drawRoundedRectangle (r.expanded ((float) i * 1.5f), rad + (float) i, 2.0f);
            }
            g.setColour (tint.withAlpha (0.8f));
            g.drawRoundedRectangle (r, rad, 1.2f);
            break;
    }

    // section title, with a colour tab
    auto tr = r.reduced (12, 8).withHeight (16);
    if (t.finish != Theme::Neon)
    {
        g.setColour (tint);
        g.fillRoundedRectangle (tr.withWidth (4).translated (0, 1).withHeight (14), 1.5f);
    }
    g.setColour (t.finish == Theme::Neon ? tint : t.text);
    g.setFont (Font (FontOptions (13.0f, Font::bold)).withExtraKerningFactor (0.12f));
    g.drawText (title, tr.withTrimmedLeft (10), Justification::centredLeft);
}

void StationLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto& t = *th;
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float d = jmin (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float r = d * 0.5f;
    const float angle = start + pos * (end - start);
    const bool bipolar = s.getProperties()["bipolar"];
    const bool big = s.getProperties()["big"];
    const Colour tint = s.getProperties().contains ("tint") ? Colour ((uint32) (int64) s.getProperties()["tint"]) : t.accent;
    const float from = bipolar ? (start + end) * 0.5f : start;
    const float ringR = r * 0.92f;
    const float thick = big ? r * 0.09f : jmax (2.5f, r * 0.13f);

    // value arc track
    Path track;
    track.addCentredArc (c.x, c.y, ringR, ringR, 0, start, end, true);
    g.setColour (t.edge.withAlpha (0.8f));
    g.strokePath (track, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    if (t.knobStyle == Theme::LedRing)
    {
        // segmented LEDs
        const int n = big ? 31 : 15;
        for (int i = 0; i < n; ++i)
        {
            const float a = start + (end - start) * (float) i / (float) (n - 1);
            const bool lit = bipolar ? ((a >= jmin (from, angle) - 0.01f) && (a <= jmax (from, angle) + 0.01f)) : a <= angle + 0.01f;
            const Point<float> p (c.x + ringR * std::sin (a), c.y - ringR * std::cos (a));
            g.setColour (lit ? tint : t.edge);
            g.fillEllipse (Rectangle<float> (thick * 1.1f, thick * 1.1f).withCentre (p));
            if (lit) { g.setColour (tint.withAlpha (0.25f)); g.fillEllipse (Rectangle<float> (thick * 2.4f, thick * 2.4f).withCentre (p)); }
        }
    }
    else if (std::abs (angle - from) > 0.001f)
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, ringR, ringR, 0, jmin (from, angle), jmax (from, angle), true);
        if (big && t.lightRing)
        {
            g.setColour (tint.withAlpha (0.25f));
            g.strokePath (arc, PathStrokeType (thick * 2.6f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (tint);
        g.strokePath (arc, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // knob body
    const float kr = r * (big ? 0.74f : 0.68f);
    const auto body = Rectangle<float> (kr * 2, kr * 2).withCentre (c);
    switch (t.knobStyle)
    {
        case Theme::CapRing:
        case Theme::LedRing:
        {
            g.setColour (Colours::black.withAlpha (0.45f));
            g.fillEllipse (body.translated (0, kr * 0.08f));
            ColourGradient grad (t.knobCap, c.x, body.getY(), t.knob, c.x, body.getBottom(), false);
            g.setGradientFill (grad);
            g.fillEllipse (body);
            // knurled edge
            g.setColour (Colours::black.withAlpha (0.25f));
            for (int i = 0; i < (big ? 48 : 24); ++i)
            {
                const float a = MathConstants<float>::twoPi * (float) i / (big ? 48.0f : 24.0f);
                g.drawLine (c.x + kr * 0.9f * std::sin (a), c.y - kr * 0.9f * std::cos (a), c.x + kr * std::sin (a), c.y - kr * std::cos (a), 1.0f);
            }
            g.setColour (t.knob.darker (0.3f));
            g.fillEllipse (body.reduced (kr * 0.22f));
            break;
        }
        case Theme::Skirted:
        {
            g.setColour (Colours::black.withAlpha (0.3f));
            g.fillEllipse (body.expanded (kr * 0.06f).translated (0, kr * 0.1f));
            ColourGradient skirt (t.knob.brighter (0.2f), c.x, body.getY(), t.knob.darker (0.35f), c.x, body.getBottom(), false);
            g.setGradientFill (skirt);
            g.fillEllipse (body);
            const auto cap = body.reduced (kr * 0.25f);
            ColourGradient capG (t.knobCap, cap.getX(), cap.getY(), t.knobCap.darker (0.25f), cap.getRight(), cap.getBottom(), false);
            g.setGradientFill (capG);
            g.fillEllipse (cap);
            g.setColour (t.edge);
            g.drawEllipse (cap, 1.0f);
            break;
        }
        case Theme::FlatDot:
            g.setColour (t.knob);
            g.fillEllipse (body);
            break;
    }

    // pointer
    const float p1 = kr * (t.knobStyle == Theme::FlatDot ? 0.35f : 0.25f), p2 = kr * 0.92f;
    const Colour pc = t.knobStyle == Theme::FlatDot ? t.panel : (t.knobStyle == Theme::Skirted ? t.text : Colours::white);
    g.setColour (pc);
    g.drawLine (c.x + p1 * std::sin (angle), c.y - p1 * std::cos (angle), c.x + p2 * std::sin (angle), c.y - p2 * std::cos (angle), big ? 4.0f : 2.5f);
}

void StationLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const auto& t = *th;
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool lit = b.getToggleState() || (bool) b.getProperties()["lit"];
    const bool flash = b.getProperties()["flash"];
    const Colour led = b.getProperties().contains ("led") ? Colour ((uint32) (int64) b.getProperties()["led"]) : t.accent;
    const bool pad = b.getProperties()["pad"];
    const float rad = t.finish == Theme::Flat ? 3.0f : (pad ? 8.0f : 5.0f);

    switch (t.finish)
    {
        case Theme::Neon:
            g.setColour (lit ? led.withAlpha (flash ? 0.15f : 0.3f) : t.panel2);
            g.fillRoundedRectangle (r, rad);
            g.setColour (lit ? led : t.edge.brighter (highlighted ? 0.5f : 0.0f));
            g.drawRoundedRectangle (r, rad, lit ? 2.0f : 1.2f);
            if (lit && ! flash) { g.setColour (led.withAlpha (0.2f)); g.drawRoundedRectangle (r.expanded (2.0f), rad + 2, 3.0f); }
            break;
        case Theme::Flat:
            g.setColour (lit ? led : t.panel2);
            g.fillRoundedRectangle (r, rad);
            g.setColour (t.edge);
            g.drawRoundedRectangle (r, rad, 1.6f);
            break;
        case Theme::Gloss:
        case Theme::Brushed:
        {
            // rubber key with a light behind it
            const Colour baseC = t.finish == Theme::Brushed ? t.panel2.darker (0.4f) : t.knob;
            ColourGradient grad (baseC.brighter (0.15f), r.getX(), r.getY(), baseC.darker (0.25f), r.getX(), r.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, rad);
            if (lit)
            {
                const float a = flash ? 0.35f : 0.85f;
                ColourGradient glow (led.withAlpha (a), r.getCentreX(), r.getCentreY(), led.withAlpha (a * 0.35f), r.getX(), r.getY(), true);
                g.setGradientFill (glow);
                g.fillRoundedRectangle (r.reduced (2.0f), rad - 1);
            }
            g.setColour (lit ? led.brighter (0.3f) : t.edge.brighter (highlighted ? 0.3f : 0.0f));
            g.drawRoundedRectangle (r, rad, 1.2f);
            break;
        }
    }
    if (down) { g.setColour (Colours::black.withAlpha (0.18f)); g.fillRoundedRectangle (r, rad); }
}

void StationLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const auto& t = *th;
    const bool lit = b.getToggleState() || (bool) b.getProperties()["lit"];
    Colour c = t.text;
    if (lit && t.finish == Theme::Flat) c = Colours::black;
    else if (lit && t.finish != Theme::Neon) c = Colours::white;
    else if (lit) c = Colour ((uint32) (int64) b.getProperties().getWithDefault ("led", (int64) t.accent.getARGB()));
    if (t.finish == Theme::Brushed && ! lit) c = Colours::white.withAlpha (0.92f);   // dark keys on a metal panel
    g.setColour (c);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 2), Justification::centred, 2, 0.8f);
}

void StationLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto& t = *th;
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (t.edge);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    Path arrow;
    const float ax = (float) w - 14, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (t.dim);
    g.fillPath (arrow);
}
