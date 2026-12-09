#include "common/xbr.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "testimage.inc"
#include "testpal.inc"

/*
** The test image is an 8-bit BMP of 154x180 pixels, compressed with RLE8 and stored bottom up.
*/
static const int Width = 154;
static const int Height = 180;

static std::vector<uint8_t> Test_Image()
{
    const int size = int(sizeof(image_data));
    int pos = image_data[10] | (image_data[11] << 8) | (image_data[12] << 16) | (image_data[13] << 24);
    int x = 0;
    int y = Height - 1;
    std::vector<uint8_t> image(Width * Height, 0);

    while (pos + 1 < size && y >= 0) {
        const int count = image_data[pos];
        const int value = image_data[pos + 1];
        pos += 2;

        if (count > 0) {
            for (int i = 0; i < count; i++, x++) {
                if (x < Width) {
                    image[y * Width + x] = uint8_t(value);
                }
            }
        } else if (value == 0) {
            x = 0;
            y--;
        } else if (value == 1) {
            break;
        } else if (value == 2) {
            if (pos + 1 >= size) {
                break;
            }
            x += image_data[pos];
            y -= image_data[pos + 1];
            pos += 2;
        } else {
            for (int i = 0; i < value && pos + i < size; i++, x++) {
                if (x < Width && y >= 0) {
                    image[y * Width + x] = image_data[pos + i];
                }
            }
            pos += (value + 1) & ~1;
        }
    }
    return image;
}

static void Test_Palette(uint32_t* colors)
{
    for (int i = 0; i < 256; i++) {
        uint32_t r = uint8_t(test_palette[i * 3]) << 2;
        uint32_t g = uint8_t(test_palette[i * 3 + 1]) << 2;
        uint32_t b = uint8_t(test_palette[i * 3 + 2]) << 2;
        colors[i] = (r << 16) | (g << 8) | b;
    }
}

/*
** Hash of the colors, with the alpha byte taken as 0. Returns 0 if a pixel is not opaque.
*/
static uint32_t Hash(const std::vector<uint32_t>& pixels)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < pixels.size(); i++) {
        if ((pixels[i] >> 24) != 0xFF) {
            return 0;
        }
        const uint32_t color = pixels[i] & 0x00FFFFFFu;
        for (int s = 0; s < 32; s += 8) {
            hash = (hash ^ ((color >> s) & 0xFF)) * 16777619u;
        }
    }
    return hash;
}

/*
** The expected results were checked against FFmpeg's xbr filter on the same image and palette.
*/
static int Test_Known_Output(const XBRScaler& scaler)
{
    static const uint32_t expected[5] = {0, 0, 0x63ccdc54u, 0x564c07a9u, 0xa9b17a4fu};
    std::vector<uint8_t> image = Test_Image();
    int ret = 0;

    for (int n = 2; n <= 4; n++) {
        std::vector<uint32_t> out(Width * n * Height * n, 0xFFFFFFFFu);
        scaler.Scale(image.data(), Width, Width, Height, out.data(), Width * n, n, 0, Height);
        uint32_t hash = Hash(out);
        if (hash != expected[n]) {
            fprintf(stderr, "xBR %dx of the test image gave hash 0x%08x, expected 0x%08x.\n", n, hash, expected[n]);
            ret = 1;
        }
    }
    return ret;
}

/*
** Scaling the rows in separate ranges, as the threads do, must give the same result.
*/
static int Test_Row_Ranges(const XBRScaler& scaler)
{
    std::vector<uint8_t> image = Test_Image();
    int ret = 0;

    for (int n = 2; n <= 4; n++) {
        std::vector<uint32_t> whole(Width * n * Height * n, 0);
        std::vector<uint32_t> parts(whole.size(), 0);
        scaler.Scale(image.data(), Width, Width, Height, whole.data(), Width * n, n, 0, Height);
        for (int first = 0; first < Height; first += 7) {
            scaler.Scale(image.data(), Width, Width, Height, parts.data(), Width * n, n, first, first + 7);
        }
        if (whole != parts) {
            fprintf(stderr, "xBR %dx in row ranges differs from the whole image.\n", n);
            ret = 1;
        }
    }
    return ret;
}

/*
** An image of one color stays that color, and pixels outside the output are not touched.
*/
static int Test_Flat(XBRScaler& scaler)
{
    const int w = 9;
    const int h = 5;
    const int n = 4;
    const int pitch = w * n + 3;
    std::vector<uint8_t> image(w * h, 7);
    std::vector<uint32_t> out(pitch * h * n, 0xDEADBEEFu);
    uint32_t colors[256] = {0};
    colors[7] = 0x00123456u;
    scaler.Set_Palette(colors);

    scaler.Scale(image.data(), w, w, h, out.data(), pitch, n, 0, h);

    for (int y = 0; y < h * n; y++) {
        for (int x = 0; x < pitch; x++) {
            uint32_t wanted = x < w * n ? 0xFF123456u : 0xDEADBEEFu;
            if (out[y * pitch + x] != wanted) {
                fprintf(stderr, "xBR of a flat image: pixel %d,%d is 0x%08x.\n", x, y, out[y * pitch + x]);
                return 1;
            }
        }
    }
    return 0;
}

int main(int argc, char** argv)
{
    int ret = 0;
    XBRScaler* scaler = new XBRScaler();
    uint32_t colors[256];

    Test_Palette(colors);
    scaler->Set_Palette(colors);
    ret |= Test_Known_Output(*scaler);
    ret |= Test_Row_Ranges(*scaler);
    ret |= Test_Flat(*scaler);

    delete scaler;
    return ret;
}
