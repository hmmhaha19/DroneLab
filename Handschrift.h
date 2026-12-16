#pragma once

// "Handschrift" - wiederverwendbare Optik fuer Plugin-Oberflaechen.
// Grundlage ist das letzte CombMutate-Layout: Knochen, Gold, Bronze und Blutrot auf dunklem Grund,
// Georgia-Schrift, Zierrahmen mit Rauten, duenne Bogen-Regler, LEDs mit Zierring, Pentagramm im Hintergrund.
//
// Das Motiv (bei CombMutate: Mephisto mit Spielkreuz) ist austauschbar:
//   hs::variant(i)         Variante = Farbton fuer Rand/Glimmen/Zeichen plus Nummer des Motivs
//   hs::motifs()           Liste der Motive; eigene mit hs::registerMotif("Name", &meinPainter) anhaengen
//   hs::drawMotif(g, area, variantIndex)
// Der Grundstil (Farben, Rahmen, Regler) bleibt in allen Varianten gleich.
//
// Nur Header. Braucht juce_gui_basics und juce_audio_processors. In jedes neue Projekt kopieren.

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace hs
{
    //==========================================================================
    // Grundfarben (CombMutate)
    namespace col
    {
        inline const juce::Colour bone      { 0xffeee3c8 };   // Schrift, Zeiger
        inline const juce::Colour boneDim   { 0xffc9bda3 };   // zweite Schriftfarbe
        inline const juce::Colour muted     { 0xff8c7a6a };   // Beschriftungen, Hinweise
        inline const juce::Colour gold      { 0xffc9a24a };
        inline const juce::Colour goldMid   { 0xff9a7a46 };
        inline const juce::Colour goldDark  { 0xff8a6a3a };
        inline const juce::Colour bronze    { 0xff6a4f2a };   // Rahmenlinien
        inline const juce::Colour blood     { 0xffb3262e };
        inline const juce::Colour bgTop     { 0xff1c0b0e };
        inline const juce::Colour bgBottom  { 0xff050203 };
        inline const juce::Colour field     { 0xff1c1214 };   // Combo, Button, Schalterbahn
        inline const juce::Colour fieldDeep { 0xff150a0c };   // LED-Sockel
        inline const juce::Colour track     { 0xff35201f };   // Regler-Bahn, Meter-Grund
        inline const juce::Colour body      { 0xff1f1416 };   // Reglerkappe
        inline const juce::Colour popup     { 0xff140b0d };
        inline const juce::Colour popupSel  { 0xff5a1a1f };
        inline const juce::Colour ink       { 0xff101317 };   // Schrift auf hellen Flaechen
    }

    // Gruppenfarben: 0 Gold, 1 Blutrot, 2 Tuerkis, 3 Violett, 4 Gruen, 5 Knochen, 6 Blaugrau, 7 Magenta, 8 Bernstein
    inline const juce::Colour& sec (int i)
    {
        static const juce::Colour c[9] = {
            juce::Colour (0xffc9a24a), juce::Colour (0xffb3262e), juce::Colour (0xff4a9d8f), juce::Colour (0xff8a7bd0),
            juce::Colour (0xff86a84a), juce::Colour (0xffcfc3a6), juce::Colour (0xff8fb4c9), juce::Colour (0xffa8479a),
            juce::Colour (0xffd9772c)
        };
        return c[juce::jlimit (0, 8, i)];
    }

    inline juce::FontOptions serif (float h, int style = juce::Font::plain)
    {
        return juce::FontOptions ("Georgia", h, style);
    }

    //==========================================================================
    // Varianten: gleicher Grundstil, anderer Farbton fuer Zierlinien/Hintergrundzeichen und anderes Motiv
    struct Variant
    {
        const char* name;          // UTF-8
        juce::Colour rim;          // Umriss der Silhouette
        juce::Colour glow;         // Fuellung, Auge, Herz
        juce::Colour sigil;        // Hintergrundzeichen und Rautenschmuck im Titel
        int motif;                 // Index in motifs()
    };

    inline constexpr int numVariants = 4;

    inline const Variant& variant (int index)
    {
        static const Variant v[numVariants] =
        {
            { "Mephisto", juce::Colour (0xff8a1f28), juce::Colour (0xffff3b2f), juce::Colour (0xffb3262e), 0 },
            { "Fee",      juce::Colour (0xff8a7bd0), juce::Colour (0xff4a9d8f), juce::Colour (0xff8a7bd0), 1 },
            { "Elfe",     juce::Colour (0xffcfc3a6), juce::Colour (0xff86a84a), juce::Colour (0xff8fb4c9), 2 },
            { "D\xc3\xa4mon", juce::Colour (0xffe0372b), juce::Colour (0xffd9772c), juce::Colour (0xffe0372b), 3 }
        };
        return v[juce::jlimit (0, numVariants - 1, index)];
    }

    //==========================================================================
    // Zeichenbausteine
    inline void drawDiamond (juce::Graphics& g, float x, float y, float s)
    {
        juce::Path d;
        d.addQuadrilateral (x, y - s, x + s * 0.7f, y, x, y + s, x - s * 0.7f, y);
        g.fillPath (d);
    }

    // Leuchtdiode: dunkler Sockel, bei level > 0 Glut und Hof in der Farbe
    inline void drawLed (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float level)
    {
        g.setColour (col::fieldDeep);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        level = juce::jlimit (0.0f, 1.0f, level);
        if (level > 0.03f)
        {
            g.setColour (colour.withAlpha (0.28f * level));
            g.fillEllipse (c.x - r * 2.0f, c.y - r * 2.0f, r * 4.0f, r * 4.0f);
            g.setColour (colour.withAlpha (0.25f + 0.75f * level));
            g.fillEllipse (c.x - r * 0.85f, c.y - r * 0.85f, r * 1.7f, r * 1.7f);
        }
        g.setColour (col::bronze);
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
    }

    // Zierring um eine LED: gross = Sonnenrad mit acht Strahlen, klein = Ring mit zwei Spitzen
    inline void drawLedOrnament (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float level,
                                 bool big, bool horizontal)
    {
        level = juce::jlimit (0.0f, 1.0f, level);
        const auto metal = col::goldMid;
        const auto lit = colour.withAlpha (0.35f + 0.65f * level);
        const float R = r * (big ? 2.0f : 1.8f);
        g.setColour (metal);
        g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 1.0f);
        if (big)
        {
            g.setColour (metal.withAlpha (0.45f));
            g.drawEllipse (c.x - R * 0.72f, c.y - R * 0.72f, R * 1.44f, R * 1.44f, 0.8f);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i * juce::MathConstants<float>::pi * 0.25f;
                const float len = (i % 2 == 0) ? R * 0.85f : R * 0.5f;
                g.setColour (i % 2 == 0 ? lit : metal);
                g.drawLine (c.x + std::sin (a) * R, c.y - std::cos (a) * R,
                            c.x + std::sin (a) * (R + len), c.y - std::cos (a) * (R + len), i % 2 == 0 ? 1.4f : 1.0f);
            }
        }
        else
        {
            const float dx = horizontal ? 1.0f : 0.0f, dy = horizontal ? 0.0f : 1.0f;
            g.setColour (lit);
            for (const float sgn : { -1.0f, 1.0f })
            {
                juce::Path t;
                const float px = c.x + dx * sgn * (R + 2.6f), py = c.y + dy * sgn * (R + 2.6f);
                t.addQuadrilateral (px - dx * 2.6f * sgn, py - dy * 2.6f * sgn, px + dy * 1.5f, py + dx * 1.5f,
                                    px + dx * 2.6f * sgn, py + dy * 2.6f * sgn, px - dy * 1.5f, py - dx * 1.5f);
                g.fillPath (t);
            }
        }
    }

    // gruen, ab etwa -3 dB gelb, an der Grenze rot
    inline juce::Colour levelColour (float lv)
    {
        return lv > 0.95f ? juce::Colour (0xffff4d4d) : lv > 0.7f ? juce::Colour (0xffe8d03d) : juce::Colour (0xff6fbf73);
    }

    // Rahmen mit doppelter Linie und Zierecken
    inline void drawOrnateFrame (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour)
    {
        g.setColour (juce::Colour (0x40000000));
        g.fillRect (r);
        g.setColour (col::bronze);
        g.drawRect (r, 1.0f);
        g.setColour (colour.withAlpha (0.38f));
        g.drawRect (r.reduced (3.0f), 0.8f);
        g.setColour (col::gold);
        for (const auto& p : { r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight() })
            drawDiamond (g, p.x, p.y, 4.0f);
        g.setColour (colour.withAlpha (0.7f));
        for (const auto& p : { r.getTopLeft().translated (3, 3), r.getTopRight().translated (-3, 3),
                               r.getBottomLeft().translated (3, -3), r.getBottomRight().translated (-3, -3) })
            g.fillEllipse (p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f);
    }

    // Gruppe: Zierrahmen, Raute und Titel in der Gruppenfarbe
    inline void drawSection (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour colour)
    {
        drawOrnateFrame (g, r.toFloat(), colour);
        g.setColour (colour);
        drawDiamond (g, (float) r.getX() + 16.0f, (float) r.getY() + 10.0f, 3.0f);
        g.setFont (serif (12.5f, juce::Font::bold));
        g.drawText (title, r.getX() + 26, r.getY() + 3, r.getWidth() - 36, 14, juce::Justification::centredLeft);
    }

    // Umgekehrtes Pentagramm im Doppelkreis (Hintergrundzeichen)
    inline void drawPentagram (juce::Graphics& g, juce::Point<float> c, float R, juce::Colour colour)
    {
        g.setColour (colour);
        g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 1.4f);
        g.drawEllipse (c.x - R * 0.93f, c.y - R * 0.93f, R * 1.86f, R * 1.86f, 0.8f);
        juce::Point<float> p[5];
        for (int i = 0; i < 5; ++i)
        {
            const float a = juce::MathConstants<float>::halfPi + (float) i * juce::MathConstants<float>::twoPi / 5.0f;
            p[i] = { c.x + std::cos (a) * R * 0.93f, c.y + std::sin (a) * R * 0.93f };   // Spitze zeigt nach unten
        }
        juce::Path star;
        star.startNewSubPath (p[0]);
        star.lineTo (p[2]); star.lineTo (p[4]); star.lineTo (p[1]); star.lineTo (p[3]);
        star.closeSubPath();
        g.strokePath (star, juce::PathStrokeType (1.2f));
    }

    // Hintergrund mit Verlauf und Vignette
    inline void drawBackground (juce::Graphics& g, juce::Rectangle<int> b)
    {
        g.setGradientFill (juce::ColourGradient (col::bgTop, 0.0f, 0.0f, col::bgBottom, 0.0f, (float) b.getHeight(), false));
        g.fillAll();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x00000000), (float) b.getWidth() * 0.5f, (float) b.getHeight() * 0.45f,
                                                 juce::Colour (0xb0000000), 0.0f, 0.0f, true));
        g.fillAll();
    }

    // Titel links oben, kursiv in Gold, Bronzelinie mit Raute
    inline void drawTitle (juce::Graphics& g, const juce::String& text, const Variant& v, int x = 24, int y = 12, int lineW = 266)
    {
        g.setColour (col::gold);
        g.setFont (serif (25.0f, juce::Font::bold | juce::Font::italic));
        g.drawText (text, x, y, 300, 32, juce::Justification::centredLeft);
        g.setColour (col::bronze);
        g.drawLine ((float) x, (float) y + 32.0f, (float) (x + lineW), (float) y + 32.0f, 1.0f);
        g.setColour (v.sigil);
        drawDiamond (g, (float) x + (float) lineW * 0.5f, (float) y + 32.0f, 3.6f);
    }

    //==========================================================================
    // Motive. Jeder Painter zeichnet in 'a' (Kopfband), mittig; Farben kommen aus der Variante.
    using MotifPainter = void (*) (juce::Graphics&, juce::Rectangle<float>, const Variant&);

    // Mephisto als Silhouette (Blick nach links, gestreckter Arm haelt das Spielkreuz); origin = linke obere Ecke, s = Massstab.
    // Rueckgabe: Position der haltenden Hand
    inline juce::Point<float> drawMephisto (juce::Graphics& g, juce::Point<float> origin, float s, juce::Colour rim, juce::Colour eyeCol)
    {
        const auto T = juce::AffineTransform::scale (s).translated (origin.x, origin.y);
        std::vector<juce::Path> parts (6);
        {   // Umhang mit hohem Kragen
            auto& p = parts[0];
            p.startNewSubPath (50, 40); p.lineTo (46, 34); p.lineTo (54, 40); p.lineTo (66, 40); p.lineTo (74, 34); p.lineTo (70, 42);
            p.lineTo (84, 50); p.quadraticTo (98, 70, 106, 100); p.lineTo (14, 100); p.quadraticTo (22, 70, 36, 50); p.lineTo (50, 42);
            p.closeSubPath();
        }
        parts[1].addEllipse (51, 15, 18, 22);                                                              // Kopf
        parts[2].addTriangle (54, 33, 66, 33, 57, 53);                                                     // Spitzbart
        parts[3].startNewSubPath (53, 19); parts[3].quadraticTo (44, 14, 45, 1); parts[3].quadraticTo (51, 9, 57, 15); parts[3].closeSubPath();   // Horn links
        parts[4].startNewSubPath (67, 19); parts[4].quadraticTo (76, 14, 75, 1); parts[4].quadraticTo (69, 9, 63, 15); parts[4].closeSubPath();   // Horn rechts
        parts[5].addTriangle (51, 24, 43, 31, 52, 31);                                                     // Nase im Profil

        const auto fill = col::bgBottom;
        for (auto& p : parts)
        {
            g.setColour (fill);
            g.fillPath (p, T);
            g.setColour (rim.withAlpha (0.75f));
            g.strokePath (p, juce::PathStrokeType (1.0f), T);
        }

        // Arme: der vordere haelt das Spielkreuz, der hintere zieht an einer Schnur
        juce::Path armA, armB;
        armA.startNewSubPath (40, 50); armA.lineTo (20, 53); armA.lineTo (3, 46);
        armB.startNewSubPath (80, 50); armB.lineTo (78, 67); armB.lineTo (58, 63);
        for (auto* a : { &armA, &armB })
        {
            g.setColour (rim.withAlpha (0.75f));
            g.strokePath (*a, juce::PathStrokeType (5.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), T);
            g.setColour (fill);
            g.strokePath (*a, juce::PathStrokeType (3.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), T);
        }

        const auto hand = juce::Point<float> (3.0f, 46.0f).transformedBy (T);
        g.setColour (fill);
        g.fillEllipse (hand.x - 2.6f, hand.y - 2.6f, 5.2f, 5.2f);

        // Auge
        const auto eye = juce::Point<float> (55.0f, 23.0f).transformedBy (T);
        g.setColour (eyeCol.withAlpha (0.35f));
        g.fillEllipse (eye.x - 3.0f, eye.y - 3.0f, 6.0f, 6.0f);
        g.setColour (eyeCol.brighter (0.2f));
        g.fillEllipse (eye.x - 1.1f, eye.y - 1.1f, 2.2f, 2.2f);
        return hand;
    }

    // Spielkreuz, Faeden und Marionette an der Position c
    inline void drawPuppetAndStrings (juce::Graphics& g, juce::Point<float> hand, juce::Point<float> c, juce::Colour heart)
    {
        const juce::Point<float> barR (hand.x + 1.0f, hand.y + 1.0f);
        const juce::Point<float> barL (hand.x - 38.0f, hand.y + 3.0f);

        const juce::Point<float> joints[5] = { { c.x - 8.0f, c.y - 1.0f },     // linke Hand
                                               { c.x - 3.5f, c.y + 8.0f },     // linkes Knie
                                               { c.x, c.y - 10.0f },           // Kopf
                                               { c.x + 3.5f, c.y + 8.0f },     // rechtes Knie
                                               { c.x + 8.0f, c.y - 1.0f } };   // rechte Hand
        g.setColour (col::bone.withAlpha (0.42f));
        for (int i = 0; i < 5; ++i)
        {
            const float t = (float) i / 4.0f;
            const juce::Point<float> a (barL.x + (barR.x - barL.x) * t, barL.y + (barR.y - barL.y) * t);
            g.drawLine (a.x, a.y, joints[i].x, joints[i].y, 0.8f);
        }
        g.setColour (col::goldDark);
        g.drawLine (barL.x, barL.y, barR.x, barR.y, 2.6f);
        g.setColour (col::gold);
        g.fillEllipse (barL.x - 2.0f, barL.y - 2.0f, 4.0f, 4.0f);

        g.setColour (col::bgBottom.withAlpha (0.7f));
        g.fillEllipse (c.x - 11.0f, c.y - 15.0f, 22.0f, 30.0f);
        g.setColour (col::bone);
        g.fillEllipse (c.x - 2.8f, c.y - 11.0f, 5.6f, 6.0f);                               // Kopf
        g.drawLine (c.x, c.y - 4.5f, c.x, c.y + 2.5f, 1.6f);                               // Rumpf
        g.drawLine (c.x, c.y - 3.0f, joints[0].x, joints[0].y + 2.0f, 1.2f);               // Arme
        g.drawLine (c.x, c.y - 3.0f, joints[4].x, joints[4].y + 2.0f, 1.2f);
        g.drawLine (c.x, c.y + 2.5f, joints[1].x, joints[1].y, 1.2f);                      // Beine
        g.drawLine (c.x, c.y + 2.5f, joints[3].x, joints[3].y, 1.2f);
        g.drawLine (joints[1].x, joints[1].y, joints[1].x - 1.5f, c.y + 13.0f, 1.2f);
        g.drawLine (joints[3].x, joints[3].y, joints[3].x + 1.5f, c.y + 13.0f, 1.2f);
        g.setColour (heart.withAlpha (0.9f));
        g.fillEllipse (c.x - 1.2f, c.y - 2.0f, 2.4f, 2.4f);                                // glimmendes Herz
    }

    inline void paintMephisto (juce::Graphics& g, juce::Rectangle<float> a, const Variant& v)
    {
        const float s = a.getHeight() / 100.0f * 0.92f;
        const juce::Point<float> origin (a.getCentreX() - 60.0f * s, a.getY());
        const auto hand = drawMephisto (g, origin, s, v.rim, v.glow);
        drawPuppetAndStrings (g, hand, { hand.x - 19.0f, hand.y + 22.0f }, v.glow);
    }

    // gemeinsame Hilfe fuer die Silhouetten unten: Fuellung + Umriss
    inline void fillStroke (juce::Graphics& g, const juce::Path& p, juce::Colour fill, juce::Colour line)
    {
        g.setColour (fill);  g.fillPath (p);
        g.setColour (line);  g.strokePath (p, juce::PathStrokeType (1.8f));
    }

    // Fee: gespiegelte Fluegel
    inline void paintWings (juce::Graphics& g, juce::Rectangle<float> a, const Variant& v)
    {
        const float sc = a.getHeight() / 56.0f * 0.55f;
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (sc).translated (a.getCentreX(), a.getCentreY()));
        for (int side = -1; side <= 1; side += 2)
        {
            const float s = (float) side;
            juce::Path up;
            up.startNewSubPath (s * 30.0f, 4.0f);
            up.cubicTo (s * 110.0f, -50.0f, s * 230.0f, -46.0f, s * 300.0f, -14.0f);
            up.cubicTo (s * 220.0f, 4.0f, s * 120.0f, 10.0f, s * 30.0f, 4.0f);
            up.closeSubPath();
            fillStroke (g, up, v.glow.withAlpha (0.16f), v.rim.withAlpha (0.7f));

            juce::Path low;
            low.startNewSubPath (s * 30.0f, 8.0f);
            low.cubicTo (s * 100.0f, 44.0f, s * 170.0f, 50.0f, s * 210.0f, 30.0f);
            low.cubicTo (s * 150.0f, 14.0f, s * 90.0f, 12.0f, s * 30.0f, 8.0f);
            low.closeSubPath();
            fillStroke (g, low, v.glow.withAlpha (0.12f), v.rim.withAlpha (0.55f));

            g.setColour (v.rim.withAlpha (0.35f));
            for (int i = 0; i < 5; ++i)
                g.drawLine (s * 30.0f, 4.0f, s * (110.0f + (float) i * 45.0f), -32.0f + (float) i * 7.0f, 1.2f);
        }
        g.restoreState();
    }

    // Elfe: Blaetterkrone ueber einem Bogen
    inline void paintCrown (juce::Graphics& g, juce::Rectangle<float> a, const Variant& v)
    {
        const float sc = a.getHeight() / 56.0f * 0.5f;
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (sc).translated (a.getCentreX(), a.getCentreY()));

        const float R = 250.0f, ccy = 232.0f;
        juce::Path arc;
        arc.addCentredArc (0.0f, ccy, R, R, 0.0f, -0.82f, 0.82f, true);
        g.setColour (v.rim.withAlpha (0.8f));
        g.strokePath (arc, juce::PathStrokeType (2.2f));

        juce::Path leaves;
        for (int i = -4; i <= 4; ++i)
        {
            if (i == 0) continue;
            const float t = (float) i * 0.2f;
            const juce::Point<float> pt (R * std::sin (t), ccy - R * std::cos (t));
            juce::Path l;
            l.startNewSubPath (0.0f, -24.0f * 0.5f);
            l.quadraticTo (6.0f, 0.0f, 0.0f, 12.0f);
            l.quadraticTo (-6.0f, 0.0f, 0.0f, -12.0f);
            l.closeSubPath();
            leaves.addPath (l, juce::AffineTransform::rotation (t).translated (pt.x + std::sin (t) * 11.0f, pt.y - std::cos (t) * 11.0f));
        }
        fillStroke (g, leaves, v.glow.withAlpha (0.30f), v.glow.withAlpha (0.85f));

        const juce::Point<float> top (0.0f, ccy - R);
        juce::Path d1, d2;
        d1.addQuadrilateral (top.x, top.y - 11.0f, top.x + 6.0f, top.y - 2.0f, top.x, top.y + 7.0f, top.x - 6.0f, top.y - 2.0f);
        d2.addQuadrilateral (top.x, top.y - 6.0f, top.x + 2.5f, top.y - 2.0f, top.x, top.y + 2.0f, top.x - 2.5f, top.y - 2.0f);
        g.setColour (col::gold);
        g.fillPath (d1);
        g.setColour (v.glow.withAlpha (0.85f));
        g.fillPath (d2);
        g.restoreState();
    }

    // Daemon: zwei geschwungene Hoerner
    inline void paintHorns (juce::Graphics& g, juce::Rectangle<float> a, const Variant& v)
    {
        const float sc = a.getHeight() / 56.0f * 0.55f;
        g.saveState();
        g.addTransform (juce::AffineTransform::scale (sc).translated (a.getCentreX(), a.getCentreY()));
        for (int side = -1; side <= 1; side += 2)
        {
            const float s = (float) side;
            juce::Path h;
            h.startNewSubPath (s * 60.0f, 14.0f);
            h.cubicTo (s * 120.0f, 10.0f, s * 200.0f, -10.0f, s * 250.0f, -50.0f);
            h.cubicTo (s * 190.0f, -4.0f, s * 120.0f, 30.0f, s * 60.0f, 26.0f);
            h.closeSubPath();
            fillStroke (g, h, v.rim.withAlpha (0.28f), v.rim.withAlpha (0.8f));

            juce::Path h2;
            h2.startNewSubPath (s * 90.0f, 26.0f);
            h2.cubicTo (s * 140.0f, 36.0f, s * 190.0f, 30.0f, s * 220.0f, 8.0f);
            h2.cubicTo (s * 180.0f, 40.0f, s * 130.0f, 50.0f, s * 90.0f, 36.0f);
            h2.closeSubPath();
            fillStroke (g, h2, v.glow.withAlpha (0.18f), v.glow.withAlpha (0.65f));
        }
        g.restoreState();
    }

    struct Motif { const char* name; MotifPainter paint; };

    // Liste der Motive. Variante.motif zeigt auf einen Eintrag. Eigene Motive anhaengen:
    //   hs::registerMotif ("Name", &meinPainter);   // und eine Variante mit passendem Index
    inline std::vector<Motif>& motifs()
    {
        static std::vector<Motif> m = { { "Mephisto", &paintMephisto }, { "Fee", &paintWings },
                                        { "Elfe", &paintCrown },        { "Daemon", &paintHorns } };
        return m;
    }

    inline int registerMotif (const char* name, MotifPainter painter)
    {
        motifs().push_back ({ name, painter });
        return (int) motifs().size() - 1;
    }

    inline void drawMotif (juce::Graphics& g, juce::Rectangle<float> area, int variantIndex)
    {
        const auto& v = variant (variantIndex);
        auto& m = motifs();
        m[(size_t) juce::jlimit (0, (int) m.size() - 1, v.motif)].paint (g, area, v);
    }

    //==========================================================================
    // Drehregler: Bogen vom Mittelpunkt bei bipolaren Reglern, vom Anfang bei den anderen.
    // Farbe des Bogens: Slider::rotarySliderFillColourId, bipolar: getProperties().set ("bipolar", true)
    class GrimoireLook : public juce::LookAndFeel_V4
    {
    public:
        GrimoireLook()
        {
            setColour (juce::ComboBox::backgroundColourId, col::field);
            setColour (juce::ComboBox::outlineColourId, col::bronze);
            setColour (juce::ComboBox::textColourId, col::bone);
            setColour (juce::ComboBox::arrowColourId, col::gold);
            setColour (juce::PopupMenu::backgroundColourId, col::popup);
            setColour (juce::PopupMenu::textColourId, col::bone);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, col::popupSel);
            setColour (juce::PopupMenu::highlightedTextColourId, col::bone);
            setColour (juce::TooltipWindow::backgroundColourId, col::popup);
            setColour (juce::TooltipWindow::textColourId, col::bone);
            setColour (juce::TooltipWindow::outlineColourId, col::bronze);
            setColour (juce::TextButton::buttonColourId, col::field);
            setColour (juce::TextButton::textColourOffId, col::boneDim);
            setColour (juce::TextButton::textColourOnId, col::ink);
            setColour (juce::Label::textColourId, col::bone);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                               float startAngle, float endAngle, juce::Slider& s) override
        {
            const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (3.0f);
            const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
            const float cx = bounds.getCentreX(), cy = bounds.getCentreY();
            const float arcR = radius - 2.0f;
            const bool bipolar = (bool) s.getProperties()["bipolar"];
            const float alpha = s.isEnabled() ? 1.0f : 0.4f;

            juce::Path trackPath;
            trackPath.addCentredArc (cx, cy, arcR, arcR, 0.0f, startAngle, endAngle, true);
            g.setColour (col::track.withAlpha (alpha));
            g.strokePath (trackPath, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const float angle = startAngle + pos * (endAngle - startAngle);
            const float a0 = bipolar ? 0.5f * (startAngle + endAngle) : startAngle;
            juce::Path value;
            value.addCentredArc (cx, cy, arcR, arcR, 0.0f, juce::jmin (a0, angle), juce::jmax (a0, angle), true);
            g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId).withAlpha (alpha));
            g.strokePath (value, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            if (bipolar)   // Raste in der Mitte
            {
                const float am = 0.5f * (startAngle + endAngle);
                g.setColour (col::goldMid.withAlpha (alpha));
                g.drawLine (cx + std::sin (am) * (arcR - 6.0f), cy - std::cos (am) * (arcR - 6.0f),
                            cx + std::sin (am) * (arcR + 3.0f), cy - std::cos (am) * (arcR + 3.0f), 1.5f);
            }

            const float bodyR = arcR - 7.0f;
            g.setColour (col::body.withAlpha (alpha));
            g.fillEllipse (cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f);
            g.setColour (col::goldDark.withAlpha (alpha));
            g.drawEllipse (cx - bodyR, cy - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

            juce::Path pointer;
            pointer.addRoundedRectangle (-1.5f, -bodyR + 2.0f, 3.0f, bodyR * 0.5f, 1.5f);
            g.setColour (col::bone.withAlpha (alpha));
            g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (cx, cy));
        }
    };

    //==========================================================================
    // Senkrechter Kippschalter mit drei Stellungen (oben = 0, Mitte = 1, unten = 2)
    class ThreeWay : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void (int)> onChange;
        juce::Colour colour = col::gold;

        void setValue (int v)
        {
            if (v != value) { value = v; repaint(); }
        }

        int getValue() const { return value; }

        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat().reduced (4.0f);
            auto trackR = b.withSizeKeepingCentre (26.0f, b.getHeight());

            g.setColour (col::field);
            g.fillRoundedRectangle (trackR, 13.0f);
            g.setColour (col::bronze);
            g.drawRoundedRectangle (trackR, 13.0f, 1.4f);

            const float span = trackR.getHeight() - 26.0f;
            for (int i = 0; i < 3; ++i)
            {
                g.setColour (col::goldDark.withAlpha (0.55f));
                drawDiamond (g, trackR.getCentreX(), trackR.getY() + 13.0f + span * 0.5f * (float) i, 3.5f);
            }

            const float y = trackR.getY() + 13.0f + span * 0.5f * (float) value;
            g.setColour (colour.withAlpha (0.28f));
            g.fillEllipse (trackR.getCentreX() - 15.0f, y - 15.0f, 30.0f, 30.0f);
            g.setColour (colour);
            g.fillEllipse (trackR.getCentreX() - 10.0f, y - 10.0f, 20.0f, 20.0f);
            g.setColour (col::goldMid);
            g.drawEllipse (trackR.getCentreX() - 10.0f, y - 10.0f, 20.0f, 20.0f, 1.0f);
            g.setColour (col::ink);
            drawDiamond (g, trackR.getCentreX(), y, 5.0f);
        }

        void mouseDown (const juce::MouseEvent& e) override { pick (e); }
        void mouseDrag (const juce::MouseEvent& e) override { pick (e); }

    private:
        void pick (const juce::MouseEvent& e)
        {
            const int v = juce::jlimit (0, 2, (int) (e.position.y / (float) juce::jmax (1, getHeight()) * 3.0f));
            if (v != value)
            {
                value = v;
                repaint();
                if (onChange) onChange (v);
            }
        }

        int value = 0;
    };

    //==========================================================================
    // Umschalter mit mehreren Feldern (z. B. I | II | III | IV), haengt direkt an einem Parameter
    class Segmented : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Segmented (juce::RangedAudioParameter& p, juce::StringArray names, juce::Colour c)
            : labels (std::move (names)), colour (c),
              attachment (p, [this] (float v) { index = juce::roundToInt (v); repaint(); })
        {
            attachment.sendInitialUpdate();
        }

        void paint (juce::Graphics& g) override
        {
            const int n = labels.size();
            if (n == 0) return;

            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const float w = b.getWidth() / (float) n;
            g.setColour (col::field);
            g.fillRoundedRectangle (b, 5.0f);

            for (int i = 0; i < n; ++i)
            {
                const auto r = juce::Rectangle<float> (b.getX() + w * (float) i, b.getY(), w, b.getHeight()).reduced (2.0f);
                const bool on = (i == index);
                if (on)
                {
                    g.setColour (colour);
                    g.fillRoundedRectangle (r, 4.0f);
                }
                g.setColour (on ? col::ink : col::boneDim);
                g.setFont (juce::FontOptions (11.5f, on ? juce::Font::bold : juce::Font::plain));
                g.drawText (labels[i], r, juce::Justification::centred);
            }

            g.setColour (col::bronze);
            g.drawRoundedRectangle (b, 5.0f, 1.0f);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = labels.size();
            if (n == 0) return;
            const int i = juce::jlimit (0, n - 1, e.x * n / juce::jmax (1, getWidth()));
            attachment.setValueAsCompleteGesture ((float) i);
        }

    private:
        juce::StringArray labels;
        juce::Colour colour;
        int index = 0;
        juce::ParameterAttachment attachment;
    };
}
