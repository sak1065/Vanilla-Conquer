//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection

/***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer                                            *
 *                                                                                             *
 *                    File Name : MISSIONTEXT.CPP                                              *
 *                                                                                             *
 *    Translated mission briefings and mission messages (see MISSIONTEXT.H).                   *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 *   Mission_Text_Is_Translated -- Is a translation of the mission texts selected?             *
 *   Get_Translated_Briefing -- Fetches the translated briefing of a scenario.                 *
 *   Translate_Tutorial_Text -- Replaces the mission messages with their translation.          *
 *   Add_Translation_Glyphs -- Adds the letters the translation needs to a font.               *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "function.h"
#include "missiontext.h"
#include "settings.h"
#include "common/endianness.h"
#include "common/ini.h"
#include "common/paths.h"
#include "common/rawfile.h"

#include <stddef.h>
#include <string.h>
#include <string>
#include <vector>

/*
**	Code page 857 positions of the Turkish letters that code page 437 (the character set of the
**	game fonts) doesn't have. The fonts get these letters from Add_Translation_Glyphs. The
**	letters both code pages share (c, o and u with cedilla or umlaut) are already in the fonts.
*/
enum TurkishCharType
{
    CHAR_DOTLESS_I = 0x8D,
    CHAR_CAPITAL_DOTTED_I = 0x98,
    CHAR_CAPITAL_S_CEDILLA = 0x9E,
    CHAR_S_CEDILLA = 0x9F,
    CHAR_CAPITAL_G_BREVE = 0xA6,
    CHAR_G_BREVE = 0xA7,
};

/***********************************************************************************************
 * Mission_Text_Is_Translated -- Is a translation of the mission texts selected?               *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  bool; Is Turkish selected with [Language] Language in the setup INI?               *
 *=============================================================================================*/
bool Mission_Text_Is_Translated(void)
{
    std::string const& language = Settings.Language.Language;
    static char const turkish[] = "turkish";

    if (language.size() != sizeof(turkish) - 1) {
        return false;
    }
    for (size_t index = 0; index < language.size(); index++) {
        if (tolower((unsigned char)language[index]) != turkish[index]) {
            return false;
        }
    }
    return true;
}

/*
**	Loads a translation file. A copy in the user or data directory takes precedence over the
**	one that comes with the program, so that the translation can be edited without rebuilding.
*/
static bool Load_Translation(INIClass& ini, char const* name)
{
    std::string dirs[] = {
        PathsClass::Concatenate_Paths(Paths.User_Path(), "lang"),
        PathsClass::Concatenate_Paths(Paths.Data_Path(), "lang"),
        PathsClass::Concatenate_Paths(Paths.Program_Path(), "lang"),
#ifdef __APPLE__
        // Inside an application bundle the program is in Contents/MacOS.
        PathsClass::Concatenate_Paths(Paths.Program_Path(), "../Resources/lang"),
#endif
    };

    for (size_t index = 0; index < ARRAY_SIZE(dirs); index++) {
        std::string path = PathsClass::Concatenate_Paths(dirs[index].c_str(), name);
        RawFileClass file(path.c_str());
        if (file.Is_Available() && ini.Load(file)) {
            return true;
        }
    }
    return false;
}

/*
**	Converts one Unicode code point to the character set of the game fonts.
*/
static unsigned char Game_Char(unsigned int code)
{
    static struct
    {
        unsigned short Code;
        unsigned char Char;
    } const _table[] = {
        {0x00C7, 0x80}, // C cedilla
        {0x00FC, 0x81}, // u umlaut
        {0x00E9, 0x82}, // e acute
        {0x00E2, 0x83}, // a circumflex
        {0x00E7, 0x87}, // c cedilla
        {0x00EE, 0x8C}, // i circumflex
        {0x0131, CHAR_DOTLESS_I},
        {0x00F6, 0x94}, // o umlaut
        {0x00FB, 0x96}, // u circumflex
        {0x0130, CHAR_CAPITAL_DOTTED_I},
        {0x00D6, 0x99}, // O umlaut
        {0x00DC, 0x9A}, // U umlaut
        {0x015E, CHAR_CAPITAL_S_CEDILLA},
        {0x015F, CHAR_S_CEDILLA},
        {0x011E, CHAR_CAPITAL_G_BREVE},
        {0x011F, CHAR_G_BREVE},
        {0x2018, '\''},
        {0x2019, '\''},
        {0x201C, '"'},
        {0x201D, '"'},
        {0x2013, '-'},
        {0x2014, '-'},
    };

    if (code < 0x80) {
        return (unsigned char)code;
    }
    for (size_t index = 0; index < ARRAY_SIZE(_table); index++) {
        if (_table[index].Code == code) {
            return _table[index].Char;
        }
    }
    return '?';
}

/*
**	Converts UTF-8 text to the character set of the game fonts, in place (the result is never
**	longer). Invalid UTF-8 becomes '?'.
*/
static void Convert_From_UTF8(char* text)
{
    unsigned char const* in = (unsigned char const*)text;
    unsigned char* out = (unsigned char*)text;

    while (*in != '\0') {
        unsigned int code = *in++;
        int extra = 0;

        if (code >= 0x80) {
            if ((code & 0xE0) == 0xC0) {
                code &= 0x1F;
                extra = 1;
            } else if ((code & 0xF0) == 0xE0) {
                code &= 0x0F;
                extra = 2;
            } else if ((code & 0xF8) == 0xF0) {
                code &= 0x07;
                extra = 3;
            } else {
                code = '?';
            }
            while (extra > 0 && (*in & 0xC0) == 0x80) {
                code = (code << 6) | (*in++ & 0x3F);
                extra--;
            }
            if (extra > 0) {
                code = '?';
            }
        }
        *out++ = Game_Char(code);
    }
    *out = '\0';
}

/***********************************************************************************************
 * Get_Translated_Briefing -- Fetches the translated briefing of a scenario.                   *
 *                                                                                             *
 * INPUT:   scenario -- The scenario file name (the section name in mission_tr.ini).           *
 *                                                                                             *
 *          buffer   -- Where to store the briefing text.                                      *
 *                                                                                             *
 *          size     -- The size of the buffer.                                                *
 *                                                                                             *
 * OUTPUT:  bool; Was a translated briefing found? If not, the buffer is not changed.          *
 *=============================================================================================*/
bool Get_Translated_Briefing(char const* scenario, char* buffer, int size)
{
    static INIClass _ini;
    static bool _loaded = false;
    static bool _tried = false;

    if (scenario == NULL || buffer == NULL || size <= 1 || !Mission_Text_Is_Translated()) {
        return false;
    }
    if (!_tried) {
        _tried = true;
        _loaded = Load_Translation(_ini, "mission_tr.ini");
    }
    if (!_loaded || _ini.Entry_Count(scenario) == 0) {
        return false;
    }

    std::vector<char> text(size, '\0');
    _ini.Get_TextBlock(scenario, &text[0], size);
    text[size - 1] = '\0';
    if (text[0] == '\0') {
        return false;
    }

    Convert_From_UTF8(&text[0]);
    strncpy(buffer, &text[0], size);
    buffer[size - 1] = '\0';
    return true;
}

/***********************************************************************************************
 * Translate_Tutorial_Text -- Replaces the mission messages with their translation.            *
 *                                                                                             *
 * INPUT:   text  -- The mission message table (strdup copies, as Init_Game makes them).       *
 *                                                                                             *
 *          count -- The number of entries in the table.                                       *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *=============================================================================================*/
void Translate_Tutorial_Text(char const* text[], int count)
{
    if (!Mission_Text_Is_Translated()) {
        return;
    }

    INIClass ini;
    if (!Load_Translation(ini, "tutorial_tr.ini")) {
        return;
    }

    for (int index = 0; index < count; index++) {
        /*
        **	Same limit as the original messages (Init_Game reads them into 128 bytes): the
        **	message list copies a message into a buffer of MAX_MESSAGE_LENGTH + 30 bytes.
        */
        char buffer[128];
        char num[16];
        snprintf(num, sizeof(num), "%d", index);
        if (ini.Get_String("Tutorial", num, "", buffer, sizeof(buffer)) > 0) {
            Convert_From_UTF8(buffer);
            free((void*)text[index]);
            text[index] = strdup(buffer);
        }
    }
}

/*
**	A font glyph as a full height grid of 4-bit pixels (0 is transparent).
*/
struct GlyphType
{
    int Width;
    int Height;
    std::vector<unsigned char> Pixels;

    unsigned char& At(int x, int y)
    {
        return Pixels[y * Width + x];
    }
    unsigned char Get(int x, int y) const
    {
        return (x >= 0 && x < Width && y >= 0 && y < Height) ? Pixels[y * Width + x] : 0;
    }
    bool Row_Is_Empty(int y) const
    {
        for (int x = 0; x < Width; x++) {
            if (Get(x, y) != 0) {
                return false;
            }
        }
        return true;
    }
    int Top(void) const
    {
        for (int y = 0; y < Height; y++) {
            if (!Row_Is_Empty(y)) {
                return y;
            }
        }
        return -1;
    }
    int Bottom(void) const
    {
        for (int y = Height - 1; y >= 0; y--) {
            if (!Row_Is_Empty(y)) {
                return y;
            }
        }
        return -1;
    }
};

#pragma pack(push, 1)
struct FontFileHeader
{
    unsigned short FontLength;
    unsigned char FontCompress;
    unsigned char FontDataBlocks;
    unsigned short InfoBlockOffset;
    unsigned short OffsetBlockOffset;
    unsigned short WidthBlockOffset;
    unsigned short DataBlockOffset;
    unsigned short HeightOffset;
    unsigned short UnknownConst;
    unsigned char Pad;
    unsigned char CharCount;
    unsigned char MaxHeight;
    unsigned char MaxWidth;
};
#pragma pack(pop)

/*
**	Read access to a font file (the format Buffer_Print draws), with every offset checked.
**	The font is accepted only if its header fits the file it came from and every glyph lies
**	within it, so that the patched copy holds no entry that points outside the font.
*/
class FontReaderClass
{
public:
    FontReaderClass(void const* font, int file_size)
        : Data((unsigned char const*)font)
        , Size(0)
        , Count(0)
        , Height(0)
        , OffsetBlock(0)
        , WidthBlock(0)
        , HeightBlock(0)
    {
        FontFileHeader header;
        if (font == NULL || file_size < (int)sizeof(header)) {
            return;
        }
        memcpy(&header, font, sizeof(header));
        Size = le16toh(header.FontLength);
        Count = header.CharCount + 1;
        Height = header.MaxHeight;
        OffsetBlock = le16toh(header.OffsetBlockOffset);
        WidthBlock = le16toh(header.WidthBlockOffset);
        HeightBlock = le16toh(header.HeightOffset);

        /*
        **	Set_Font reads the font height and width from the info block. Only the standard layout
        **	is accepted, where the info block is the end of this header (the game fonts all have
        **	it), so that Set_Font reads the same MaxHeight that the glyphs are checked against.
        */
        int info_block = le16toh(header.InfoBlockOffset);

        if (Size < (int)sizeof(header) || Size > file_size || info_block != (int)offsetof(FontFileHeader, UnknownConst)
            || Height <= 0 || OffsetBlock + Count * 2 > Size || WidthBlock + Count > Size
            || HeightBlock + Count * 2 > Size) {
            Count = 0;
            return;
        }
        for (int ch = 0; ch < Count; ch++) {
            int offset, width, top, lines;
            if (!Get_Entry(ch, offset, width, top, lines)) {
                Count = 0;
                return;
            }
        }
    }

    bool Is_Valid(void) const
    {
        return Count > 0;
    }

    /*
    **	Fetches the table entries of a character; false if its glyph data isn't within the font.
    */
    bool Get_Entry(int ch, int& offset, int& width, int& top, int& lines) const
    {
        offset = Read16(OffsetBlock + ch * 2);
        width = Data[WidthBlock + ch];
        lines = Read16(HeightBlock + ch * 2);
        top = lines & 0xFF;
        lines >>= 8;
        return top + lines <= Height && offset + (width + 1) / 2 * lines <= Size;
    }

    bool Get_Glyph(int ch, GlyphType& glyph) const
    {
        if (ch < 0 || ch >= Count) {
            return false;
        }
        int offset, width, top, lines;
        if (!Get_Entry(ch, offset, width, top, lines) || width <= 0) {
            return false;
        }
        int bytes_per_row = (width + 1) / 2;

        glyph.Width = width;
        glyph.Height = Height;
        glyph.Pixels.assign(width * Height, 0);
        for (int y = 0; y < lines; y++) {
            for (int x = 0; x < width; x++) {
                unsigned char packed = Data[offset + y * bytes_per_row + x / 2];
                glyph.At(x, top + y) = (x & 1) ? (packed >> 4) : (packed & 0x0F);
            }
        }
        return true;
    }

    unsigned char const* Data;
    int Size;
    int Count;
    int Height;
    int OffsetBlock;
    int WidthBlock;
    int HeightBlock;

private:
    int Read16(int offset) const
    {
        unsigned short value;
        memcpy(&value, Data + offset, sizeof(value));
        return le16toh(value);
    }
};

/*
**	Copies the marks of 'accented' that 'plain' doesn't have (a cedilla, the dots of an umlaut),
**	from the rows first to last of 'accented', onto 'base'. They are moved by the difference
**	between the given rows of 'base' and 'plain', and centered horizontally.
*/
static void Copy_Marks(GlyphType& base,
                       GlyphType const& plain,
                       GlyphType const& accented,
                       int first,
                       int last,
                       int base_row,
                       int plain_row)
{
    int dx = (base.Width - accented.Width) / 2;
    int dy = base_row - plain_row;

    for (int y = first; y <= last; y++) {
        for (int x = 0; x < accented.Width; x++) {
            unsigned char pixel = accented.Get(x, y);
            if (pixel != 0 && pixel != plain.Get(x, y)) {
                int tx = x + dx;
                int ty = y + dy;
                if (tx >= 0 && tx < base.Width && ty >= 0 && ty < base.Height) {
                    base.At(tx, ty) = pixel;
                }
            }
        }
    }
}

/*
**	s -> s with cedilla: the cedilla is the part of c-cedilla below the bottom of c.
*/
static bool Make_Cedilla(GlyphType& glyph, GlyphType const& plain, GlyphType const& accented)
{
    int bottom = plain.Bottom();
    if (bottom < 0 || glyph.Bottom() < 0 || accented.Bottom() <= bottom) {
        return false;
    }
    Copy_Marks(glyph, plain, accented, bottom, accented.Height - 1, glyph.Bottom(), bottom);
    return true;
}

/*
**	g -> g with breve: the breve is made from the dots of u-umlaut (the part above the top of u),
**	joined at the bottom into a cup.
*/
static bool Make_Breve(GlyphType& glyph, GlyphType const& plain, GlyphType const& accented)
{
    int top = plain.Top();
    int first = accented.Top();
    if (top <= 0 || first < 0 || first >= top || glyph.Top() < 0) {
        return false;
    }

    GlyphType breve = accented;
    int last = top - 1;
    while (last >= first && breve.Row_Is_Empty(last)) {
        last--;
    }
    if (last < first) {
        return false;
    }

    /*
    **	Join the two dots in their lowest row.
    */
    int left = 0;
    while (breve.Get(left, last) == 0) {
        left++;
    }
    int right = breve.Width - 1;
    while (breve.Get(right, last) == 0) {
        right--;
    }
    unsigned char fill = 0;
    for (int x = left; x <= right; x++) {
        if (breve.Get(x, last) == 0) {
            if (fill == 0) {
                fill = breve.Get(x - 1, last);
            }
            breve.At(x, last) = fill;
        }
    }

    Copy_Marks(glyph, plain, breve, first, last, glyph.Top(), top);
    return true;
}

/*
**	i -> dotless i: the stem of i below the x-height (the top of u), capped like I.
*/
static bool Make_Dotless(GlyphType& glyph, GlyphType const& x_height, GlyphType const& capital)
{
    int top = x_height.Top();
    int cap = capital.Top();
    if (top <= 0 || cap < 0 || glyph.Bottom() <= top) {
        return false;
    }

    for (int y = 0; y < top; y++) {
        for (int x = 0; x < glyph.Width; x++) {
            glyph.At(x, y) = 0;
        }
    }
    for (int x = 0; x < glyph.Width; x++) {
        glyph.At(x, top) = capital.Get(x, cap);
    }
    return true;
}

/*
**	I -> dotted I: the dot of i (its rows above the x-height) put on top of I.
*/
static bool Make_Dotted(GlyphType& glyph, GlyphType const& small, GlyphType const& x_height)
{
    int first = small.Top();
    int top = x_height.Top();
    int cap = glyph.Top();
    if (first < 0 || top <= first || cap <= 0) {
        return false;
    }

    /*
    **	Use as much of the dot as fits above the letter, starting from its top.
    */
    int rows = min(top - first, cap);
    int dx = (glyph.Width - small.Width) / 2;
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < small.Width; x++) {
            unsigned char pixel = small.Get(x, first + y);
            int tx = x + dx;
            if (pixel != 0 && tx >= 0 && tx < glyph.Width) {
                glyph.At(tx, cap - rows + y) = pixel;
            }
        }
    }
    return true;
}

/*
**	Packs a glyph into the font format: the rows from the first to the last one in use, two
**	pixels per byte.
*/
static void Pack_Glyph(GlyphType const& glyph, std::vector<unsigned char>& data, int& top, int& lines)
{
    top = max(glyph.Top(), 0);
    lines = (glyph.Top() < 0) ? 0 : glyph.Bottom() - glyph.Top() + 1;
    int bytes_per_row = (glyph.Width + 1) / 2;

    data.assign(bytes_per_row * lines, 0);
    for (int y = 0; y < lines; y++) {
        for (int x = 0; x < glyph.Width; x++) {
            unsigned char pixel = glyph.Get(x, top + y) & 0x0F;
            data[y * bytes_per_row + x / 2] |= (x & 1) ? (pixel << 4) : pixel;
        }
    }
}

/***********************************************************************************************
 * Add_Translation_Glyphs -- Adds the letters the translation needs to a font.                 *
 *                                                                                             *
 *    The Turkish letters that the fonts don't have are made from similar letters of the same  *
 *    font, so they match its style, and stored at their code page 857 positions. The font     *
 *    in the game data isn't changed: a patched copy is made (once per font).                  *
 *                                                                                             *
 * INPUT:   font -- The font, as loaded from the game data.                                    *
 *                                                                                             *
 *          size -- The size of the font's data at that address, in bytes (0 if unknown: the   *
 *                  font is then left unchanged).                                              *
 *                                                                                             *
 * OUTPUT:  The font to use: the patched copy, or the original font if no translation is       *
 *          selected or the font can't be patched.                                             *
 *=============================================================================================*/
void const* Add_Translation_Glyphs(void const* font, int size)
{
    static std::vector<std::pair<void const*, void const*>> _patched;

    if (font == NULL || !Mission_Text_Is_Translated()) {
        return font;
    }
    for (size_t index = 0; index < _patched.size(); index++) {
        if (_patched[index].first == font) {
            return _patched[index].second;
        }
    }

    FontReaderClass reader(font, size);
    if (!reader.Is_Valid() || reader.Count <= CHAR_G_BREVE) {
        return font;
    }

    GlyphType s, S, c, C, c_cedilla, C_cedilla, g, G, u, U, u_umlaut, U_umlaut, i, I;
    if (!reader.Get_Glyph('s', s) || !reader.Get_Glyph('S', S) || !reader.Get_Glyph('c', c)
        || !reader.Get_Glyph('C', C) || !reader.Get_Glyph(0x87, c_cedilla) || !reader.Get_Glyph(0x80, C_cedilla)
        || !reader.Get_Glyph('g', g) || !reader.Get_Glyph('G', G) || !reader.Get_Glyph('u', u)
        || !reader.Get_Glyph('U', U) || !reader.Get_Glyph(0x81, u_umlaut) || !reader.Get_Glyph(0x9A, U_umlaut)
        || !reader.Get_Glyph('i', i) || !reader.Get_Glyph('I', I)) {
        return font;
    }

    struct
    {
        int Char;
        GlyphType Glyph;
        bool Made;
    } added[6];

    added[0].Char = CHAR_S_CEDILLA;
    added[0].Glyph = s;
    added[0].Made = Make_Cedilla(added[0].Glyph, c, c_cedilla);
    added[1].Char = CHAR_CAPITAL_S_CEDILLA;
    added[1].Glyph = S;
    added[1].Made = Make_Cedilla(added[1].Glyph, C, C_cedilla);
    added[2].Char = CHAR_G_BREVE;
    added[2].Glyph = g;
    added[2].Made = Make_Breve(added[2].Glyph, u, u_umlaut);
    added[3].Char = CHAR_CAPITAL_G_BREVE;
    added[3].Glyph = G;
    added[3].Made = Make_Breve(added[3].Glyph, U, U_umlaut);
    added[4].Char = CHAR_DOTLESS_I;
    added[4].Glyph = i;
    added[4].Made = Make_Dotless(added[4].Glyph, u, I);
    added[5].Char = CHAR_CAPITAL_DOTTED_I;
    added[5].Glyph = I;
    added[5].Made = Make_Dotted(added[5].Glyph, i, u);

    /*
    **	Build the patched copy: the original font with the new glyph data appended, and the
    **	offset, width and height entries of the new letters pointing at it.
    */
    std::vector<unsigned char> copy(reader.Data, reader.Data + reader.Size);
    for (int index = 0; index < (int)ARRAY_SIZE(added); index++) {
        if (!added[index].Made) {
            continue;
        }
        std::vector<unsigned char> data;
        int top;
        int lines;
        Pack_Glyph(added[index].Glyph, data, top, lines);
        if (copy.size() + data.size() > 0xFFFF) {
            return font;
        }

        unsigned short offset = htole16((unsigned short)copy.size());
        unsigned short height = htole16((unsigned short)(top | (lines << 8)));
        copy.insert(copy.end(), data.begin(), data.end());
        memcpy(&copy[reader.OffsetBlock + added[index].Char * 2], &offset, sizeof(offset));
        memcpy(&copy[reader.HeightBlock + added[index].Char * 2], &height, sizeof(height));
        copy[reader.WidthBlock + added[index].Char] = (unsigned char)added[index].Glyph.Width;
    }

    unsigned short length = htole16((unsigned short)copy.size());
    memcpy(&copy[0], &length, sizeof(length));

    /*
    **	Fonts stay loaded for the whole game, so the copy is never freed.
    */
    unsigned char* patched = new unsigned char[copy.size()];
    memcpy(patched, &copy[0], copy.size());
    _patched.push_back(std::make_pair(font, (void const*)patched));
    return patched;
}
