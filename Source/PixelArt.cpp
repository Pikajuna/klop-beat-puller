#include "PixelArt.h"

#include <array>
#include <map>
#include <tuple>

namespace pixel
{
namespace
{
// 5x7 glyphs: 7 rows, bit 4 = leftmost column. Lowercase draws as uppercase.
struct Glyph { char c; std::uint8_t rows[7]; };

constexpr Glyph kGlyphs[] = {
    { ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { '!', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 } },
    { '"', { 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { '#', { 0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A } },
    { '$', { 0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04 } },
    { '%', { 0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03 } },
    { '&', { 0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D } },
    { '\'',{ 0x04, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 } },
    { '(', { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 } },
    { ')', { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 } },
    { '*', { 0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00 } },
    { '+', { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 } },
    { ',', { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 } },
    { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
    { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C } },
    { '/', { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 } },
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
    { '3', { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
    { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
    { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { ':', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 } },
    { ';', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08 } },
    { '<', { 0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02 } },
    { '=', { 0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00 } },
    { '>', { 0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08 } },
    { '?', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 } },
    { '@', { 0x0E, 0x11, 0x01, 0x0D, 0x15, 0x15, 0x0E } },
    { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
    { 'D', { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
    { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } },
    { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { 'J', { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C } },
    { 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } },
    { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } },
    { 'N', { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
    { 'Q', { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D } },
    { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A } },
    { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
    { 'Y', { 0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04 } },
    { 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
    { '[', { 0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E } },
    { '\\',{ 0x10, 0x10, 0x08, 0x04, 0x02, 0x01, 0x01 } },
    { ']', { 0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E } },
    { '^', { 0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00 } },
    { '_', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F } },
    { '`', { 0x08, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { '{', { 0x02, 0x04, 0x04, 0x08, 0x04, 0x04, 0x02 } },
    { '|', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { '}', { 0x08, 0x04, 0x04, 0x02, 0x04, 0x04, 0x08 } },
    { '~', { 0x00, 0x00, 0x08, 0x15, 0x02, 0x00, 0x00 } },
};

constexpr std::uint8_t kUnknown[7] = { 0x1F, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1F };
constexpr std::uint8_t kFlatGlyph[7] = { 0x10, 0x10, 0x1C, 0x12, 0x12, 0x14, 0x18 }; // musical flat (U+266D)

const std::uint8_t* glyphFor (juce::juce_wchar c)
{
    static const auto table = []
    {
        std::array<const std::uint8_t*, 128> t {};
        for (const auto& g : kGlyphs)
            t[(size_t) (unsigned char) g.c] = g.rows;
        return t;
    }();

    if (c == 0x266d)
        return kFlatGlyph;
    if (c >= 'a' && c <= 'z')
        c -= 'a' - 'A';
    if (c >= 0 && c < 128 && table[(size_t) c] != nullptr)
        return table[(size_t) c];
    return kUnknown;
}

juce::Font fallbackFont (int scale)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 9.0f * (float) scale, juce::Font::bold));
}

void drawRaw (juce::Graphics& g, const juce::String& text, int x, int y, int scale, juce::Colour colour)
{
    if (! canDraw (text))
    {
        // Non-ASCII titles (e.g. Japanese) fall back to a monospace system font.
        g.setColour (colour);
        g.setFont (fallbackFont (scale));
        g.drawSingleLineText (text, x, y + 7 * scale);
        return;
    }

    g.setColour (colour);
    int cx = x;
    for (auto it = text.getCharPointer(); ! it.isEmpty(); ++it)
    {
        const auto* rows = glyphFor (*it);
        for (int row = 0; row < 7; ++row)
        {
            const auto bits = rows[row];
            for (int col = 0; col < 5; ++col)
                if (bits & (0x10 >> col))
                    g.fillRect (cx + col * scale, y + row * scale, scale, scale);
        }
        cx += 6 * scale;
    }
}

// Bayer 4x4 ordered-dither thresholds (0..15)
constexpr int kBayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

const juce::Image& ditherTile (juce::Colour a, juce::Colour b, int level, int px)
{
    static std::map<std::tuple<juce::uint32, juce::uint32, int, int>, juce::Image> cache;
    const auto key = std::make_tuple (a.getARGB(), b.getARGB(), level, px);

    if (auto found = cache.find (key); found != cache.end())
        return found->second;

    if (cache.size() > 512)
        cache.clear();

    juce::Image tile (juce::Image::ARGB, 4 * px, 4 * px, false);
    for (int y = 0; y < 4 * px; ++y)
        for (int x = 0; x < 4 * px; ++x)
            tile.setPixelAt (x, y, kBayer[y / px][x / px] < level ? b : a);

    return cache.emplace (key, tile).first->second;
}
} // namespace

// =============================================================================
bool canDraw (const juce::String& text)
{
    for (auto it = text.getCharPointer(); ! it.isEmpty(); ++it)
        if ((*it < 32 || *it > 126) && *it != 0x266d)
            return false;
    return true;
}

int textWidth (const juce::String& text, int scale)
{
    if (text.isEmpty())
        return 0;
    if (! canDraw (text))
        return juce::roundToInt (juce::GlyphArrangement::getStringWidth (fallbackFont (scale), text));
    return text.length() * 6 * scale - scale;
}

void drawText (juce::Graphics& g, const juce::String& text, int x, int y, int scale,
               juce::Colour colour, std::optional<juce::Colour> shadow)
{
    if (shadow)
        drawRaw (g, text, x + scale, y + scale, scale, *shadow);
    drawRaw (g, text, x, y, scale, colour);
}

void drawTextIn (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, int scale,
                 juce::Justification just, juce::Colour colour, std::optional<juce::Colour> shadow)
{
    auto t = text;
    if (textWidth (t, scale) > area.getWidth())
    {
        while (t.isNotEmpty() && textWidth (t + "..", scale) > area.getWidth())
            t = t.dropLastCharacters (1);
        t = t.trimEnd() + "..";
    }

    const int w = textWidth (t, scale);
    const int h = textHeight (scale);

    int x = area.getX();
    if (just.testFlags (juce::Justification::horizontallyCentred)) x = area.getCentreX() - w / 2;
    else if (just.testFlags (juce::Justification::right))          x = area.getRight() - w;

    int y = area.getY();
    if (just.testFlags (juce::Justification::verticallyCentred)) y = area.getCentreY() - h / 2;
    else if (just.testFlags (juce::Justification::bottom))       y = area.getBottom() - h;

    drawText (g, t, x, y, scale, colour, shadow);
}

int drawWrapped (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, int scale,
                 juce::Colour colour, std::optional<juce::Colour> shadow)
{
    juce::StringArray words;
    words.addTokens (text, " ", {});
    words.removeEmptyStrings();

    const int lineHeight = 10 * scale;
    int lines = 0;
    juce::String current;

    auto flush = [&]
    {
        if (current.isEmpty())
            return;
        if ((lines + 1) * lineHeight - 3 * scale > area.getHeight())
            return;
        drawTextIn (g, current, area.withTrimmedTop (lines * lineHeight).withHeight (7 * scale), scale,
                    juce::Justification::topLeft, colour, shadow);
        ++lines;
        current.clear();
    };

    for (const auto& w : words)
    {
        const auto candidate = current.isEmpty() ? w : current + " " + w;
        if (textWidth (candidate, scale) > area.getWidth() && current.isNotEmpty())
        {
            flush();
            current = w;
        }
        else
        {
            current = candidate;
        }
    }
    flush();
    return lines;
}

// =============================================================================
void fillDither (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour a, juce::Colour b, float mix, int px)
{
    const int level = juce::jlimit (0, 16, juce::roundToInt (mix * 16.0f));
    if (level == 0)  { g.setColour (a); g.fillRect (area); return; }
    if (level == 16) { g.setColour (b); g.fillRect (area); return; }

    juce::Graphics::ScopedSaveState save (g);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.setTiledImageFill (ditherTile (a, b, level, px), 0, 0, 1.0f);
    g.fillRect (area);
}

void fillDitherGradient (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour top, juce::Colour bottom, int px)
{
    const int rows = std::max (1, area.getHeight() / px);
    for (int i = 0; i < rows; ++i)
    {
        const auto band = juce::Rectangle<int> (area.getX(), area.getY() + i * px, area.getWidth(),
                                                i == rows - 1 ? area.getHeight() - i * px : px);
        fillDither (g, band, top, bottom, rows > 1 ? (float) i / (float) (rows - 1) : 0.0f, px);
    }
}

void drawBevelBox (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fill, juce::Colour light,
                   juce::Colour dark, juce::Colour outline, int px)
{
    // outline with notched corners
    g.setColour (outline);
    g.fillRect (r.reduced (px, 0));
    g.fillRect (r.reduced (0, px));

    auto inner = r.reduced (px);
    g.setColour (fill);
    g.fillRect (inner);

    g.setColour (light);
    g.fillRect (inner.withHeight (px));
    g.fillRect (inner.withWidth (px));

    g.setColour (dark);
    g.fillRect (inner.withTop (inner.getBottom() - px));
    g.fillRect (inner.withLeft (inner.getRight() - px));
}

juce::Rectangle<int> snap (juce::Rectangle<int> r, int px)
{
    const int x = r.getX() / px * px;
    const int y = r.getY() / px * px;
    const int w = r.getWidth() / px * px;
    const int h = r.getHeight() / px * px;
    return { x, y, w, h };
}

} // namespace pixel
