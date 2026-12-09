#include "wwstd.h"
#include "settings.h"
#include "ini.h"
#include "miscasm.h"

#include <stdio.h>
#include <stdlib.h>

SettingsClass Settings;

SettingsClass::SettingsClass()
{
    /*
    ** Mouse settings
    */
    Mouse.RawInput = true;
    Mouse.Sensitivity = 100;
    Mouse.ControllerEnabled = false;
    Mouse.ControllerPointerSpeed = 10;
    Options.MouseWheelScrolling = true;
    Options.HealthBars = HEALTHBARS_SELECTED;
    Options.AlwaysShowPips = false;
    Language.Language = "English";

    /*
    ** Video settings
    */
    Video.WindowWidth = 640;
    Video.WindowHeight = 400;
    Video.Windowed = false;
    Video.Width = 0;
    Video.Height = 0;
    Video.Boxing = true;
    Video.BoxingAspectRatio = "16:10";
    Video.FrameLimit = 120;
    Video.InterpolationMode = 2;
    Video.IntegerScaling = false;
    Video.GameWidth = 0;
    Video.GameHeight = 0;
    Video.GameScale = 0.0f;
    Video.HardwareCursor = false;
    Video.DOSMode = false;
    Video.Scaler = "sharp";
    Video.Driver = "default";
    Video.PixelFormat = "default";
}

void SettingsClass::Load(INIClass& ini)
{
    char buf[128];

    /*
    ** Mouse settings
    */
    Mouse.RawInput = ini.Get_Bool("Mouse", "RawInput", Mouse.RawInput);
    Mouse.Sensitivity = ini.Get_Int("Mouse", "Sensitivity", Mouse.Sensitivity);
    Mouse.ControllerEnabled = ini.Get_Bool("Mouse", "ControllerEnabled", Mouse.ControllerEnabled);
    Mouse.ControllerPointerSpeed = ini.Get_Int("Mouse", "ControllerPointerSpeed", Mouse.ControllerPointerSpeed);
    /*
    ** Compatibility with CNCNet configuration for this feature
    */
    Options.MouseWheelScrolling = ini.Get_Bool("Options", "MouseWheelScrolling", Options.MouseWheelScrolling);
    Options.MouseWheelScrolling = ini.Get_Bool("Mouse", "MouseWheelScrolling", Options.MouseWheelScrolling);

    /*
    ** Health bar and pip display.
    */
    ini.Get_String("Options", "HealthBars", "Selected", buf, sizeof(buf));
    if (!stricmp(buf, "Always")) {
        Options.HealthBars = HEALTHBARS_ALWAYS;
    } else if (!stricmp(buf, "Damaged")) {
        Options.HealthBars = HEALTHBARS_DAMAGED;
    } else {
        Options.HealthBars = HEALTHBARS_SELECTED;
    }
    Options.AlwaysShowPips = ini.Get_Bool("Options", "AlwaysShowPips", Options.AlwaysShowPips);
    Language.Language = ini.Get_String("Language", "Language", Language.Language);

    /*
    ** Video settings
    */
    Video.WindowWidth = ini.Get_Int("Video", "WindowWidth", Video.WindowWidth);
    Video.WindowHeight = ini.Get_Int("Video", "WindowHeight", Video.WindowHeight);
    Video.Windowed = ini.Get_Bool("Video", "Windowed", Video.Windowed);
    Video.Boxing = ini.Get_Bool("Video", "Boxing", Video.Boxing);
    Video.BoxingAspectRatio = ini.Get_String("Video", "BoxingAspectRatio", Video.BoxingAspectRatio);
    Video.Width = ini.Get_Int("Video", "Width", Video.Width);
    Video.Height = ini.Get_Int("Video", "Height", Video.Height);
    Video.FrameLimit = ini.Get_Int("Video", "FrameLimit", Video.FrameLimit);
    Video.HardwareCursor = ini.Get_Bool("Video", "HardwareCursor", Video.HardwareCursor);
    Video.DOSMode = ini.Get_Bool("Video", "DOSMode", Video.DOSMode);
    Video.Scaler = ini.Get_String("Video", "Scaler", Video.Scaler);
    Video.IntegerScaling = ini.Get_Bool("Video", "IntegerScaling", Video.IntegerScaling);
    Video.GameWidth = ini.Get_Int("Video", "GameWidth", Video.GameWidth);
    Video.GameHeight = ini.Get_Int("Video", "GameHeight", Video.GameHeight);
    {
        /*
        ** Written as a decimal number, e.g. 1.5. Anything outside 1 to 8 turns it off.
        */
        std::string scale = ini.Get_String("Video", "GameScale", "0");
        float value = (float)strtod(scale.c_str(), NULL);
        Video.GameScale = (value >= 1.0f && value <= 8.0f) ? value : 0.0f;
    }
    Video.Driver = ini.Get_String("Video", "Driver", Video.Driver);
    Video.PixelFormat = ini.Get_String("Video", "PixelFormat", Video.PixelFormat);

    /*
    ** VQA and WSA interpolation mode 0 = scanlines, 1 = vertical doubling, 2 = linear
    */
    Video.InterpolationMode = Bound(ini.Get_Int("Video", "InterpolationMode", Video.InterpolationMode), 0, 2);

    /*
    ** Boxing and raw input require software cursor.
    */
    if (Video.Boxing || Mouse.RawInput || Mouse.ControllerEnabled) {
        Video.HardwareCursor = false;
    }

    ini.Get_String("Video", "ButtonStyle", "Default", buf, sizeof(buf));
    if (!stricmp(buf, "Gold")) {
        Video.ButtonStyle = 1;
    } else if (!stricmp(buf, "Classic") || !stricmp(buf, "DOS")) {
        Video.ButtonStyle = 0;
    } else {
        Video.ButtonStyle = -1;
    }
}

void SettingsClass::Save(INIClass& ini)
{
    /*
    ** Mouse settings
    */
    ini.Put_Bool("Mouse", "RawInput", Mouse.RawInput);
    ini.Put_Int("Mouse", "Sensitivity", Mouse.Sensitivity);
    ini.Put_Bool("Mouse", "ControllerEnabled", Mouse.ControllerEnabled);
    ini.Put_Int("Mouse", "ControllerPointerSpeed", Mouse.ControllerPointerSpeed);
    ini.Put_Bool("Mouse", "MouseWheelScrolling", Options.MouseWheelScrolling);

    /*
    ** Health bar and pip display.
    */
    ini.Put_String("Options",
                   "HealthBars",
                   Options.HealthBars == HEALTHBARS_ALWAYS
                       ? "Always"
                       : (Options.HealthBars == HEALTHBARS_DAMAGED ? "Damaged" : "Selected"));
    ini.Put_Bool("Options", "AlwaysShowPips", Options.AlwaysShowPips);

    ini.Put_String("Language", "Language", Language.Language);

    /*
    ** Video settings
    */
    ini.Put_Int("Video", "WindowWidth", Video.WindowWidth);
    ini.Put_Int("Video", "WindowHeight", Video.WindowHeight);
    ini.Put_Bool("Video", "Windowed", Video.Windowed);
    ini.Put_Bool("Video", "Boxing", Video.Boxing);
    ini.Put_String("Video", "BoxingAspectRatio", Video.BoxingAspectRatio);
    ini.Put_Int("Video", "Width", Video.Width);
    ini.Put_Int("Video", "Height", Video.Height);
    ini.Put_Int("Video", "FrameLimit", Video.FrameLimit);
    ini.Put_Bool("Video", "HardwareCursor", Video.HardwareCursor);
    ini.Put_Bool("Video", "DOSMode", Video.DOSMode);
    ini.Put_String("Video", "Scaler", Video.Scaler);
    ini.Put_Bool("Video", "IntegerScaling", Video.IntegerScaling);
    ini.Put_Int("Video", "GameWidth", Video.GameWidth);
    ini.Put_Int("Video", "GameHeight", Video.GameHeight);
    {
        char scale[32];
        snprintf(scale, sizeof(scale), "%g", Video.GameScale);
        ini.Put_String("Video", "GameScale", scale);
    }
    ini.Put_String("Video", "Driver", Video.Driver);
    ini.Put_String("Video", "PixelFormat", Video.PixelFormat);

    /*
    ** VQA and WSA interpolation mode 0 = scanlines, 1 = vertical doubling, 2 = linear
    */
    ini.Put_Int("Video", "InterpolationMode", Video.InterpolationMode);

    ini.Put_String(
        "Video", "ButtonStyle", Video.ButtonStyle == -1 ? "Default" : (Video.ButtonStyle == 1 ? "Gold" : "Classic"));
}
