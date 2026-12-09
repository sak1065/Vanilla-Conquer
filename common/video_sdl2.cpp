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

/***************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D   A S S O C I A T E S   **
 ***************************************************************************
 *                                                                         *
 *                 Project Name : Westwood Win32 Library                   *
 *                                                                         *
 *                    File Name : DDRAW.CPP                                *
 *                                                                         *
 *                   Programmer : Philip W. Gorrow                         *
 *                                                                         *
 *                   Start Date : October 10, 1995                         *
 *                                                                         *
 *                  Last Update : October 10, 1995   []                    *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

/*=========================================================================*/
/* The following PRIVATE functions are in this file:                       */
/*=========================================================================*/

/*= = = = = = = = = = = = = = = = = = = = = = = = = = = = = = = = = = = = =*/

#include "gbuffer.h"
#include "palette.h"
#include "video.h"
#include "wwkeyboard.h"
#include "wwmouse.h"
#include "settings.h"
#include "debugstring.h"
#include "xbr.h"

#include <SDL.h>
#include <algorithm>
#include <string.h>

extern WWKeyboardClass* Keyboard;
static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Palette* palette;
static Uint32 pixel_format;
static SDL_Rect render_dst; // Where the game is drawn, in renderer output pixels.

/*
** Sharp scaling: the game is first scaled up with nearest neighbour to the next whole multiple
** of its size, then scaled to the screen with linear filtering. Every game pixel then has the
** same size and stays sharp at any screen size, without the blur of plain linear scaling.
*/
static bool sharp_scaling;
static SDL_Texture* sharp_texture;
static int sharp_w;
static int sharp_h;
static int max_texture_w;
static int max_texture_h;

/*
** xBR scaling: the shown part of the game frame is scaled by 2, 3 or 4 with the xBR pixel art
** scaler, which smooths the edges of units, buildings and other shapes, and is then scaled to the
** screen with linear filtering. The rows are scaled in bands on several threads. When xBR cannot
** be used, such as when the screen area is not bigger than the game, the sharp scaler is used.
*/
static bool xbr_scaling;
static XBRScaler* xbr_scaler;
static uint32_t xbr_palette[256]; // The current palette as 0x00RRGGBB.
static SDL_Surface* xbr_frame;    // 8-bit copy of the shown frame, with the software cursor on it.
static SDL_Texture* xbr_texture;
static int xbr_texture_w;
static int xbr_texture_h;

static struct
{
    SDL_Thread* Threads[7];
    int Count;
    bool Started;
    SDL_sem* Start;
    SDL_sem* Done;
    SDL_atomic_t NextBand;
    bool Quit;

    /*
    ** The current job.
    */
    const uint8_t* Src;
    int SrcPitch;
    int Width;
    int Height;
    uint32_t* Dst;
    int DstPitch;
    int Factor;
    int BandRows;
    int Bands;
} xbr_pool;

/*
** The part of the screen buffer that is shown, from its top left corner.
*/
static int present_w;
static int present_h;
static int buffer_w; // Size of the screen buffer, from Set_Video_Mode.
static int buffer_h;

static struct
{
    int GameW;
    int GameH;
    bool Clip;
    float ScaleX{1.0f}; // Window coordinates per game pixel.
    float ScaleY{1.0f};
    float OffsetX;      // Where the game starts in window coordinates.
    float OffsetY;
    void* Raw;
    int W;
    int H;
    int HotX;
    int HotY;
    float X;
    float Y;
    SDL_Cursor* Pending;
    SDL_Cursor* Current;
    SDL_Surface* Surface;
} hwcursor;

#define ARRAY_SIZE(x) int(sizeof(x) / sizeof(x[0]))
#define MAKEFORMAT(f)                                                                                                  \
    {                                                                                                                  \
        SDL_PIXELFORMAT_##f, #f                                                                                        \
    }
Uint32 SettingsPixelFormat()
{
    /*
    ** Known good RGB formats for both the surface and texture.
    */
    static struct
    {
        Uint32 format;
        std::string name;
    } formats[] = {
        MAKEFORMAT(ARGB8888),
        MAKEFORMAT(RGBA8888),
        MAKEFORMAT(ABGR8888),
        MAKEFORMAT(BGRA8888),
        MAKEFORMAT(RGB24),
        MAKEFORMAT(BGR24),
        MAKEFORMAT(RGB888),
        MAKEFORMAT(BGR888),
        MAKEFORMAT(RGB555),
        MAKEFORMAT(BGR555),
        MAKEFORMAT(RGB565),
        MAKEFORMAT(BGR565),
    };

    std::string str = Settings.Video.PixelFormat;

    for (auto& c : str) {
        c = toupper(c);
    }

    for (int i = 0; i < ARRAY_SIZE(formats); i++) {
        if (str.compare(formats[i].name) == 0) {
            return formats[i].format;
        }
    }

    return SDL_PIXELFORMAT_UNKNOWN;
}

static void Update_HWCursor();
static void XBR_Release();

static void Update_HWCursor_Settings()
{
    /*
    ** The renderer works in pixels and the mouse in window coordinates. They differ on high DPI
    ** displays, so the game area is computed in pixels and then converted for the mouse.
    */
    int win_w, win_h;
    int out_w, out_h;
    SDL_GetWindowSize(window, &win_w, &win_h);
    if (win_w <= 0 || win_h <= 0) {
        return;
    }
    if (SDL_GetRendererOutputSize(renderer, &out_w, &out_h) != 0 || out_w <= 0 || out_h <= 0) {
        out_w = win_w;
        out_h = win_h;
    }

    /*
    ** Update screen boxing settings.
    */
    float ar = (float)hwcursor.GameW / hwcursor.GameH;
    if (Settings.Video.Boxing) {
        size_t colonPos = Settings.Video.BoxingAspectRatio.find(":");
        std::string arW;
        std::string arH;

        /*
        ** If we don't have a valid string for aspect ratio, default back to 4:3.
        */
        if (colonPos == std::string::npos) {
            arW = "4";
            arH = "3";
        } else {
            size_t arLen = Settings.Video.BoxingAspectRatio.length();
            arW = Settings.Video.BoxingAspectRatio.substr(0, colonPos);
            arH = Settings.Video.BoxingAspectRatio.substr(colonPos + 1, arLen - colonPos);
        }

        ar = std::stof(arW) / std::stof(arH);

        /*
        ** The boxing aspect ratio is the shape of the 640x400 (16:10) screen. A game screen of
        ** another size (the wide view) keeps the same pixel shape.
        */
        ar *= ((float)hwcursor.GameW / hwcursor.GameH) / (16.0f / 10.0f);

        render_dst.w = out_w;
        render_dst.h = render_dst.w / ar;
        if (render_dst.h > out_h) {
            render_dst.h = out_h;
            render_dst.w = render_dst.h * ar;
        }
        render_dst.x = (out_w - render_dst.w) / 2;
        render_dst.y = (out_h - render_dst.h) / 2;
    } else {
        render_dst.w = out_w;
        render_dst.h = out_h;
        render_dst.x = 0;
        render_dst.y = 0;
    }

    /*
    ** Integer scaling draws every game pixel as the same whole number of screen pixels, centered
    ** on the screen. It keeps the aspect ratio of the game, so the boxing aspect ratio is not used.
    */
    if (Settings.Video.IntegerScaling) {
        int factor = std::min(out_w / hwcursor.GameW, out_h / hwcursor.GameH);
        if (factor >= 1) {
            render_dst.w = hwcursor.GameW * factor;
            render_dst.h = hwcursor.GameH * factor;
            render_dst.x = (out_w - render_dst.w) / 2;
            render_dst.y = (out_h - render_dst.h) / 2;
        }
    }

    /*
    ** Update mouse scaling settings from the game area, in window coordinates.
    */
    float to_window_x = win_w / (float)out_w;
    float to_window_y = win_h / (float)out_h;
    hwcursor.OffsetX = render_dst.x * to_window_x;
    hwcursor.OffsetY = render_dst.y * to_window_y;
    hwcursor.ScaleX = std::max(render_dst.w * to_window_x / hwcursor.GameW, 0.01f);
    hwcursor.ScaleY = std::max(render_dst.h * to_window_y / hwcursor.GameH, 0.01f);

    /*
    ** Ensure cursor clip is in the desired state.
    */
    Set_Video_Cursor_Clip(hwcursor.Clip);

    /*
    ** Update visible cursor scaling.
    */
    Update_HWCursor();
}

class SurfaceMonitorClassDummy : public SurfaceMonitorClass
{

public:
    SurfaceMonitorClassDummy()
    {
    }

    virtual void Restore_Surfaces()
    {
    }

    virtual void Set_Surface_Focus(bool in_focus)
    {
    }

    virtual void Release()
    {
    }
};

SurfaceMonitorClassDummy AllSurfacesDummy;           // List of all direct draw surfaces
SurfaceMonitorClass& AllSurfaces = AllSurfacesDummy; // List of all direct draw surfaces

/***********************************************************************************************
 * Set_Video_Mode -- Initializes Direct Draw and sets the required Video Mode                  *
 *                                                                                             *
 * INPUT:           int width           - the width of the video mode in pixels                *
 *                  int height          - the height of the video mode in pixels               *
 *                  int bits_per_pixel  - the number of bits per pixel the video mode supports *
 *                                                                                             *
 * OUTPUT:     none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/26/1995 PWG : Created.                                                                 *
 *=============================================================================================*/
bool Set_Video_Mode(int w, int h, int bits_per_pixel)
{
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
    SDL_ShowCursor(SDL_DISABLE);

    int win_w = w;
    int win_h = h;
    int win_flags = SDL_WINDOW_ALLOW_HIGHDPI;
    Uint32 requested_pixel_format = SettingsPixelFormat();

    if (!Settings.Video.Windowed) {
        /*
        ** Native fullscreen if no proper width and height set.
        */
        if (Settings.Video.Width < w || Settings.Video.Height < h) {
            win_w = Settings.Video.Width = 0;
            win_h = Settings.Video.Height = 0;
            win_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
        } else {
            win_w = Settings.Video.Width;
            win_h = Settings.Video.Height;
            win_flags |= SDL_WINDOW_FULLSCREEN;
        }
    } else if (Settings.Video.WindowWidth > w || Settings.Video.WindowHeight > h) {
        win_w = Settings.Video.WindowWidth;
        win_h = Settings.Video.WindowHeight;
    } else {
        Settings.Video.WindowWidth = win_w;
        Settings.Video.WindowHeight = win_h;
    }

    window =
        SDL_CreateWindow("Vanilla Conquer", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, win_w, win_h, win_flags);
    if (window == nullptr) {
        DBG_ERROR("SDL_CreateWindow failed: %s", SDL_GetError());
        Reset_Video_Mode();
        return false;
    }

    DBG_INFO("Created SDL2 %s window in %dx%d",
             ((win_flags & SDL_WINDOW_FULLSCREEN) ? "fullscreen" : "windowed"),
             win_w,
             win_h);

    pixel_format = SDL_GetWindowPixelFormat(window);
    if (pixel_format == SDL_PIXELFORMAT_UNKNOWN || SDL_BITSPERPIXEL(pixel_format) < 16) {
        DBG_ERROR("SDL2 window pixel format unsupported: %s (%d bpp)",
                  SDL_GetPixelFormatName(pixel_format),
                  SDL_BITSPERPIXEL(pixel_format));
        Reset_Video_Mode();
        return false;
    }

    DBG_INFO("  pixel format: %s (%d bpp)", SDL_GetPixelFormatName(pixel_format), SDL_BITSPERPIXEL(pixel_format));

    DBG_INFO("SDL2 drivers available: (user preference '%s')", Settings.Video.Driver.c_str());
    int renderer_index = -1;
    for (int i = 0; i < SDL_GetNumRenderDrivers(); i++) {
        SDL_RendererInfo info;
        if (SDL_GetRenderDriverInfo(i, &info) == 0) {
            if (Settings.Video.Driver.compare(info.name) == 0) {
                renderer_index = i;
            }

            DBG_INFO(" %s%s", info.name, (i == renderer_index ? " (selected)" : ""));
        }
    }

    renderer = SDL_CreateRenderer(window, renderer_index, SDL_RENDERER_TARGETTEXTURE);
    if (renderer == nullptr) {
        DBG_ERROR("SDL_CreateRenderer failed: %s", SDL_GetError());
        Reset_Video_Mode();
        return false;
    }

    SDL_RendererInfo info;
    if (SDL_GetRendererInfo(renderer, &info) != 0) {
        DBG_ERROR("SDL_GetRendererInfo failed: %s", SDL_GetError());
        Reset_Video_Mode();
        return false;
    }

    DBG_INFO("Initialized SDL2 driver '%s'", info.name);
    DBG_INFO("  flags:");
    if (info.flags & SDL_RENDERER_SOFTWARE) {
        DBG_INFO("    SDL_RENDERER_SOFTWARE");
    }
    if (info.flags & SDL_RENDERER_ACCELERATED) {
        DBG_INFO("    SDL_RENDERER_ACCELERATED");
    }
    if (info.flags & SDL_RENDERER_PRESENTVSYNC) {
        DBG_INFO("    SDL_RENDERER_PRESENT_VSYNC");
    }
    if (info.flags & SDL_RENDERER_TARGETTEXTURE) {
        DBG_INFO("    SDL_RENDERER_TARGETTEXTURE");
    }

    DBG_INFO("  max texture size: %dx%d", info.max_texture_width, info.max_texture_height);
    max_texture_w = info.max_texture_width > 0 ? info.max_texture_width : 4096;
    max_texture_h = info.max_texture_height > 0 ? info.max_texture_height : 4096;

    DBG_INFO("  %d texture formats supported: (user preference '%s')",
             info.num_texture_formats,
             SDL_GetPixelFormatName(requested_pixel_format));

    /*
    ** Pick the first pixel format or the user requested one. It better be RGB.
    */
    pixel_format = SDL_PIXELFORMAT_UNKNOWN;
    for (int i = 0; i < info.num_texture_formats; i++) {
        if ((pixel_format == SDL_PIXELFORMAT_UNKNOWN && i == 0) || info.texture_formats[i] == requested_pixel_format) {
            pixel_format = info.texture_formats[i];
        }
    }

    for (int i = 0; i < info.num_texture_formats; i++) {
        DBG_INFO("    %s%s",
                 SDL_GetPixelFormatName(info.texture_formats[i]),
                 (pixel_format == info.texture_formats[i] ? " (selected)" : ""));
    }

    /*
    ** Set requested scaling algorithm. The sharp scaler draws the game texture with nearest
    ** neighbour and does its own final linear pass. The xBR scaler falls back to it.
    */
    xbr_scaling = (SDL_strcasecmp(Settings.Video.Scaler.c_str(), "xbr") == 0);
    sharp_scaling = xbr_scaling || (SDL_strcasecmp(Settings.Video.Scaler.c_str(), "sharp") == 0);
    const char* scaler = sharp_scaling ? "nearest" : Settings.Video.Scaler.c_str();
    if (xbr_scaling && xbr_scaler == nullptr) {
        xbr_scaler = new XBRScaler();
        xbr_scaler->Set_Palette(xbr_palette);
    }
    if (!SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, scaler, SDL_HINT_OVERRIDE)) {
        DBG_WARN("  scaler '%s' is unsupported", Settings.Video.Scaler.c_str());
    } else {
        DBG_INFO("  scaler set to '%s'", Settings.Video.Scaler.c_str());
    }

    if (palette == nullptr) {
        palette = SDL_AllocPalette(256);
    }

    /*
    ** Set mouse scaling options.
    */
    hwcursor.GameW = w;
    hwcursor.GameH = h;
    hwcursor.X = w / 2;
    hwcursor.Y = h / 2;
    present_w = w;
    present_h = h;
    buffer_w = w;
    buffer_h = h;
    Update_HWCursor_Settings();

    /*
    ** Init gamepad.
    */
    if (Settings.Mouse.ControllerEnabled) {
        SDL_Init(SDL_INIT_GAMECONTROLLER);
        Keyboard->Open_Controller();
    }

    return true;
}

void Toggle_Video_Fullscreen()
{
    Settings.Video.Windowed = !Settings.Video.Windowed;

    if (!Settings.Video.Windowed) {
        if (Settings.Video.Width == 0 || Settings.Video.Height == 0) {
            SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
        } else {
            SDL_SetWindowSize(window, Settings.Video.Width, Settings.Video.Height);
            SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN);
        }
    } else {
        SDL_SetWindowFullscreen(window, 0);
        SDL_SetWindowSize(window, Settings.Video.WindowWidth, Settings.Video.WindowHeight);
    }

    Update_HWCursor_Settings();
}

/*
** The window size can change after the call that changed it, like when switching to fullscreen
** on macOS, so the game area is computed again when the window reports its new size.
*/
void Video_Window_Resized()
{
    if (window && renderer && hwcursor.GameW > 0 && hwcursor.GameH > 0) {
        Update_HWCursor_Settings();
    }
}

bool Video_Supports_Present_Size()
{
    return true;
}

bool Set_Video_Present_Size(int w, int h)
{
    if (w <= 0 || h <= 0 || w > buffer_w || h > buffer_h) {
        return false;
    }

    if (w == present_w && h == present_h) {
        return true;
    }

    /*
    ** The mouse works in the coordinates of the shown part.
    */
    present_w = w;
    present_h = h;
    hwcursor.GameW = w;
    hwcursor.GameH = h;
    hwcursor.X = std::min(hwcursor.X, (float)(w - 1));
    hwcursor.Y = std::min(hwcursor.Y, (float)(h - 1));

    if (window && renderer) {
        Update_HWCursor_Settings();
    }
    return true;
}

bool Get_Video_Display_Size(int& w, int& h)
{
    /*
    ** Same choice of window size as Set_Video_Mode makes.
    */
    if (Settings.Video.Windowed) {
        w = Settings.Video.WindowWidth;
        h = Settings.Video.WindowHeight;
    } else if (Settings.Video.Width > 0 && Settings.Video.Height > 0) {
        w = Settings.Video.Width;
        h = Settings.Video.Height;
    } else {
        SDL_DisplayMode mode;
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
            return false;
        }
        int result = SDL_GetDesktopDisplayMode(0, &mode);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        if (result != 0) {
            return false;
        }
        w = mode.w;
        h = mode.h;
    }
    return w > 0 && h > 0;
}

void Get_Video_Scale(float& x, float& y)
{
    x = hwcursor.ScaleX;
    y = hwcursor.ScaleY;
}

void Set_Video_Cursor_Clip(bool clipped)
{
    hwcursor.Clip = clipped;

    if (window) {
        int relative;

        if (Settings.Video.Windowed) {
            SDL_SetWindowGrab(window, hwcursor.Clip ? SDL_TRUE : SDL_FALSE);
            relative = SDL_SetRelativeMouseMode(
                Settings.Mouse.ControllerEnabled || (Settings.Mouse.RawInput && hwcursor.Clip) ? SDL_TRUE : SDL_FALSE);

            /*
            ** When grabbing with raw input, move in-game cursor where the real cursor was and vice versa.
            */
            if (Settings.Mouse.RawInput) {
                if (hwcursor.Clip) {
                    int x, y;
                    SDL_GetMouseState(&x, &y);
                    Video_Window_To_Game(x, y);
                    hwcursor.X = x;
                    hwcursor.Y = y;
                } else {
                    SDL_WarpMouseInWindow(window,
                                          hwcursor.X * hwcursor.ScaleX + hwcursor.OffsetX,
                                          hwcursor.Y * hwcursor.ScaleY + hwcursor.OffsetY);
                }
            }
        } else {
            SDL_SetWindowGrab(window, SDL_TRUE);
            relative = SDL_SetRelativeMouseMode(Settings.Mouse.RawInput ? SDL_TRUE : SDL_FALSE);
        }

        if (relative < 0) {
            DBG_ERROR("Raw input not supported, disabling.");
            Settings.Mouse.RawInput = false;
        }
    }
}

void Move_Video_Mouse(float xrel, float yrel)
{
    if (Keyboard->Is_Gamepad_Active() || hwcursor.Clip || !Settings.Video.Windowed) {
        hwcursor.X += xrel * (Settings.Mouse.Sensitivity / 100.0f);
        hwcursor.Y += yrel * (Settings.Mouse.Sensitivity / 100.0f);
    }

    if (hwcursor.X >= hwcursor.GameW) {
        hwcursor.X = hwcursor.GameW - 1;
    } else if (hwcursor.X < 0) {
        hwcursor.X = 0;
    }

    if (hwcursor.Y >= hwcursor.GameH) {
        hwcursor.Y = hwcursor.GameH - 1;
    } else if (hwcursor.Y < 0) {
        hwcursor.Y = 0;
    }
}

void Video_Window_To_Game(int& x, int& y)
{
    x = (int)((x - hwcursor.OffsetX) / hwcursor.ScaleX);
    y = (int)((y - hwcursor.OffsetY) / hwcursor.ScaleY);

    /*
    ** The window can have borders around the game, keep the position inside the game.
    */
    x = std::max(0, std::min(x, hwcursor.GameW - 1));
    y = std::max(0, std::min(y, hwcursor.GameH - 1));
}

void Get_Video_Mouse(int& x, int& y)
{
    if (Keyboard->Is_Gamepad_Active() || (Settings.Mouse.RawInput && (hwcursor.Clip || !Settings.Video.Windowed))) {
        x = hwcursor.X;
        y = hwcursor.Y;
    } else {
        SDL_GetMouseState(&x, &y);
        Video_Window_To_Game(x, y);
    }
}

/***********************************************************************************************
 * Reset_Video_Mode -- Resets video mode and deletes Direct Draw Object                        *
 *                                                                                             *
 * INPUT:		none                                                                            *
 *                                                                                             *
 * OUTPUT:     none                                                                            *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/26/1995 PWG : Created.                                                                 *
 *=============================================================================================*/
void Reset_Video_Mode(void)
{
    if (hwcursor.Pending) {
        SDL_FreeCursor(hwcursor.Pending);
        hwcursor.Pending = nullptr;
    }

    if (hwcursor.Current) {
        SDL_FreeCursor(hwcursor.Current);
        hwcursor.Current = nullptr;
    }

    if (hwcursor.Surface) {
        SDL_FreeSurface(hwcursor.Surface);
        hwcursor.Surface = nullptr;
    }

    if (sharp_texture) {
        SDL_DestroyTexture(sharp_texture);
        sharp_texture = nullptr;
    }

    XBR_Release();

    SDL_DestroyRenderer(renderer);
    renderer = nullptr;

    SDL_FreePalette(palette);
    palette = nullptr;

    SDL_DestroyWindow(window);
    window = nullptr;

    Keyboard->Close_Controller();
}

static void Update_HWCursor()
{
    float scale_x = 1.0f;
    float scale_y = 1.0f;
    int scaled_w = hwcursor.W;
    int scaled_h = hwcursor.H;

    /*
    ** Pre-scale cursor *only* if we are not emulating a hw cursor.
    */
    if (Settings.Video.HardwareCursor) {
        scale_x = hwcursor.ScaleX;
        scale_y = hwcursor.ScaleY;
        scaled_w *= scale_x;
        scaled_h *= scale_y;
    }

    /*
    ** Allocate or reallocate surface if it has the wrong size.
    */
    if (hwcursor.Surface == nullptr || hwcursor.Surface->w != scaled_w || hwcursor.Surface->h != scaled_h) {
        if (hwcursor.Surface) {
            SDL_FreeSurface(hwcursor.Surface);
        }

        /*
        ** Real HW cursor needs to be scaled up. Emulated can use original cursor data.
        */
        if (Settings.Video.HardwareCursor) {
            hwcursor.Surface = SDL_CreateRGBSurfaceWithFormat(0, scaled_w, scaled_h, 8, SDL_PIXELFORMAT_INDEX8);
        } else {
            hwcursor.Surface =
                SDL_CreateRGBSurfaceFrom(hwcursor.Raw, hwcursor.W, hwcursor.H, 8, hwcursor.W, 0, 0, 0, 0);
        }

        SDL_SetSurfacePalette(hwcursor.Surface, palette);
        SDL_SetColorKey(hwcursor.Surface, SDL_TRUE, 0);
    }

    /*
    ** Prepare HW cursor by scaling up and creating the SDL version.
    */
    if (Settings.Video.HardwareCursor) {
        uint8_t* src = (uint8_t*)hwcursor.Raw;
        uint8_t* dst = (uint8_t*)hwcursor.Surface->pixels;
        int src_pitch = hwcursor.W;
        int dst_pitch = hwcursor.Surface->pitch;

        for (int y = 0; y < scaled_h; y++) {
            for (int x = 0; x < scaled_w; x++) {
                dst[dst_pitch * y + x] = src[src_pitch * (int)(y / scale_y) + (int)(x / scale_x)];
            }
        }

        if (hwcursor.Pending) {
            SDL_FreeCursor(hwcursor.Pending);
        }

        /*
        ** Queue new cursor to be set during frame flip.
        */
        hwcursor.Pending =
            SDL_CreateColorCursor(hwcursor.Surface, hwcursor.HotX * hwcursor.ScaleX, hwcursor.HotY * hwcursor.ScaleY);
    }
}

void Set_Video_Cursor(void* cursor, int w, int h, int hotx, int hoty)
{
    hwcursor.Raw = cursor;
    hwcursor.W = w;
    hwcursor.H = h;
    hwcursor.HotX = hotx;
    hwcursor.HotY = hoty;

    Update_HWCursor();
}

/***********************************************************************************************
 * Get_Free_Video_Memory -- returns amount of free video memory                                *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing                                                                           *
 *                                                                                             *
 * OUTPUT:   bytes of available video RAM                                                      *
 *                                                                                             *
 * WARNINGS: None                                                                              *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *    11/29/95 12:52PM ST : Created                                                            *
 *=============================================================================================*/
unsigned int Get_Free_Video_Memory(void)
{
    return 1000000000;
}

/***********************************************************************************************
 * Get_Video_Hardware_Caps -- returns bitmask of direct draw video hardware support            *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing                                                                           *
 *                                                                                             *
 * OUTPUT:   hardware flags                                                                    *
 *                                                                                             *
 * WARNINGS: Must call Set_Video_Mode 1st to create the direct draw object                     *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *    1/12/96 9:14AM ST : Created                                                              *
 *=============================================================================================*/
unsigned Get_Video_Hardware_Capabilities(void)
{
    return VIDEO_BLITTER;
}

/***********************************************************************************************
 * Wait_Vert_Blank -- Waits for the start (leading edge) of a vertical blank                   *
 *                                                                                             *
 * INPUT:                                                                                      *
 *                                                                                             *
 * OUTPUT:                                                                                     *
 *                                                                                             *
 * WARNINGS:                                                                                   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *=============================================================================================*/
void Wait_Vert_Blank(void)
{
}

/***********************************************************************************************
 * Set_Palette -- set a direct draw palette                                                    *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    ptr to 768 rgb palette bytes                                                      *
 *                                                                                             *
 * OUTPUT:   Nothing                                                                           *
 *                                                                                             *
 * WARNINGS: None                                                                              *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *    10/11/95 3:33PM ST : Created                                                             *
 *=============================================================================================*/
void Set_DD_Palette(void* rpalette)
{
    SDL_Color colors[256];

    unsigned char* rcolors = (unsigned char*)rpalette;
    for (int i = 0; i < 256; i++) {
        colors[i].r = (unsigned char)rcolors[i * 3] << 2;
        colors[i].g = (unsigned char)rcolors[i * 3 + 1] << 2;
        colors[i].b = (unsigned char)rcolors[i * 3 + 2] << 2;
        colors[i].a = 0xFF;
    }

    /*
    ** First color is transparent. This needs to be set so that hardware cursor has transparent
    ** surroundings when converting from 8-bit to 32-bit.
    */
    colors[0].a = 0;

    SDL_SetPaletteColors(palette, colors, 0, 256);

    for (int i = 0; i < 256; i++) {
        xbr_palette[i] = (uint32_t(colors[i].r) << 16) | (uint32_t(colors[i].g) << 8) | colors[i].b;
    }
    if (xbr_scaler) {
        xbr_scaler->Set_Palette(xbr_palette);
    }

    /*
    ** Cursor needs to be updated when palette changes.
    */
    Update_HWCursor();
}

/***********************************************************************************************
 * Wait_Blit -- waits for the DirectDraw blitter to become idle                                *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing                                                                           *
 *                                                                                             *
 * OUTPUT:   Nothing                                                                           *
 *                                                                                             *
 * WARNINGS: None                                                                              *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07-25-95 03:53pm ST : Created                                                             *
 *=============================================================================================*/

void Wait_Blit(void)
{
}

/***********************************************************************************************
 * SMC::SurfaceMonitorClass -- constructor for surface monitor class                           *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing                                                                           *
 *                                                                                             *
 * OUTPUT:   Nothing                                                                           *
 *                                                                                             *
 * WARNINGS: None                                                                              *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *    11/3/95 3:23PM ST : Created                                                              *
 *=============================================================================================*/

SurfaceMonitorClass::SurfaceMonitorClass()
{
    SurfacesRestored = false;
}

/*
** Scales bands of rows of the current xBR job until none is left. Runs on the main thread and on
** the worker threads at the same time.
*/
static void XBR_Scale_Bands()
{
    for (;;) {
        int band = SDL_AtomicAdd(&xbr_pool.NextBand, 1);
        if (band >= xbr_pool.Bands) {
            break;
        }

        int first_row = band * xbr_pool.BandRows;
        xbr_scaler->Scale(xbr_pool.Src,
                          xbr_pool.SrcPitch,
                          xbr_pool.Width,
                          xbr_pool.Height,
                          xbr_pool.Dst,
                          xbr_pool.DstPitch,
                          xbr_pool.Factor,
                          first_row,
                          std::min(first_row + xbr_pool.BandRows, xbr_pool.Height));
    }
}

static int SDLCALL XBR_Worker(void*)
{
    for (;;) {
        SDL_SemWait(xbr_pool.Start);
        if (xbr_pool.Quit) {
            return 0;
        }
        XBR_Scale_Bands();
        SDL_SemPost(xbr_pool.Done);
    }
}

static void XBR_Start_Threads()
{
    xbr_pool.Started = true;
    xbr_pool.Count = 0;
    xbr_pool.Quit = false;
    xbr_pool.Start = SDL_CreateSemaphore(0);
    xbr_pool.Done = SDL_CreateSemaphore(0);
    if (xbr_pool.Start == nullptr || xbr_pool.Done == nullptr) {
        return;
    }

    int wanted = std::min(SDL_GetCPUCount() - 1, ARRAY_SIZE(xbr_pool.Threads));
    for (int i = 0; i < wanted; i++) {
        SDL_Thread* thread = SDL_CreateThread(XBR_Worker, "xBR", nullptr);
        if (thread == nullptr) {
            break;
        }
        xbr_pool.Threads[xbr_pool.Count++] = thread;
    }
    DBG_INFO("xBR scaler uses %d threads", xbr_pool.Count + 1);
}

static void XBR_Release()
{
    if (xbr_pool.Started) {
        xbr_pool.Quit = true;
        for (int i = 0; i < xbr_pool.Count; i++) {
            SDL_SemPost(xbr_pool.Start);
        }
        for (int i = 0; i < xbr_pool.Count; i++) {
            SDL_WaitThread(xbr_pool.Threads[i], nullptr);
        }
        if (xbr_pool.Start) {
            SDL_DestroySemaphore(xbr_pool.Start);
        }
        if (xbr_pool.Done) {
            SDL_DestroySemaphore(xbr_pool.Done);
        }
        xbr_pool.Start = nullptr;
        xbr_pool.Done = nullptr;
        xbr_pool.Count = 0;
        xbr_pool.Started = false;
    }

    if (xbr_texture) {
        SDL_DestroyTexture(xbr_texture);
        xbr_texture = nullptr;
    }

    if (xbr_frame) {
        SDL_FreeSurface(xbr_frame);
        xbr_frame = nullptr;
    }

    delete xbr_scaler;
    xbr_scaler = nullptr;
}

/***********************************************************************************************
 * Render_XBR_Frame -- Draws the game frame to the screen with the xBR scaler.                 *
 *                                                                                             *
 *    The shown part of the 8-bit game frame is copied and the software cursor is drawn on     *
 *    the copy. The copy is scaled with xBR by the smallest factor from 2 to 4 that is at      *
 *    least as big as the screen area, into a texture that is then scaled to the screen with   *
 *    linear filtering.                                                                        *
 *                                                                                             *
 * INPUT:   frame -- The 8-bit game frame.                                                     *
 *                                                                                             *
 * OUTPUT:  true if the frame was drawn, false if it must be drawn the usual way.              *
 *=============================================================================================*/
static bool Render_XBR_Frame(SDL_Surface* frame)
{
    if (!xbr_scaling || xbr_scaler == nullptr || renderer == nullptr) {
        return false;
    }

    int w = frame->w;
    int h = frame->h;
    if (present_w > 0 && present_h > 0) {
        w = std::min(w, present_w);
        h = std::min(h, present_h);
    }

    /*
    ** Smoothing needs more screen pixels than game pixels.
    */
    if (w <= 0 || h <= 0 || (render_dst.w <= w && render_dst.h <= h)) {
        return false;
    }

    int factor = std::max((render_dst.w + w - 1) / w, (render_dst.h + h - 1) / h);
    factor = std::min(std::max(factor, 2), 4);
    while (factor > 2 && (w * factor > max_texture_w || h * factor > max_texture_h)) {
        factor--;
    }
    if (w * factor > max_texture_w || h * factor > max_texture_h) {
        return false;
    }

    if (xbr_frame == nullptr || xbr_frame->w != w || xbr_frame->h != h) {
        if (xbr_frame) {
            SDL_FreeSurface(xbr_frame);
        }
        xbr_frame = SDL_CreateRGBSurfaceWithFormat(0, w, h, 8, SDL_PIXELFORMAT_INDEX8);
        if (xbr_frame == nullptr) {
            DBG_WARN("xBR scaler disabled, SDL_CreateRGBSurfaceWithFormat failed: %s", SDL_GetError());
            xbr_scaling = false;
            return false;
        }
        SDL_SetSurfacePalette(xbr_frame, palette);
    }

    if (xbr_texture == nullptr || xbr_texture_w != w * factor || xbr_texture_h != h * factor) {
        if (xbr_texture) {
            SDL_DestroyTexture(xbr_texture);
        }

        /*
        ** The scale mode of a texture is taken from the hint when it is created.
        */
        SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, "linear", SDL_HINT_OVERRIDE);
        xbr_texture =
            SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w * factor, h * factor);
        SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, "nearest", SDL_HINT_OVERRIDE);
        xbr_texture_w = w * factor;
        xbr_texture_h = h * factor;

        if (xbr_texture == nullptr) {
            DBG_WARN("xBR scaler disabled, SDL_CreateTexture failed: %s", SDL_GetError());
            xbr_scaling = false;
            return false;
        }

        /*
        ** The scaler output is opaque, so the texture is drawn without blending.
        */
        SDL_SetTextureBlendMode(xbr_texture, SDL_BLENDMODE_NONE);
    }

    for (int y = 0; y < h; y++) {
        memcpy((uint8_t*)xbr_frame->pixels + y * xbr_frame->pitch, (uint8_t*)frame->pixels + y * frame->pitch, w);
    }

    if (!Settings.Video.HardwareCursor && !Get_Mouse_State() && hwcursor.Surface != nullptr) {
        int x, y;
        Get_Video_Mouse(x, y);
        SDL_Rect dst = {x - hwcursor.HotX, y - hwcursor.HotY, hwcursor.Surface->w, hwcursor.Surface->h};
        SDL_BlitSurface(hwcursor.Surface, nullptr, xbr_frame, &dst);
    }

    void* pixels;
    int pitch;
    if (SDL_LockTexture(xbr_texture, nullptr, &pixels, &pitch) != 0) {
        return false;
    }

    if (!xbr_pool.Started) {
        XBR_Start_Threads();
    }

    xbr_pool.Src = (const uint8_t*)xbr_frame->pixels;
    xbr_pool.SrcPitch = xbr_frame->pitch;
    xbr_pool.Width = w;
    xbr_pool.Height = h;
    xbr_pool.Dst = (uint32_t*)pixels;
    xbr_pool.DstPitch = pitch / 4;
    xbr_pool.Factor = factor;
    xbr_pool.BandRows = std::max(8, h / ((xbr_pool.Count + 1) * 4));
    xbr_pool.Bands = (h + xbr_pool.BandRows - 1) / xbr_pool.BandRows;
    SDL_AtomicSet(&xbr_pool.NextBand, 0);

    for (int i = 0; i < xbr_pool.Count; i++) {
        SDL_SemPost(xbr_pool.Start);
    }
    XBR_Scale_Bands();
    for (int i = 0; i < xbr_pool.Count; i++) {
        SDL_SemWait(xbr_pool.Done);
    }

    SDL_UnlockTexture(xbr_texture);

    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, xbr_texture, nullptr, &render_dst);
    return true;
}

/***********************************************************************************************
 * Render_Game_Texture -- Draws the game texture to the screen.                                *
 *                                                                                             *
 *    With the sharp scaler the texture is first scaled up with nearest neighbour into a       *
 *    texture that is a whole multiple of the game size and at least as big as the screen      *
 *    area, which is then scaled to the screen with linear filtering. When the screen area is  *
 *    already a whole multiple, nearest neighbour alone gives the same result.                 *
 *                                                                                             *
 * INPUT:   texture  -- The texture holding the game frame.                                    *
 *                                                                                             *
 *          w, h     -- The size of the game frame.                                            *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *=============================================================================================*/
static void Render_Game_Texture(SDL_Texture* texture, int w, int h)
{
    SDL_Texture* source = texture;

    /*
    ** Only the shown part of the screen buffer is drawn.
    */
    if (present_w > 0 && present_h > 0) {
        w = std::min(w, present_w);
        h = std::min(h, present_h);
    }
    SDL_Rect src = {0, 0, w, h};

    if (sharp_scaling && w > 0 && h > 0) {
        int factor_x = std::max(1, (render_dst.w + w - 1) / w);
        int factor_y = std::max(1, (render_dst.h + h - 1) / h);
        while (factor_x > 1 && w * factor_x > max_texture_w) {
            factor_x--;
        }
        while (factor_y > 1 && h * factor_y > max_texture_h) {
            factor_y--;
        }

        if (render_dst.w != w * factor_x || render_dst.h != h * factor_y) {
            int target_w = w * factor_x;
            int target_h = h * factor_y;

            if (sharp_texture == nullptr || sharp_w != target_w || sharp_h != target_h) {
                if (sharp_texture) {
                    SDL_DestroyTexture(sharp_texture);
                }

                /*
                ** The scale mode of a texture is taken from the hint when it is created.
                */
                SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, "linear", SDL_HINT_OVERRIDE);
                sharp_texture =
                    SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, target_w, target_h);
                SDL_SetHintWithPriority(SDL_HINT_RENDER_SCALE_QUALITY, "nearest", SDL_HINT_OVERRIDE);
                sharp_w = target_w;
                sharp_h = target_h;

                if (sharp_texture == nullptr) {
                    DBG_WARN("Sharp scaler disabled, SDL_CreateTexture failed: %s", SDL_GetError());
                    sharp_scaling = false;
                }
            }

            if (sharp_texture && SDL_SetRenderTarget(renderer, sharp_texture) == 0) {
                SDL_RenderCopy(renderer, texture, &src, NULL);
                SDL_SetRenderTarget(renderer, NULL);
                source = sharp_texture;
            }
        }
    }

    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer, source, (source == texture) ? &src : NULL, &render_dst);
}

#ifdef VC_DEV_TOOLS
/***********************************************************************************************
 * Dev_Capture_Frame -- Development aid that saves the screen to files.                        *
 *                                                                                             *
 *    When the VC_CAPTURE_DIR environment variable is set, the game frame and the scaled       *
 *    screen are saved as BMP files in that folder every VC_CAPTURE_INTERVAL seconds (5 by     *
 *    default). Only built when VC_DEV_TOOLS is defined.                                       *
 *                                                                                             *
 * INPUT:   game  -- The game frame, before scaling.                                           *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *=============================================================================================*/
static void Dev_Capture_Frame(SDL_Surface* game)
{
    static const char* dir = getenv("VC_CAPTURE_DIR");
    static int interval = getenv("VC_CAPTURE_INTERVAL") ? atoi(getenv("VC_CAPTURE_INTERVAL")) : 5;
    static Uint32 next_time = 0;
    static int count = 0;

    if (dir == nullptr || SDL_GetTicks() < next_time) {
        return;
    }
    next_time = SDL_GetTicks() + std::max(interval, 1) * 1000;

    char path[1024];
    snprintf(path, sizeof(path), "%s/game_%04d.bmp", dir, count);
    SDL_SaveBMP(game, path);

    int w, h;
    if (SDL_GetRendererOutputSize(renderer, &w, &h) == 0) {
        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
        if (shot != nullptr) {
            if (SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch) == 0) {
                snprintf(path, sizeof(path), "%s/screen_%04d.bmp", dir, count);
                SDL_SaveBMP(shot, path);
            }
            SDL_FreeSurface(shot);
        }
    }
    count++;
}
#endif

/*
** VideoSurfaceDDraw
*/
class VideoSurfaceSDL2;
static VideoSurfaceSDL2* frontSurface = nullptr;

class VideoSurfaceSDL2 : public VideoSurface
{
public:
    VideoSurfaceSDL2(int w, int h, GBC_Enum flags)
        : flags(flags)
        , windowSurface(nullptr)
        , texture(nullptr)
    {
        surface = SDL_CreateRGBSurface(0, w, h, 8, 0, 0, 0, 0);
        SDL_SetSurfacePalette(surface, palette);

        if (flags & GBC_VISIBLE) {
            windowSurface = SDL_CreateRGBSurfaceWithFormat(0, w, h, SDL_BITSPERPIXEL(pixel_format), pixel_format);
            texture = SDL_CreateTexture(renderer, windowSurface->format->format, SDL_TEXTUREACCESS_STREAMING, w, h);
            frontSurface = this;
        }
    }

    virtual ~VideoSurfaceSDL2()
    {
        if (frontSurface == this) {
            frontSurface = nullptr;
        }

        SDL_FreeSurface(surface);

        if (texture) {
            SDL_DestroyTexture(texture);
        }

        if (windowSurface) {
            SDL_FreeSurface(windowSurface);
        }
    }

    virtual void* GetData() const
    {
        return surface->pixels;
    }
    virtual int GetPitch() const
    {
        return surface->pitch;
    }
    virtual bool IsAllocated() const
    {
        return false;
    }

    virtual void AddAttachedSurface(VideoSurface* surface)
    {
    }

    virtual bool IsReadyToBlit()
    {
        return true;
    }

    virtual bool LockWait()
    {
        return (SDL_LockSurface(surface) == 0);
    }

    virtual bool Unlock()
    {
        SDL_UnlockSurface(surface);
        return true;
    }

    virtual void Blt(const Rect& destRect, VideoSurface* src, const Rect& srcRect, bool mask)
    {
        SDL_BlitSurface(((VideoSurfaceSDL2*)src)->surface, (SDL_Rect*)(&srcRect), surface, (SDL_Rect*)&destRect);
    }

    virtual void FillRect(const Rect& rect, unsigned char color)
    {
        SDL_Rect rectSDL = {rect.X, rect.Y, rect.Width + 1, rect.Height + 1};
        SDL_FillRect(surface, &rectSDL, color);
    }

    void RenderSurface()
    {
        /*
        ** The xBR scaler draws the frame itself, with the software cursor on it.
        */
        const bool drawn = Render_XBR_Frame(surface);

        if (!drawn) {
            SDL_BlitSurface(surface, NULL, windowSurface, NULL);
        }

        if (Settings.Video.HardwareCursor) {
            /*
            ** Swap cursor before a frame is drawn. This reduces flickering when it's done only once per frame.
            */
            if (hwcursor.Pending) {
                SDL_SetCursor(hwcursor.Pending);

                if (hwcursor.Current) {
                    SDL_FreeCursor(hwcursor.Current);
                }

                hwcursor.Current = hwcursor.Pending;
                hwcursor.Pending = nullptr;
            }

            /*
            ** Update hardware cursor visibility.
            */
            SDL_ShowCursor(!Get_Mouse_State());
        } else if (!drawn && !Get_Mouse_State() && hwcursor.Surface != nullptr) {
            /*
            ** Draw software emulated cursor.
            */
            int x, y;
            SDL_Rect dst;

            Get_Video_Mouse(x, y);

            dst.x = x - hwcursor.HotX;
            dst.y = y - hwcursor.HotY;
            dst.w = hwcursor.Surface->w;
            dst.h = hwcursor.Surface->h;

            SDL_BlitSurface(hwcursor.Surface, nullptr, windowSurface, &dst);
        }

        if (!drawn) {
            SDL_UpdateTexture(texture, NULL, windowSurface->pixels, windowSurface->pitch);
            Render_Game_Texture(texture, windowSurface->w, windowSurface->h);
        }
#ifdef VC_DEV_TOOLS
        Dev_Capture_Frame(drawn ? xbr_frame : windowSurface);
#endif
        SDL_RenderPresent(renderer);
    }

private:
    SDL_Surface* surface;
    SDL_Surface* windowSurface;
    SDL_Texture* texture;
    GBC_Enum flags;
};

void Video_Render_Frame()
{
    if (frontSurface) {
        frontSurface->RenderSurface();
    }
}

/*
** Video
*/

Video::Video()
{
}

Video::~Video()
{
}

Video& Video::Shared()
{
    static Video video;
    return video;
}

VideoSurface* Video::CreateSurface(int w, int h, GBC_Enum flags)
{
    return new VideoSurfaceSDL2(w, h, flags);
}
