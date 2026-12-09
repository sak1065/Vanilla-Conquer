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

/*
** xBR pixel art scaler, level 2, after Hyllian's xBR shader.
**
** The edge rules, the YUV color difference and the blending follow FFmpeg's vf_xbr.c (LGPL 2.1
** or later; Copyright (c) 2011, 2012 Hyllian/Jararaca, Copyright (c) 2014 Arwa Arif), so the
** output is the same as its xbr filter. This version works on palette indices: the difference
** of any two colors is looked up in a 256x256 table that is filled when the palette changes.
**
** For every source pixel E the 5x5 neighbourhood without its corners is read:
**
**           A1 B1 C1
**        A0  A  B  C C4
**        D0  D  E  F F4
**        G0  G  H  I I4
**           G5 H5 I5
**
** E becomes an N x N block. Each of the four corners of the block is then checked for an edge
** across it, with the same rule turned towards that corner. The rule below is written for the
** bottom right corner (towards I); Rot_X and Rot_Y turn it to the other corners.
*/
#include "xbr.h"

#include <string.h>

/*
** Color blends of a towards b. The channels are blended two at a time (red and blue, then
** green) with unsigned arithmetic, exactly like FFmpeg, so that the colors are identical. The
** alpha byte of the result is set to opaque, as some window systems show transparency.
*/
static inline uint32_t Blend_Half(uint32_t a, uint32_t b)
{
    return (((a & 0x00FEFEFEu) >> 1) + ((b & 0x00FEFEFEu) >> 1)) | 0xFF000000u;
}

template <unsigned M, unsigned S> static inline uint32_t Blend(uint32_t a, uint32_t b)
{
    return (0x00FF00FFu & ((a & 0x00FF00FFu) + ((((b & 0x00FF00FFu) - (a & 0x00FF00FFu)) * M) >> S)))
           | (0x0000FF00u & ((a & 0x0000FF00u) + ((((b & 0x0000FF00u) - (a & 0x0000FF00u)) * M) >> S))) | 0xFF000000u;
}

static inline uint32_t Blend_1_8(uint32_t a, uint32_t b)
{
    return Blend<1, 3>(a, b);
}

static inline uint32_t Blend_1_4(uint32_t a, uint32_t b)
{
    return Blend<1, 2>(a, b);
}

static inline uint32_t Blend_3_4(uint32_t a, uint32_t b)
{
    return Blend<3, 2>(a, b);
}

static inline uint32_t Blend_7_8(uint32_t a, uint32_t b)
{
    return Blend<7, 3>(a, b);
}

/*
** Integer YUV of a color, packed as 0x00YYUUVV, as FFmpeg computes it.
*/
static uint32_t To_YUV(int r, int g, int b)
{
    const int rg = r - g;
    const int bg = b - g;
    int startg = 0;
    if (-bg > startg) {
        startg = -bg;
    }
    if (-rg > startg) {
        startg = -rg;
    }
    const int y = (299 * rg + 1000 * startg + 114 * bg) / 1000 + (g - startg);
    const int u = (-169 * rg + 500 * bg) / 1000 + 128;
    const int v = (500 * rg - 81 * bg) / 1000 + 128;
    return (uint32_t(y) << 16) | (uint32_t(u) << 8) | uint32_t(v);
}

/*
** Where a neighbour at (dx, dy) of the bottom right rule is for corner ROT: 0 is bottom right
** (towards I), 1 top right (C), 2 top left (A) and 3 bottom left (G).
*/
static constexpr int Rot_X(int rot, int dx, int dy)
{
    return rot == 0 ? dx : (rot == 1 ? dy : (rot == 2 ? -dx : -dy));
}

static constexpr int Rot_Y(int rot, int dx, int dy)
{
    return rot == 0 ? dy : (rot == 1 ? -dx : (rot == 2 ? -dy : dx));
}

/*
** Where the output pixel at row i, column j of an N x N block of the bottom right rule is for
** corner ROT.
*/
static constexpr int Cell_Row(int rot, int n, int i, int j)
{
    return rot == 0 ? i : (rot == 1 ? n - 1 - j : (rot == 2 ? n - 1 - i : j));
}

static constexpr int Cell_Col(int rot, int n, int i, int j)
{
    return rot == 0 ? j : (rot == 1 ? i : (rot == 2 ? n - 1 - j : n - 1 - i));
}

/*
** Applies the rule for one corner. w holds the 5x5 neighbourhood of palette indices, row by
** row, with E in the middle. out is the top left pixel of the N x N block of E.
*/
template <int N, int ROT>
static inline void Corner(const uint8_t* w, const uint32_t* colors, const uint16_t* diff, uint32_t* out, int pitch)
{
#define XBR_P(dx, dy) w[(2 + Rot_Y(ROT, dx, dy)) * 5 + 2 + Rot_X(ROT, dx, dy)]
#define XBR_DF(a, b)  unsigned(diff[(unsigned(a) << 8) | (b)])
#define XBR_EQ(a, b)  (XBR_DF(a, b) < 155)
#define XBR_OUT(i, j) out[Cell_Row(ROT, N, i, j) * pitch + Cell_Col(ROT, N, i, j)]

    const uint8_t PE = XBR_P(0, 0);
    const uint8_t PH = XBR_P(0, 1);
    const uint8_t PF = XBR_P(1, 0);
    const uint32_t ce = colors[PE];

    if (ce == colors[PH] || ce == colors[PF]) {
        return;
    }

    const uint8_t PI = XBR_P(1, 1);
    const uint8_t PG = XBR_P(-1, 1);
    const uint8_t PC = XBR_P(1, -1);
    const uint8_t PD = XBR_P(-1, 0);
    const uint8_t PB = XBR_P(0, -1);
    const uint8_t F4 = XBR_P(2, 0);
    const uint8_t I4 = XBR_P(2, 1);
    const uint8_t H5 = XBR_P(0, 2);
    const uint8_t I5 = XBR_P(1, 2);

    /*
    ** e measures the edge along H-F, i the edge along E-I. The corner is blended only when the
    ** H-F edge is the stronger one.
    */
    const unsigned e = XBR_DF(PE, PC) + XBR_DF(PE, PG) + XBR_DF(PI, H5) + XBR_DF(PI, F4) + (XBR_DF(PH, PF) << 2);
    const unsigned i = XBR_DF(PH, PD) + XBR_DF(PH, I5) + XBR_DF(PF, I4) + XBR_DF(PF, PB) + (XBR_DF(PE, PI) << 2);
    if (e > i) {
        return;
    }

    const uint32_t px = XBR_DF(PE, PF) <= XBR_DF(PE, PH) ? colors[PF] : colors[PH];

    bool strong;
    if (N == 3) {
        strong =
            e < i
            && ((!XBR_EQ(PF, PB) && !XBR_EQ(PF, PC)) || (!XBR_EQ(PH, PD) && !XBR_EQ(PH, PG))
                || (XBR_EQ(PE, PI) && ((!XBR_EQ(PF, F4) && !XBR_EQ(PF, I4)) || (!XBR_EQ(PH, H5) && !XBR_EQ(PH, I5))))
                || XBR_EQ(PE, PG) || XBR_EQ(PE, PC));
    } else {
        strong = e < i
                 && ((!XBR_EQ(PF, PB) && !XBR_EQ(PH, PD)) || (XBR_EQ(PE, PI) && !XBR_EQ(PF, I4) && !XBR_EQ(PH, I5))
                     || XBR_EQ(PE, PG) || XBR_EQ(PE, PC));
    }

    if (!strong) {
        XBR_OUT(N - 1, N - 1) = Blend_Half(XBR_OUT(N - 1, N - 1), px);
        return;
    }

    /*
    ** left: the edge is flat and runs towards G. up: it is steep and runs towards C.
    */
    const unsigned ke = XBR_DF(PF, PG);
    const unsigned ki = XBR_DF(PH, PC);
    const bool left = (ke << 1) <= ki && ce != colors[PG] && colors[PD] != colors[PG];
    const bool up = ke >= (ki << 1) && ce != colors[PC] && colors[PB] != colors[PC];

    if (N == 2) {
        if (left && up) {
            XBR_OUT(1, 1) = Blend_7_8(XBR_OUT(1, 1), px);
            XBR_OUT(1, 0) = Blend_1_4(XBR_OUT(1, 0), px);
            XBR_OUT(0, 1) = XBR_OUT(1, 0);
        } else if (left) {
            XBR_OUT(1, 1) = Blend_3_4(XBR_OUT(1, 1), px);
            XBR_OUT(1, 0) = Blend_1_4(XBR_OUT(1, 0), px);
        } else if (up) {
            XBR_OUT(1, 1) = Blend_3_4(XBR_OUT(1, 1), px);
            XBR_OUT(0, 1) = Blend_1_4(XBR_OUT(0, 1), px);
        } else {
            XBR_OUT(1, 1) = Blend_Half(XBR_OUT(1, 1), px);
        }
    } else if (N == 3) {
        if (left && up) {
            XBR_OUT(2, 1) = Blend_3_4(XBR_OUT(2, 1), px);
            XBR_OUT(2, 0) = Blend_1_4(XBR_OUT(2, 0), px);
            XBR_OUT(1, 2) = XBR_OUT(2, 1);
            XBR_OUT(0, 2) = XBR_OUT(2, 0);
            XBR_OUT(2, 2) = px;
        } else if (left) {
            XBR_OUT(2, 1) = Blend_3_4(XBR_OUT(2, 1), px);
            XBR_OUT(1, 2) = Blend_1_4(XBR_OUT(1, 2), px);
            XBR_OUT(2, 0) = Blend_1_4(XBR_OUT(2, 0), px);
            XBR_OUT(2, 2) = px;
        } else if (up) {
            XBR_OUT(1, 2) = Blend_3_4(XBR_OUT(1, 2), px);
            XBR_OUT(2, 1) = Blend_1_4(XBR_OUT(2, 1), px);
            XBR_OUT(0, 2) = Blend_1_4(XBR_OUT(0, 2), px);
            XBR_OUT(2, 2) = px;
        } else {
            XBR_OUT(2, 2) = Blend_7_8(XBR_OUT(2, 2), px);
            XBR_OUT(1, 2) = Blend_1_8(XBR_OUT(1, 2), px);
            XBR_OUT(2, 1) = Blend_1_8(XBR_OUT(2, 1), px);
        }
    } else {
        if (left && up) {
            XBR_OUT(3, 1) = Blend_3_4(XBR_OUT(3, 1), px);
            XBR_OUT(3, 0) = Blend_1_4(XBR_OUT(3, 0), px);
            XBR_OUT(3, 3) = px;
            XBR_OUT(3, 2) = px;
            XBR_OUT(2, 3) = px;
            XBR_OUT(2, 2) = XBR_OUT(3, 0);
            XBR_OUT(0, 3) = XBR_OUT(3, 0);
            XBR_OUT(1, 3) = XBR_OUT(3, 1);
        } else if (left) {
            XBR_OUT(2, 3) = Blend_3_4(XBR_OUT(2, 3), px);
            XBR_OUT(3, 1) = Blend_3_4(XBR_OUT(3, 1), px);
            XBR_OUT(2, 2) = Blend_1_4(XBR_OUT(2, 2), px);
            XBR_OUT(3, 0) = Blend_1_4(XBR_OUT(3, 0), px);
            XBR_OUT(3, 2) = px;
            XBR_OUT(3, 3) = px;
        } else if (up) {
            XBR_OUT(3, 2) = Blend_3_4(XBR_OUT(3, 2), px);
            XBR_OUT(1, 3) = Blend_3_4(XBR_OUT(1, 3), px);
            XBR_OUT(2, 2) = Blend_1_4(XBR_OUT(2, 2), px);
            XBR_OUT(0, 3) = Blend_1_4(XBR_OUT(0, 3), px);
            XBR_OUT(2, 3) = px;
            XBR_OUT(3, 3) = px;
        } else {
            XBR_OUT(2, 3) = Blend_Half(XBR_OUT(2, 3), px);
            XBR_OUT(3, 2) = Blend_Half(XBR_OUT(3, 2), px);
            XBR_OUT(3, 3) = px;
        }
    }

#undef XBR_P
#undef XBR_DF
#undef XBR_EQ
#undef XBR_OUT
}

static inline int Clamp(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

XBRScaler::XBRScaler()
{
    memset(Colors, 0, sizeof(Colors));
    memset(Diff, 0, sizeof(Diff));
}

void XBRScaler::Set_Palette(const uint32_t* colors)
{
    uint32_t yuv[256];

    for (int i = 0; i < 256; i++) {
        Colors[i] = (colors[i] & 0x00FFFFFFu) | 0xFF000000u;
        yuv[i] = To_YUV((Colors[i] >> 16) & 0xFF, (Colors[i] >> 8) & 0xFF, Colors[i] & 0xFF);
    }

    for (int a = 0; a < 256; a++) {
        for (int b = 0; b < 256; b++) {
            const int dy = int((yuv[a] >> 16) & 0xFF) - int((yuv[b] >> 16) & 0xFF);
            const int du = int((yuv[a] >> 8) & 0xFF) - int((yuv[b] >> 8) & 0xFF);
            const int dv = int(yuv[a] & 0xFF) - int(yuv[b] & 0xFF);
            Diff[(a << 8) | b] = uint16_t((dy < 0 ? -dy : dy) + (du < 0 ? -du : du) + (dv < 0 ? -dv : dv));
        }
    }
}

template <int N>
void XBRScaler::Scale_Rows(const uint8_t* src,
                           int src_pitch,
                           int width,
                           int height,
                           uint32_t* dst,
                           int dst_pitch,
                           int first_row,
                           int last_row) const
{
    uint8_t w[25];

    for (int y = first_row; y < last_row; y++) {
        const uint8_t* rows[5];
        for (int k = 0; k < 5; k++) {
            rows[k] = src + (long)Clamp(y + k - 2, 0, height - 1) * src_pitch;
        }

        uint32_t* out = dst + (long)y * N * dst_pitch;

        for (int x = 0; x < width; x++, out += N) {
            int cols[5];
            for (int k = 0; k < 5; k++) {
                cols[k] = Clamp(x + k - 2, 0, width - 1);
            }
            for (int r = 0; r < 5; r++) {
                for (int c = 0; c < 5; c++) {
                    w[r * 5 + c] = rows[r][cols[c]];
                }
            }

            const uint32_t pe = Colors[w[12]];
            for (int i = 0; i < N; i++) {
                for (int j = 0; j < N; j++) {
                    out[i * dst_pitch + j] = pe;
                }
            }

            Corner<N, 0>(w, Colors, Diff, out, dst_pitch);
            Corner<N, 1>(w, Colors, Diff, out, dst_pitch);
            Corner<N, 2>(w, Colors, Diff, out, dst_pitch);
            Corner<N, 3>(w, Colors, Diff, out, dst_pitch);
        }
    }
}

void XBRScaler::Scale(const uint8_t* src,
                      int src_pitch,
                      int width,
                      int height,
                      uint32_t* dst,
                      int dst_pitch,
                      int factor,
                      int first_row,
                      int last_row) const
{
    if (width <= 0 || height <= 0) {
        return;
    }

    first_row = Clamp(first_row, 0, height);
    last_row = Clamp(last_row, first_row, height);

    switch (factor) {
    case 2:
        Scale_Rows<2>(src, src_pitch, width, height, dst, dst_pitch, first_row, last_row);
        break;
    case 3:
        Scale_Rows<3>(src, src_pitch, width, height, dst, dst_pitch, first_row, last_row);
        break;
    case 4:
        Scale_Rows<4>(src, src_pitch, width, height, dst, dst_pitch, first_row, last_row);
        break;
    default:
        break;
    }
}
