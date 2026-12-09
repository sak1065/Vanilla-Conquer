#ifndef SETTINGS_H
#define SETTINGS_H

#include <string>
class INIClass;

class SettingsClass
{
public:
    SettingsClass();

    void Load(INIClass& ini);
    void Save(INIClass& ini);

    struct
    {
        bool RawInput;
        int Sensitivity;
        bool ControllerEnabled;
        int ControllerPointerSpeed;
    } Mouse;

    struct
    {
        int WindowWidth;
        int WindowHeight;
        bool Windowed;
        bool Boxing;
        std::string BoxingAspectRatio;
        int Width;
        int Height;
        int FrameLimit;
        int InterpolationMode;
        bool IntegerScaling; // Scale the game by whole numbers only, with borders around it.
        int GameWidth;       // Size of the game screen during play, in game pixels. 0 keeps the
        int GameHeight;      // original size; a larger size shows more of the battlefield.
        float GameScale;     // Screen points per game pixel during play (1 to 8, 0 = off). Sizes the game
                             // screen from the display or window size so that objects keep this size;
                             // GameWidth and GameHeight take priority when they are set.
        bool HardwareCursor;
        bool DOSMode;
        int ButtonStyle;
        std::string Scaler; // sharp, xbr (smooths the edges of shapes) or an SDL scale quality.
        std::string Driver;
        std::string PixelFormat;
    } Video;

    /*
    ** When to draw health bars over units and buildings.
    */
    enum HealthBarModeType
    {
        HEALTHBARS_SELECTED, // Only for selected objects (original behaviour).
        HEALTHBARS_DAMAGED,  // For selected objects and any object that is not at full strength.
        HEALTHBARS_ALWAYS,   // For every visible object.
    };

    struct
    {
        bool MouseWheelScrolling;
        HealthBarModeType HealthBars;
        bool AlwaysShowPips; // Cargo, ore load and other pips on own and allied objects even when not selected.
    } Options;

    struct
    {
        std::string Language; // Language of the mission texts: English (from the game data) or Turkish.
    } Language;
};

extern SettingsClass Settings;

#endif
