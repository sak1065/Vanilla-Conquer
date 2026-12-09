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

#ifndef MISSIONTEXT_H
#define MISSIONTEXT_H

/*
**	Translated mission texts.
**
**	The mission briefings (MISSION.INI) and the messages shown during missions (TUTORIAL.INI)
**	come from the game data, in English. With [Language] Language=Turkish in the setup INI they
**	are read from lang/mission_tr.ini and lang/tutorial_tr.ini instead, for every entry that
**	these files contain. The files are UTF-8; the text is converted to the 8-bit character set
**	of the game fonts (code page 857 for the Turkish letters), and the Turkish letters that the
**	fonts lack are added to them.
*/
bool Mission_Text_Is_Translated(void);
bool Get_Translated_Briefing(char const* scenario, char* buffer, int size);
void Translate_Tutorial_Text(char const* text[], int count);
void const* Add_Translation_Glyphs(void const* font, int size);

#endif
