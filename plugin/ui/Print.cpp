#include "Print.h"

#include "Theme.h"

using namespace volca;

namespace
{
constexpr float turn = juce::MathConstants<float>::twoPi;
const juce::Colour red { 0xffcf4a30 };

float mix (float a, float b, float t) { return a + (b - a) * t; }
float knob (const Patch& p, int c) { return static_cast<float> (p.value[static_cast<size_t> (c)]) / 127.0f; }
float hand (const Patch& p, int h) { return static_cast<float> (p.hand[static_cast<size_t> (h)]) / static_cast<float> (Hand::lastOnClock); }
bool on (const Patch& p, int h) { return p.hand[static_cast<size_t> (h)] == 1; }

enum class Wave { saw, triangle, square };

/** An LFO's wave at a phase in turns, from -1 to 1. */
float waveAt (Wave w, float phase)
{
    const float t = phase - std::floor (phase);
    switch (w)
    {
        case Wave::saw: return 1.0f - 2.0f * t;
        case Wave::square: return t < 0.5f ? 1.0f : -1.0f;
        case Wave::triangle: break;
    }
    return std::sin (turn * t); // drawn round: a triangle reads as a zigzag of rock
}

/** How a mountain stands: the envelope, and what bends and roughens it. */
struct Mountain
{
    float attack, decay, sustain;
    float lean = 0.0f;   ///< how far the summit hangs over
    float rough = 0.0f;  ///< how craggy the ridge is
    float grain = 0.0f;  ///< which crags
    float mouth = 0.0f;  ///< width of the flat top or the crater
    float dip = 0.0f;    ///< how deep it sags

    float summit() const { return 0.20f + 0.34f * attack; }
};

/** Height at x, both from 0 to 1. Slopes hang inwards, as on Fuji. */
float heightAt (const Mountain& m, float x)
{
    const float foot = 0.04f, top = m.summit(), shelf = 0.46f * m.sustain, half = m.mouth * 0.5f;
    if (x < foot)
        return 0.0f;
    float h = 1.0f;
    if (x < top - half)
        h = std::pow ((x - foot) / (top - half - foot), 1.9f);
    else if (x > top + half)
    {
        const float run = 0.12f + 0.62f * m.decay, t = (x - top - half) / run;
        h = t < 1.0f ? shelf + (1.0f - shelf) * std::pow (1.0f - t, 1.8f)
                     : shelf * std::pow (juce::jmax (0.0f, 1.0f - (x - top - half - run) / (0.10f + 0.5f * m.decay)), 1.3f);
    }
    else if (half > 0.0f)
        h = 1.0f - m.dip * std::cos ((x - top) / half * turn * 0.25f);
    const float crag = std::sin (x * 47.0f + m.grain) + 0.6f * std::sin (x * 83.0f - m.grain * 1.7f) + 0.4f * std::sin (x * 131.0f + m.grain * 2.3f);
    return juce::jmax (0.0f, h + m.rough * crag * h * (1.15f - h));
}

/** Where a mountain is put. */
struct Place { juce::Rectangle<float> land; float shift = 0.0f, width = 1.0f, height = 1.0f; };

juce::Point<float> onRidge (const Mountain& m, const Place& at, float x)
{
    const float h = heightAt (m, x);
    return { at.land.getX() + at.land.getWidth() * (at.shift + at.width * (x + m.lean * h * h)), at.land.getBottom() - at.land.getHeight() * at.height * h };
}

juce::Path ridge (const Mountain& m, const Place& at)
{
    juce::Path path;
    const float from = juce::jmin (0.0f, -at.shift / at.width), to = juce::jmax (1.0f, (1.0f - at.shift) / at.width);
    const int steps = juce::jmax (40, juce::roundToInt (at.land.getWidth() * (to - from) * at.width / 2.0f));
    path.startNewSubPath (onRidge (m, at, from).withY (at.land.getBottom()));
    for (int i = 0; i <= steps; ++i)
        path.lineTo (onRidge (m, at, mix (from, to, static_cast<float> (i) / static_cast<float> (steps))));
    path.lineTo (path.getCurrentPosition().withY (at.land.getBottom()));
    path.closeSubPath();
    return path;
}

/** The side away from the light, cut in facets. */
void shadeSide (juce::Graphics& g, const juce::Path& mountain, const Mountain& m, const Place& at, juce::Colour colour)
{
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (mountain);
    const auto top = onRidge (m, at, m.summit() + m.mouth * 0.15f);
    const float w = at.land.getWidth() * at.width, down = at.land.getBottom() - top.y;
    juce::Path side;
    side.startNewSubPath (top.x, top.y - 4.0f);
    constexpr int facets = 7;
    for (int i = 1; i <= facets; ++i)
    {
        const float t = static_cast<float> (i) / facets, out = (i % 2 == 0 ? -0.018f : 0.045f) * (0.6f + 0.4f * std::sin (m.grain + static_cast<float> (i) * 1.9f)) - m.lean * t;
        side.lineTo (top.x + w * (out + 0.03f * t), top.y + down * t);
    }
    side.lineTo (at.land.getRight() + w, at.land.getBottom());
    side.lineTo (at.land.getRight() + w, top.y - 4.0f);
    side.closeSubPath();
    g.setColour (colour);
    g.fillPath (side);
}

/** The sky, wiped darker towards the top as printers do with a wet brush. */
void drawSky (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour high, juce::Colour low)
{
    juce::ColourGradient sky (high, 0.0f, r.getY(), low, 0.0f, r.getBottom() - r.getHeight() * 0.12f, false);
    sky.addColour (0.35, high.interpolatedWith (low, 0.42f));
    g.setGradientFill (sky);
    g.fillRect (r);
}

void drawStars (juce::Graphics& g, juce::Rectangle<float> r, float amount, bool detailed)
{
    const int count = juce::roundToInt (amount * (detailed ? 46.0f : 12.0f));
    g.setColour (theme::paper.withAlpha (0.85f));
    for (int i = 0; i < count; ++i)
    {
        const float x = static_cast<float> (i) * 0.618034f, y = static_cast<float> (i) * 0.754878f, size = (detailed ? 1.3f : 0.9f) + (i % 5 == 0 ? 1.0f : 0.0f);
        g.fillEllipse (r.getX() + r.getWidth() * (x - std::floor (x)), r.getY() + r.getHeight() * 0.62f * (y - std::floor (y)), size, size);
    }
}

/** Low and large, or high and small. */
struct Sun { juce::Point<float> at; float radius; };

Sun sunFor (juce::Rectangle<float> r, float register_, bool detailed)
{
    return { { r.getX() + r.getWidth() * mix (0.88f, 0.70f, register_), r.getY() + r.getHeight() * mix (0.60f, 0.13f, register_) },
             r.getHeight() * mix (0.17f, 0.065f, register_) * (detailed ? 1.0f : 1.25f) };
}

void drawSun (juce::Graphics& g, const Sun& sun, juce::Colour colour, bool heard)
{
    const auto disc = juce::Rectangle<float> (sun.radius * 2.0f, sun.radius * 2.0f).withCentre (sun.at);
    g.setColour (heard ? red : colour);
    g.fillEllipse (heard ? disc.expanded (sun.radius * 0.28f) : disc);
}

/** Bands of mist with round ends, for gliding notes. */
void drawMist (juce::Graphics& g, juce::Rectangle<float> r, float glide, juce::Colour colour)
{
    if (glide < 0.02f)
        return;
    g.setColour (colour.withAlpha (0.80f));
    const float tall = r.getHeight() * 0.045f;
    for (int i = 0; i < 3; ++i)
    {
        const float n = static_cast<float> (i), size = juce::jlimit (0.0f, 1.0f, glide * 1.8f - n * 0.4f);
        if (size > 0.0f)
            g.fillRoundedRectangle (r.getX() + r.getWidth() * (i == 1 ? 1.02f - 0.72f * size : -0.04f + 0.13f * n), r.getY() + r.getHeight() * (0.70f - 0.115f * n), r.getWidth() * 0.72f * size, tall, tall * 0.5f);
    }
}

/** A line that follows the LFO's wave. */
juce::Path waveLine (Wave w, float x, float to, float y, float length, float tall, float phase)
{
    juce::Path line;
    line.startNewSubPath (x, y - tall * waveAt (w, phase));
    for (float at = x + 1.0f; at < to; at += 1.0f)
        line.lineTo (at, y - tall * waveAt (w, phase + (at - x) / length));
    return line;
}

/** Something between 0 and 1 that is another for every i and drifts with the grain. */
float chance (int i, float grain) { return 0.5f + 0.5f * std::sin (static_cast<float> (i) * 2.399f + 1.3f * std::sin (static_cast<float> (i) * 1.7f) + grain * 0.5f); }

/** The snow lies in broad planes that fan out from the summit: a gully runs far
    down, the rib beside it is bare early. Depths are from the summit, 0 to 1. */
juce::Path snowCap (juce::Rectangle<float> r, const Mountain& m, const Place& at, float line, float tongue, float teeth)
{
    const float tall = at.land.getHeight() * at.height, wide = at.land.getWidth() * at.width, summit = onRidge (m, at, m.summit() + 0.0005f).x - m.lean * wide, top = at.land.getBottom() - tall;
    const auto point = [&] (float along, float depth) // along is in widths of the picture at the snow line
    {
        const float h = juce::jmax (0.0f, 1.0f - depth);
        return juce::Point<float> { summit + wide * (along * (0.25f + 0.75f * depth / line) + m.lean * h * h), top + tall * depth };
    };
    juce::Path snow;
    const int half = juce::roundToInt (std::ceil (1.1f * r.getWidth() / (wide * teeth)));
    snow.startNewSubPath (r.getX() - wide, top - tall);
    snow.lineTo (point (-static_cast<float> (half) * teeth, line));
    for (int i = -half; i < half; ++i)
    {
        const float from = static_cast<float> (i) * teeth, a = chance (i, m.grain), b = chance (i + 57, m.grain), reach = tongue * (0.12f + 0.88f * a * a);
        // Down one side of the gully with a step in it, across its foot, and up the other.
        snow.lineTo (point (from + teeth * 0.16f, line + reach * 0.45f));
        snow.lineTo (point (from + teeth * (0.26f + 0.10f * b), line + reach * 0.50f));
        snow.lineTo (point (from + teeth * (0.40f + 0.16f * b), line + reach));
        snow.lineTo (point (from + teeth * (0.66f + 0.10f * b), line + reach * 0.55f));
        snow.lineTo (point (from + teeth * 0.74f, line + reach * 0.22f));
        snow.lineTo (point (from + teeth, line - tongue * 0.22f * b));
    }
    snow.lineTo (r.getRight() + wide, top - tall);
    snow.closeSubPath();
    return snow;
}

void drawKeys (juce::Graphics& g, juce::Rectangle<float> r, const Patch& p, bool detailed, bool heard)
{
    const auto& ink = theme::inks (Synth::keys);
    const float cutoff = knob (p, keys::cutoff), sweep = knob (p, keys::vcfEg), peak = hand (p, keys::peak), detune = knob (p, keys::detune), rate = knob (p, keys::lfoRate);
    const float light = juce::jlimit (0.0f, 1.0f, cutoff * 1.1f + sweep * 0.25f), night = juce::jlimit (0.0f, 1.0f, 1.0f - light * 2.0f);
    const int voice = p.value[keys::voice];
    const auto wave = static_cast<Wave> (p.hand[keys::lfoWave]);

    // Dark sounds are nights, bright ones days; resonance colours the horizon.
    const auto high = juce::Colour (0xff12305a).interpolatedWith (ink.sky, juce::jmin (1.0f, light * 1.6f)).interpolatedWith (juce::Colour (0xff7cc0cf), juce::jmax (0.0f, light - 0.55f) * 1.6f);
    const auto low = juce::Colour (0xff5d8aa8).interpolatedWith (ink.haze, juce::jmin (1.0f, light * 1.7f)).interpolatedWith (juce::Colour (0xffe8805a), juce::jmin (0.85f, peak * 1.1f));
    drawSky (g, r, high, low);
    drawStars (g, r, night, detailed);

    const auto sun = sunFor (r, static_cast<float> (p.value[keys::octave]) / 5.0f, detailed);
    drawSun (g, sun, red.interpolatedWith (theme::paper, juce::jmin (1.0f, night * 1.5f)), heard);
    if (voice == keys::unisonRing || voice == keys::polyRing)
    {
        g.setColour ((night > 0.4f ? theme::paper : red).withAlpha (0.85f));
        for (const float away : { 1.5f, 2.0f })
            g.drawEllipse (juce::Rectangle<float> (sun.radius * 2.0f * away, sun.radius * 2.0f * away).withCentre (sun.at), detailed ? 2.0f : 1.0f);
    }

    const float length = r.getWidth() * std::pow (2.0f, mix (-1.3f, -5.2f, rate));
    if (const float wind = knob (p, keys::lfoCutoff); wind > 0.02f)
    {
        g.setColour (theme::paper.withAlpha (0.85f));
        for (int i = 0; i < (detailed ? 3 : 1); ++i)
        {
            const float n = static_cast<float> (i), from = r.getX() + r.getWidth() * (0.46f + 0.06f * n);
            g.strokePath (waveLine (wave, from, r.getRight() - r.getWidth() * 0.03f * (3.0f - n), r.getY() + r.getHeight() * (0.20f + 0.10f * n), length, r.getHeight() * (0.012f + 0.075f * std::sqrt (wind)), 0.0f),
                          juce::PathStrokeType (detailed ? 2.2f : 1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    const float shore = r.getHeight() * 0.80f;
    const auto land = r.withTop (r.getY() + r.getHeight() * 0.11f).withBottom (r.getY() + shore);
    Mountain m { knob (p, keys::attack), knob (p, keys::decay), knob (p, keys::sustain) };
    m.mouth = 0.026f;
    m.dip = 0.035f;
    m.lean = 0.30f * knob (p, keys::vcoEg);
    m.rough = 0.012f + 0.075f * peak;
    m.grain = 9.0f * cutoff + 7.0f * sweep + 5.0f * detune + 4.0f * m.decay;

    // Echoes: the same mountain again, farther off and paler.
    const float gap = knob (p, keys::delayTime);
    for (int e = juce::jmin (5, juce::roundToInt (knob (p, keys::delayFeedback) * 6.0f)); e >= 1; --e)
    {
        const float far = static_cast<float> (e), away = on (p, keys::tempoDelay) ? far : std::pow (far, 0.8f);
        g.setColour (ink.mountain.interpolatedWith (low, juce::jmin (0.85f, 0.36f + 0.12f * far)));
        g.fillPath (ridge (m, { land, away * (0.05f + 0.13f * gap), 1.0f, std::pow (0.86f, far) }));
    }

    // A summit for every note of the voicing.
    struct Sibling { float shift, height; };
    std::vector<Sibling> siblings;
    if (voice == keys::poly || voice == keys::polyRing) siblings = { { -0.14f, 0.62f }, { 0.36f, 0.74f } };
    else if (voice == keys::octaves) siblings = { { 0.40f, 0.50f } };
    else if (voice == keys::fifth) siblings = { { 0.33f, 0.80f } };

    const float snowline = 0.04f + 0.80f * cutoff, tongue = 0.10f + 0.42f * sweep, teeth = mix (0.095f, 0.050f, peak);
    const auto massif = [&] (const Mountain& shape, const Place& at, juce::Colour body, juce::Colour shade, juce::Colour white)
    {
        const auto path = ridge (shape, at);
        g.setColour (body);
        g.fillPath (path);
        shadeSide (g, path, shape, at, shade);

        // Snow: as far down as the filter is open, and in gullies further down
        // the more the envelope opens it.
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (path);
        const auto snow = snowCap (r, shape, at, snowline, tongue, teeth);
        g.setColour (white);
        g.fillPath (snow);
        g.reduceClipRegion (snow);
        shadeSide (g, path, shape, at, white.interpolatedWith (ink.sky, 0.30f));
    };
    for (const auto& s : siblings)
        massif (m, { land, s.shift, 0.72f, s.height }, ink.mountain.interpolatedWith (low, 0.30f), ink.shade.interpolatedWith (low, 0.26f), theme::paper.interpolatedWith (high, 0.22f));
    if (detune > 0.04f) // the second block, out of line
    {
        g.setColour (red.interpolatedWith (theme::paper, 0.25f).withAlpha (0.80f));
        g.fillPath (ridge (m, { land }), juce::AffineTransform::translation (detune * r.getWidth() * 0.085f, 0.0f));
    }
    massif (m, { land }, ink.mountain, ink.shade, theme::paper);
    drawMist (g, r, knob (p, keys::portamento), low);

    // The sea: the LFO on the pitch raises the waves.
    const auto sea = r.withTop (r.getY() + shore);
    const auto water = [&] (float near) { return ink.mountain.interpolatedWith (low, 0.28f).interpolatedWith (ink.deep, 0.25f + 0.75f * near); };
    g.setColour (water (0.0f));
    g.fillRect (sea);
    const float swell = std::sqrt (knob (p, keys::lfoPitch));
    const int rows = detailed ? 4 : 2;
    for (int i = 0; i < rows; ++i)
    {
        const float n = static_cast<float> (i) / static_cast<float> (rows), tall = r.getHeight() * 0.075f * swell * (0.55f + 0.6f * n);
        const float y = sea.getY() + sea.getHeight() * n * 0.95f, phase = on (p, keys::triggerSync) ? 0.0f : 0.37f * static_cast<float> (i);
        const auto crest = waveLine (wave, r.getX() - 2.0f, r.getRight() + 2.0f, y, length * (0.8f + 0.5f * n), tall, phase);
        auto body = crest;
        body.lineTo (r.getRight() + 2.0f, r.getBottom() + 2.0f);
        body.lineTo (r.getX() - 2.0f, r.getBottom() + 2.0f);
        body.closeSubPath();
        g.setColour (water (n));
        g.fillPath (body);
        g.setColour (theme::paper.withAlpha (0.22f + 0.6f * swell));
        g.strokePath (crest, juce::PathStrokeType (detailed ? 1.2f + 1.3f * swell : 0.8f));
    }
    if (detailed) // the sun on the water
    {
        g.setColour ((night > 0.4f ? theme::paper : red.interpolatedWith (theme::paper, 0.3f)).withAlpha (0.80f - 0.55f * swell));
        for (int i = 0; i < 4; ++i)
        {
            const float wide = sun.radius * (1.9f - 0.36f * static_cast<float> (i));
            g.fillRoundedRectangle (sun.at.x - wide * 0.5f + (i % 2 == 0 ? 3.0f : -3.0f), sea.getY() + sea.getHeight() * (0.16f + 0.21f * static_cast<float> (i)), wide, 2.4f, 1.2f);
        }
    }
}

void drawBass (juce::Graphics& g, juce::Rectangle<float> r, const Patch& p, bool detailed, bool heard)
{
    const auto& ink = theme::inks (Synth::bass);
    const float cutoff = hand (p, bass::cutoff), sweep = knob (p, bass::cutoffEg), peak = hand (p, bass::peak), rate = knob (p, bass::lfoRate), depth = knob (p, bass::lfoInt);
    const float light = juce::jlimit (0.0f, 1.0f, cutoff * 1.1f + sweep * 0.25f), night = juce::jlimit (0.0f, 1.0f, 1.0f - light * 2.2f);
    const auto wave = on (p, bass::lfoWave) ? Wave::square : Wave::triangle;

    const auto high = juce::Colour (0xff1d2b3f).interpolatedWith (ink.sky, juce::jmin (1.0f, light * 1.7f)).interpolatedWith (juce::Colour (0xff6fb0a0), juce::jmax (0.0f, light - 0.5f) * 1.6f);
    const auto low = juce::Colour (0xff8a6a66).interpolatedWith (ink.haze, juce::jmin (1.0f, light * 1.8f)).interpolatedWith (juce::Colour (0xffe9743f), juce::jmin (0.85f, peak * 1.0f));
    drawSky (g, r, high, low);
    drawStars (g, r, night, detailed);
    drawSun (g, sunFor (r, static_cast<float> (p.value[bass::octave]) / 5.0f, detailed), theme::paper, heard);

    const auto land = r.withTop (r.getY() + r.getHeight() * 0.27f);
    Mountain m { knob (p, bass::attack), knob (p, bass::decay), on (p, bass::sustain) ? 0.8f : 0.0f };
    m.mouth = on (p, bass::ampEg) ? 0.075f : 0.24f; // without the envelope a note is a plain block
    m.dip = 0.10f * m.mouth;
    m.rough = 0.010f + 0.060f * peak;
    std::array<float, 3> away {};
    float spread = 0.0f, tuning = 0.0f;
    for (int i = 0; i < 3; ++i)
    {
        const bool muted = p.hand[static_cast<size_t> (bass::wave1 + i)] == bass::mute;
        away[static_cast<size_t> (i)] = muted ? 0.0f : static_cast<float> (bass::semitones (p.value[static_cast<size_t> (bass::pitch1 + i)]));
        spread = juce::jmax (spread, std::abs (away[static_cast<size_t> (i)]));
        tuning += away[static_cast<size_t> (i)] * static_cast<float> (i + 1);
    }
    m.grain = 9.0f * cutoff + 7.0f * sweep + 4.0f * m.decay + 0.2f * tuning;
    const Place at { land };
    const auto crater = onRidge (m, at, m.summit());

    const auto mountain = ridge (m, at);
    if (spread > 0.03f) // the second block, out of line
    {
        g.setColour (red.interpolatedWith (theme::paper, 0.55f).withAlpha (0.80f));
        g.fillPath (mountain, juce::AffineTransform::translation (r.getWidth() * 0.085f * std::sqrt (juce::jmin (1.0f, spread / 12.0f)), 0.0f));
    }
    g.setColour (ink.mountain);
    g.fillPath (mountain);
    shadeSide (g, mountain, m, at, ink.shade);

    // The rock: a band for each oscillator, cut as its wave. Tuned up it is
    // finer and higher, tuned down coarser and lower, muted it is not there.
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (mountain);
        for (int i = 0; i < 3; ++i)
        {
            const int kind = p.hand[static_cast<size_t> (bass::wave1 + i)];
            if (kind == bass::mute)
                continue;
            const float n = static_cast<float> (i), st = away[static_cast<size_t> (i)];
            const float y = land.getBottom() - land.getHeight() * (0.20f + 0.155f * n + 0.006f * st), length = r.getWidth() * 0.075f * std::pow (2.0f, -st / 12.0f), tall = land.getHeight() * 0.036f;
            auto band = waveLine (kind == bass::square ? Wave::square : Wave::saw, r.getX(), r.getRight(), y, length, tall, 0.23f * n);
            g.setColour (i == 1 ? ink.haze.withAlpha (0.55f) : ink.deep.withAlpha (0.75f));
            g.strokePath (band, juce::PathStrokeType (detailed ? 3.2f : 1.3f, juce::PathStrokeType::mitered));
        }
    }

    // The crater, with the lava standing in it: the more open, the hotter.
    const auto ember = juce::Colour (0xffe8602c), glowing = juce::Colour (0xffffd9a0);
    const float tall = land.getBottom() - crater.y, across = r.getWidth() * m.mouth * 1.04f, deep = across * mix (0.34f, 0.20f, (m.mouth - 0.075f) / 0.165f);
    const auto mouth = juce::Rectangle<float> (across, deep).withCentre (crater.translated (0.0f, deep * 0.12f));
    g.setColour (ink.mountain.interpolatedWith (theme::paper, 0.22f));
    g.fillEllipse (mouth.expanded (detailed ? 2.0f : 0.6f));
    g.setColour (ink.deep);
    g.fillEllipse (mouth);
    {
        const juce::Graphics::ScopedSaveState state (g);
        juce::Path inside;
        inside.addEllipse (mouth);
        g.reduceClipRegion (inside);
        g.setColour (ember.interpolatedWith (glowing, 0.75f * light));
        g.fillEllipse (mouth.translated (0.0f, deep * (0.52f - 0.24f * light)));
    }

    // Lava: a few broad streams, as far down as the filter is open. The envelope
    // sends the first one further; resonance adds more.
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (mountain);
        const int streams = 2 + juce::roundToInt (peak * 2.4f);
        for (int layer = 0; layer < 2; ++layer)
            for (int i = streams - 1; i >= 0; --i)
            {
                const float n = static_cast<float> (i), side = i == 0 ? 0.04f : (i % 2 == 0 ? 1.0f : -1.0f) * (0.46f + 0.10f * n), a = chance (i + 5, m.grain);
                const float far = juce::jlimit (0.10f, 1.05f, (0.12f + 0.72f * cutoff) * (i == 0 ? 1.0f : 0.45f + 0.40f * a) + sweep * (i == 0 ? 0.45f : 0.18f * a));
                const float thick = r.getWidth() * (i == 0 ? 0.030f : 0.020f) * (0.85f + 0.3f * a) * (m.mouth > 0.1f ? 1.25f : 1.0f) * (layer == 0 ? 1.0f : 0.42f), length = far * (layer == 0 ? 1.0f : 0.80f);
                const float x = crater.x + side * across * 0.46f, y = mouth.getCentreY() + deep * 0.46f * std::sqrt (1.0f - side * side);
                std::vector<juce::Point<float>> back;
                juce::Path stream;
                constexpr int steps = 40;
                for (int k = 0; k <= steps; ++k)
                {
                    const float u = static_cast<float> (k) / steps, d = u * length;
                    const float middle = x + side * r.getWidth() * 0.23f * d + r.getWidth() * 0.016f * std::sin (d * 9.0f + n * 2.0f + m.grain * 0.4f) * juce::jmin (1.0f, d * 5.0f);
                    const float swelling = (0.72f + 0.75f * d + 0.16f * std::sin (d * 17.0f + n * 1.6f)) * std::sqrt (juce::jmax (0.0f, 1.0f - std::pow (u, 9.0f)));
                    const float level = y - 1.0f + tall * d;
                    k == 0 ? stream.startNewSubPath (middle - thick * swelling, level) : stream.lineTo (middle - thick * swelling, level);
                    back.emplace_back (middle + thick * swelling, level);
                }
                for (auto b = back.rbegin(); b != back.rend(); ++b)
                    stream.lineTo (*b);
                stream.closeSubPath();
                if (layer == 0)
                    g.setColour (ember.interpolatedWith (glowing, 0.12f + 0.25f * light));
                else
                    g.setGradientFill (juce::ColourGradient (glowing, 0.0f, y, ember.interpolatedWith (glowing, 0.45f), 0.0f, y + tall * juce::jmax (0.2f, far), false));
                g.fillPath (stream);
            }
    }

    // Smoke: the LFO. On the pitch it sways, on the amp it comes in puffs, on
    // the filter it glows.
    const bool amp = on (p, bass::lfoAmp), pitch = on (p, bass::lfoPitch), filter = on (p, bass::lfoCutoff);
    if (depth > 0.01f && (amp || pitch || filter))
    {
        const float strength = std::sqrt (depth), turns = std::pow (2.0f, mix (0.0f, 4.3f, rate)), end = r.getRight() + r.getWidth() * 0.06f;
        juce::Path upper;
        std::vector<juce::Point<float>> under;
        juce::Path glow;
        const int steps = detailed ? 220 : 70;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (steps), w = waveAt (wave, t * turns);
            const float x = mix (crater.x, end, std::pow (t, 1.35f)), rise = r.getHeight() * 0.17f * (1.0f - std::pow (1.0f - t, 3.0f));
            const float y = crater.y - rise + (pitch ? r.getHeight() * 0.085f * strength * w * juce::jmin (1.0f, t * 5.0f) : 0.0f);
            const float half = r.getHeight() * (0.018f + 0.075f * strength * std::sqrt (t)) * (amp ? 0.62f + 0.52f * w : 0.8f);
            const float puff = half * 0.42f * std::abs (std::sin (t * 31.0f)), belly = half * 0.30f * std::abs (std::sin (t * 23.0f + 1.0f)); // it billows
            i == 0 ? upper.startNewSubPath (x, y - half) : upper.lineTo (x, y - half - puff);
            under.emplace_back (x, y + half + belly);
            if (filter && w > 0.0f && i > 0)
                glow.addRectangle (x - r.getWidth() * 0.6f / static_cast<float> (steps), y - half * 0.80f * w, r.getWidth() * 1.6f / static_cast<float> (steps), half * 1.60f * w);
        }
        for (auto u = under.rbegin(); u != under.rend(); ++u)
            upper.lineTo (*u);
        upper.closeSubPath();
        g.setColour (juce::Colour (0xff6b4a4c).interpolatedWith (theme::paper, 0.25f + 0.55f * light).withAlpha (0.92f));
        g.fillPath (upper);
        if (filter)
        {
            g.setColour (juce::Colour (0xffe9743f).withAlpha (0.75f));
            g.fillPath (glow);
        }
    }

    // Sparks: how hard the envelope throws the filter open.
    if (detailed)
    {
        g.setColour (theme::paper.interpolatedWith (juce::Colour (0xfff08a4b), 0.45f));
        const int sparks = juce::roundToInt (sweep * 26.0f);
        for (int i = 0; i < sparks; ++i)
        {
            const float n = static_cast<float> (i), angle = std::sin (n * 2.4f + m.grain) * 0.9f, far = r.getHeight() * (0.05f + 0.26f * sweep * std::abs (std::sin (n * 1.3f + 0.4f))), size = 1.8f + 1.8f * std::abs (std::sin (n * 3.1f));
            g.fillEllipse (crater.x + std::sin (angle) * far * 1.2f, crater.y - std::cos (angle) * far, size, size);
        }
    }
    drawMist (g, r, knob (p, bass::slide), low);

    // The wood at the foot; long gate, tall trees.
    juce::Path trees;
    const float ground = r.getBottom(), step = detailed ? 9.0f : 3.0f, grown = (detailed ? 1.0f : 0.32f) * mix (0.45f, 1.5f, knob (p, bass::gate));
    trees.startNewSubPath (r.getX(), ground);
    int i = 0;
    for (float x = r.getX(); x < r.getRight(); x += step, ++i)
    {
        const float tree = 9.0f + 7.0f * std::abs (std::sin (static_cast<float> (i) * 1.7f)) + 5.0f * std::sin (static_cast<float> (i) * 0.21f);
        trees.lineTo (x + step * 0.5f, ground - (tree + 4.0f) * grown);
        trees.lineTo (x + step, ground - 5.0f * grown);
    }
    trees.lineTo (r.getRight(), ground);
    trees.closeSubPath();
    g.setColour (ink.deep);
    g.fillPath (trees);
}
} // namespace

void drawPrint (juce::Graphics& g, juce::Rectangle<float> r, const Patch& p, bool detailed, bool heard)
{
    const juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (r.toNearestInt());
    p.synth == Synth::keys ? drawKeys (g, r, p, detailed, heard) : drawBass (g, r, p, detailed, heard);
}

const char* printLegend (Synth s)
{
    return s == Synth::keys ? "Slopes: envelope. Summits: voice. Snow and daylight: filter. Red horizon: peak. Sun: octave. Sea and wind: LFO. Ridges behind: echoes. Mist: glide."
                            : "Slopes: envelope. Lava and daylight: filter. Red horizon: peak. Bands in the rock: the three VCOs. Smoke: LFO. Sun: octave. Mist: slide. Trees: gate.";
}
