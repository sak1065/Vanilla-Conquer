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
#ifndef COMMON_XBR_H
#define COMMON_XBR_H

#include <stdint.h>

/*
** xBR pixel art scaler (Hyllian's xBR, level 2) for 8-bit paletted images.
**
** It scales by 2, 3 or 4 and smooths the edges of sprites and other shapes instead of drawing
** each pixel as a block. The output is 32-bit, one byte per channel with the top byte set to
** 0xFF (opaque alpha), in the channel order of the palette given to Set_Palette (0xFFRRGGBB for
** ARGB8888).
**
** The colors are the same as those of FFmpeg's xbr filter on the same image.
*/
class XBRScaler
{
public:
    XBRScaler();

    /*
    ** Sets the colors of the 256 palette entries, as 0x00RRGGBB values; the top byte is ignored.
    ** Must not be called while Scale is running on another thread.
    */
    void Set_Palette(const uint32_t* colors);

    /*
    ** Scales the rows first_row to last_row - 1 of an 8-bit image of width x height pixels. Each
    ** source row gives factor rows in dst, starting at dst row first_row * factor. Rows outside
    ** the range are only read, so separate row ranges can be scaled on separate threads.
    **
    ** src_pitch is in bytes and dst_pitch in pixels. factor must be 2, 3 or 4.
    */
    void Scale(const uint8_t* src,
               int src_pitch,
               int width,
               int height,
               uint32_t* dst,
               int dst_pitch,
               int factor,
               int first_row,
               int last_row) const;

private:
    template <int N>
    void Scale_Rows(const uint8_t* src,
                    int src_pitch,
                    int width,
                    int height,
                    uint32_t* dst,
                    int dst_pitch,
                    int first_row,
                    int last_row) const;

    uint32_t Colors[256];
    uint16_t Diff[256 * 256]; // Color difference between two palette entries, in YUV.
};

#endif
