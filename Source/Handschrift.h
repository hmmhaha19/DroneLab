#pragma once

// "Handschrift" - reusable visual signature for plugin UIs:
// dark fae / elven / demonic grimoire look (same family as the Serratus occult layout).
// Header-only. Needs juce_gui_basics. Copy this file into any new project.
//
//   hs::skin(0..2)     three variants: Fee (violet/teal), Elfe (moon silver/forest), Daemon (blood/ember)
//   hs::GrimoireLook   LookAndFeel: ornamental rotary knobs (bipolar aware), rune toggles, themed combos
//   hs::drawBackground / drawFrame / drawMotif / drawFiligree / drawSigilRing / drawLed

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <cstdint>

namespace hs
{
    //==========================================================================
    struct Skin
    {
        const char* name;                 // UTF-8
        juce::Colour bgTop, bgBottom, panel, metal, accent, accent2, glow, text, dim;
        int motif;                        // 0 = fae wings, 1 = elven crown, 2 = demon horns
    };

    inline const Skin& skin(int index)
    {
        static const Skin skins[3] =
        {
            // Fee: violet night, teal glow
            { "Fee",
              juce::Colour(0xff150b24), juce::Colour(0xff07040d), juce::Colour(0xff241638), juce::Colour(0xff3d2a5c),
              juce::Colour(0xffb36bff), juce::Colour(0xff5ff2c8), juce::Colour(0xff7a3fd1),
              juce::Colour(0xffe9def7), juce::Colour(0xff8a77ad), 0 },

            // Elfe: moonlit forest, silver and leaf green
            { "Elfe",
              juce::Colour(0xff0b1713), juce::Colour(0xff050b09), juce::Colour(0xff14281f), juce::Colour(0xff26443a),
              juce::Colour(0xffc9d8e8), juce::Colour(0xff7fd6a0), juce::Colour(0xff2f8f6a),
              juce::Colour(0xffe3eee8), juce::Colour(0xff6f8a80), 1 },

            // Daemon: charcoal, blood red, ember orange
            { "D\xc3\xa4mon",
              juce::Colour(0xff1a0707), juce::Colour(0xff0a0303), juce::Colour(0xff2b100e), juce::Colour(0xff4a1a17),
              juce::Colour(0xffe0372b), juce::Colour(0xffffa23a), juce::Colour(0xff9c1d14),
              juce::Colour(0xfff0d9d2), juce::Colour(0xff8a5e57), 2 }
        };

        return skins[juce::jlimit(0, 2, index)];
    }

    inline juce::Font serif(float h, bool bold = false)
    {
        return juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(), h,
                                            bold ? juce::Font::bold : juce::Font::plain));
    }

    //==========================================================================
    // ornaments
    inline void leaf(juce::Path& p, juce::Point<float> c, float len, float wid, float angle)
    {
        juce::Path l;
        l.startNewSubPath(0.0f, -len * 0.5f);
        l.quadraticTo(wid, 0.0f, 0.0f, len * 0.5f);
        l.quadraticTo(-wid, 0.0f, 0.0f, -len * 0.5f);
        l.closeSubPath();
        p.addPath(l, juce::AffineTransform::rotation(angle).translated(c.x, c.y));
    }

    inline juce::Path diamond(juce::Point<float> c, float rx, float ry)
    {
        juce::Path d;
        d.startNewSubPath(c.x, c.y - ry);
        d.lineTo(c.x + rx, c.y);
        d.lineTo(c.x, c.y + ry);
        d.lineTo(c.x - rx, c.y);
        d.closeSubPath();
        return d;
    }

    // mirrored curls with a diamond in the middle - sits above LEDs and headings
    inline void drawFiligree(juce::Graphics& g, juce::Point<float> c, float w, juce::Colour col, float thick = 1.2f)
    {
        juce::Path p;
        for (int side = -1; side <= 1; side += 2)
        {
            const float s = (float) side;
            p.startNewSubPath(c.x + s * 5.0f, c.y);
            p.cubicTo(c.x + s * w * 0.25f, c.y - w * 0.22f, c.x + s * w * 0.5f, c.y - w * 0.22f, c.x + s * w * 0.5f, c.y);
            p.cubicTo(c.x + s * w * 0.5f, c.y + w * 0.12f, c.x + s * w * 0.38f, c.y + w * 0.12f, c.x + s * w * 0.38f, c.y + w * 0.04f);
        }

        g.setColour(col);
        g.strokePath(p, juce::PathStrokeType(thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillPath(diamond(c, 3.5f, 4.5f));
    }

    // ring with rune-like strokes
    inline void drawSigilRing(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, uint32_t seed = 7)
    {
        g.setColour(col);
        g.drawEllipse(c.x - r, c.y - r, 2.0f * r, 2.0f * r, 1.2f);
        g.drawEllipse(c.x - r * 0.78f, c.y - r * 0.78f, 1.56f * r, 1.56f * r, 0.8f);

        for (int i = 0; i < 12; ++i)
        {
            const uint32_t h = (seed + (uint32_t) i) * 2654435761u;
            const float a = (float) i * 6.2831853f / 12.0f;
            const float a2 = a + ((float) ((h >> 8) % 3) - 1.0f) * 0.08f;
            const juce::Point<float> p1(c.x + std::sin(a) * r * 0.80f,  c.y - std::cos(a) * r * 0.80f);
            const juce::Point<float> p2(c.x + std::sin(a2) * r * 0.97f, c.y - std::cos(a2) * r * 0.97f);
            g.drawLine(p1.x, p1.y, p2.x, p2.y, 1.0f);

            if (((h >> 16) & 3u) == 0u)
                g.fillEllipse(c.x + std::sin(a) * r * 0.66f - 1.5f, c.y - std::cos(a) * r * 0.66f - 1.5f, 3.0f, 3.0f);
        }
    }

    inline void drawLed(juce::Graphics& g, juce::Point<float> c, float r, bool on, const Skin& sk)
    {
        if (on)
        {
            g.setColour(sk.glow.withAlpha(0.35f));
            g.fillEllipse(c.x - r * 2.0f, c.y - r * 2.0f, r * 4.0f, r * 4.0f);
            g.setColour(sk.accent);
        }
        else
            g.setColour(sk.metal.darker(0.3f));

        g.fillEllipse(c.x - r, c.y - r, 2.0f * r, 2.0f * r);
        g.setColour(sk.accent.withAlpha(on ? 0.9f : 0.35f));
        g.drawEllipse(c.x - r - 2.0f, c.y - r - 2.0f, 2.0f * r + 4.0f, 2.0f * r + 4.0f, 1.0f);
    }

    //==========================================================================
    inline void drawBackground(juce::Graphics& g, juce::Rectangle<float> b, const Skin& sk)
    {
        g.setGradientFill(juce::ColourGradient(sk.bgTop, 0.0f, b.getY(), sk.bgBottom, 0.0f, b.getBottom(), false));
        g.fillRect(b);

        g.setGradientFill(juce::ColourGradient(sk.glow.withAlpha(0.22f), b.getCentreX(), b.getY() + 40.0f,
                                               juce::Colours::transparentBlack, b.getCentreX(), b.getY() + 420.0f, true));
        g.fillRect(b);

        // motes / dust
        g.setColour(sk.accent.withAlpha(0.10f));
        for (uint32_t i = 0; i < 70; ++i)
        {
            const uint32_t h1 = (i + 1u) * 2654435761u, h2 = (i + 17u) * 2246822519u;
            const float x = b.getX() + (float) (h1 >> 8) / 16777216.0f * b.getWidth();
            const float y = b.getY() + (float) (h2 >> 8) / 16777216.0f * b.getHeight();
            const float s = 1.0f + (float) (h1 & 3u) * 0.6f;
            g.fillEllipse(x, y, s, s);
        }
    }

    inline void drawFrame(juce::Graphics& g, juce::Rectangle<float> b, const Skin& sk)
    {
        g.setColour(sk.metal);
        g.drawRect(b, 2.0f);
        g.setColour(sk.accent.withAlpha(0.35f));
        g.drawRect(b.reduced(5.0f), 1.0f);

        const float cs[2] = { b.getX() + 5.0f, b.getRight() - 5.0f };
        const float cy[2] = { b.getY() + 5.0f, b.getBottom() - 5.0f };
        g.setColour(sk.accent);
        for (float x : cs)
            for (float y : cy)
                g.fillPath(diamond({ x, y }, 5.0f, 5.0f));
    }

    // header silhouette: fae wings / elven crown / demon horns
    inline void drawMotif(juce::Graphics& g, juce::Rectangle<float> a, const Skin& sk)
    {
        const float cx = a.getCentreX(), cy = a.getCentreY();
        const float sc = a.getWidth() / 700.0f;

        auto fillStroke = [&](const juce::Path& p, juce::Colour fill, juce::Colour line)
        {
            g.setColour(fill);   g.fillPath(p);
            g.setColour(line);   g.strokePath(p, juce::PathStrokeType(1.2f));
        };

        if (sk.motif == 0) // wings
        {
            for (int side = -1; side <= 1; side += 2)
            {
                const float s = (float) side * sc;

                juce::Path up;
                up.startNewSubPath(cx + s * 30.0f, cy + 4.0f);
                up.cubicTo(cx + s * 110.0f, cy - 50.0f, cx + s * 230.0f, cy - 46.0f, cx + s * 300.0f, cy - 14.0f);
                up.cubicTo(cx + s * 220.0f, cy + 4.0f, cx + s * 120.0f, cy + 10.0f, cx + s * 30.0f, cy + 4.0f);
                up.closeSubPath();
                fillStroke(up, sk.accent2.withAlpha(0.10f), sk.accent.withAlpha(0.45f));

                juce::Path low;
                low.startNewSubPath(cx + s * 30.0f, cy + 8.0f);
                low.cubicTo(cx + s * 100.0f, cy + 44.0f, cx + s * 170.0f, cy + 50.0f, cx + s * 210.0f, cy + 30.0f);
                low.cubicTo(cx + s * 150.0f, cy + 14.0f, cx + s * 90.0f, cy + 12.0f, cx + s * 30.0f, cy + 8.0f);
                low.closeSubPath();
                fillStroke(low, sk.accent2.withAlpha(0.08f), sk.accent.withAlpha(0.35f));

                g.setColour(sk.accent.withAlpha(0.25f));
                for (int i = 0; i < 5; ++i)
                    g.drawLine(cx + s * 30.0f, cy + 4.0f, cx + s * (110.0f + (float) i * 45.0f), cy - 32.0f + (float) i * 7.0f, 0.8f);
            }
        }
        else if (sk.motif == 1) // crown of leaves
        {
            const float R = 250.0f * sc, ccy = cy + 232.0f;
            juce::Path arc;
            arc.addCentredArc(cx, ccy, R, R, 0.0f, -0.95f, 0.95f, true);
            g.setColour(sk.accent.withAlpha(0.7f));
            g.strokePath(arc, juce::PathStrokeType(1.6f));

            juce::Path leaves;
            for (int i = -4; i <= 4; ++i)
            {
                if (i == 0) continue;
                const float t = (float) i * 0.2f;
                const juce::Point<float> pt(cx + R * std::sin(t), ccy - R * std::cos(t));
                leaf(leaves, { pt.x + std::sin(t) * 11.0f, pt.y - std::cos(t) * 11.0f }, 24.0f, 6.0f, t);
            }
            fillStroke(leaves, sk.accent2.withAlpha(0.30f), sk.accent2.withAlpha(0.8f));

            const juce::Point<float> top(cx, ccy - R);
            g.setColour(sk.accent);
            g.fillPath(diamond({ top.x, top.y - 2.0f }, 6.0f, 9.0f));
            g.setColour(sk.accent2.withAlpha(0.8f));
            g.fillPath(diamond({ top.x, top.y - 2.0f }, 2.5f, 4.0f));
        }
        else // horns
        {
            for (int side = -1; side <= 1; side += 2)
            {
                const float s = (float) side * sc;

                juce::Path h;
                h.startNewSubPath(cx + s * 60.0f, cy + 14.0f);
                h.cubicTo(cx + s * 120.0f, cy + 10.0f, cx + s * 200.0f, cy - 10.0f, cx + s * 250.0f, cy - 50.0f);
                h.cubicTo(cx + s * 190.0f, cy - 4.0f, cx + s * 120.0f, cy + 30.0f, cx + s * 60.0f, cy + 26.0f);
                h.closeSubPath();
                fillStroke(h, sk.accent.withAlpha(0.18f), sk.accent.withAlpha(0.65f));

                juce::Path h2;
                h2.startNewSubPath(cx + s * 90.0f, cy + 26.0f);
                h2.cubicTo(cx + s * 140.0f, cy + 36.0f, cx + s * 190.0f, cy + 30.0f, cx + s * 220.0f, cy + 8.0f);
                h2.cubicTo(cx + s * 180.0f, cy + 40.0f, cx + s * 130.0f, cy + 50.0f, cx + s * 90.0f, cy + 36.0f);
                h2.closeSubPath();
                fillStroke(h2, sk.accent2.withAlpha(0.12f), sk.accent2.withAlpha(0.5f));
            }
        }
    }

    //==========================================================================
    class GrimoireLook : public juce::LookAndFeel_V4
    {
    public:
        void setSkin(const Skin* s)
        {
            sk = s;
            setColour(juce::Slider::textBoxTextColourId, sk->text);
            setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            setColour(juce::Label::textColourId, sk->text);
            setColour(juce::ComboBox::backgroundColourId, sk->panel);
            setColour(juce::ComboBox::textColourId, sk->text);
            setColour(juce::ComboBox::outlineColourId, sk->metal);
            setColour(juce::ComboBox::arrowColourId, sk->accent);
            setColour(juce::PopupMenu::backgroundColourId, sk->bgBottom);
            setColour(juce::PopupMenu::textColourId, sk->text);
            setColour(juce::PopupMenu::highlightedBackgroundColourId, sk->metal);
            setColour(juce::PopupMenu::highlightedTextColourId, sk->text);
            setColour(juce::TextButton::buttonColourId, sk->panel);
            setColour(juce::TextButton::textColourOffId, sk->text);
            setColour(juce::TextButton::textColourOnId, sk->text);
        }

        juce::Font getLabelFont(juce::Label&) override { return serif(13.0f); }
        juce::Font getComboBoxFont(juce::ComboBox&) override { return serif(14.0f); }
        juce::Font getTextButtonFont(juce::TextButton&, int) override { return serif(14.0f, true); }

        void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                              float a0, float a1, juce::Slider& s) override
        {
            if (sk == nullptr) return;

            const auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(4.0f);
            const float r = std::min(b.getWidth(), b.getHeight()) * 0.5f;
            const auto c = b.getCentre();
            const bool bipolar = (bool) s.getProperties()["bipolar"];

            // rune ticks
            g.setColour(sk->metal.brighter(0.2f));
            const int ticks = 21;
            for (int i = 0; i < ticks; ++i)
            {
                const float a = a0 + (a1 - a0) * (float) i / (float) (ticks - 1);
                const float rr = (i % 5 == 0) ? 0.80f : 0.86f;
                g.drawLine(c.x + std::sin(a) * r * 0.95f, c.y - std::cos(a) * r * 0.95f,
                           c.x + std::sin(a) * r * rr,    c.y - std::cos(a) * r * rr, (i % 5 == 0) ? 1.6f : 1.0f);
            }

            // body
            const float rb = r * 0.66f;
            g.setGradientFill(juce::ColourGradient(sk->panel.brighter(0.35f), c.x - rb * 0.4f, c.y - rb * 0.5f,
                                                   sk->bgBottom, c.x + rb, c.y + rb, true));
            g.fillEllipse(c.x - rb, c.y - rb, 2.0f * rb, 2.0f * rb);
            g.setColour(sk->metal.brighter(0.5f));
            g.drawEllipse(c.x - rb, c.y - rb, 2.0f * rb, 2.0f * rb, 1.5f);
            g.setColour(sk->accent.withAlpha(0.25f));
            g.drawEllipse(c.x - rb * 0.62f, c.y - rb * 0.62f, rb * 1.24f, rb * 1.24f, 0.8f);

            // value arc
            const float ang = a0 + pos * (a1 - a0);
            const float from = bipolar ? a0 + 0.5f * (a1 - a0) : a0;
            const float ra = r * 0.76f;
            juce::Path arc;
            arc.addCentredArc(c.x, c.y, ra, ra, 0.0f, std::min(from, ang), std::max(from, ang), true);
            g.setColour(sk->glow.withAlpha(0.40f));
            g.strokePath(arc, juce::PathStrokeType(6.0f));
            g.setColour(sk->accent);
            g.strokePath(arc, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // pointer
            g.setColour(sk->accent2);
            g.drawLine(c.x + std::sin(ang) * rb * 0.25f, c.y - std::cos(ang) * rb * 0.25f,
                       c.x + std::sin(ang) * rb * 0.92f, c.y - std::cos(ang) * rb * 0.92f, 2.6f);

            if (bipolar)
                g.fillPath(diamond({ c.x, c.y - r * 0.97f }, 2.5f, 3.5f));
        }

        void drawToggleButton(juce::Graphics& g, juce::ToggleButton& bt, bool, bool) override
        {
            if (sk == nullptr) return;

            const auto r = bt.getLocalBounds().toFloat();
            const juce::Point<float> c(r.getX() + 14.0f, r.getCentreY());
            const auto d = diamond(c, 8.0f, 10.0f);

            if (bt.getToggleState())
            {
                g.setColour(sk->glow.withAlpha(0.5f));
                g.fillPath(d, juce::AffineTransform::scale(1.6f, 1.6f, c.x, c.y));
                g.setColour(sk->accent);
                g.fillPath(d);
            }
            else
            {
                g.setColour(sk->metal);
                g.fillPath(d);
            }

            g.setColour(sk->accent.withAlpha(0.8f));
            g.strokePath(d, juce::PathStrokeType(1.2f));

            g.setColour(sk->text);
            g.setFont(serif(14.0f, true));
            g.drawText(bt.getButtonText(), r.withTrimmedLeft(32.0f), juce::Justification::centredLeft);
        }

    private:
        const Skin* sk = nullptr;
    };
}
