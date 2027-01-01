#pragma once
#include <xtl.h>

/*---------------------------------------------------------------------------
    XbCraft - font.h
    Proportional, anti-aliased text from a baked glyph atlas, after
    eos_font.cpp from the EOS loader.

    The atlas holds several sizes.  Font_Load picks the closest one, and
    draws it 1:1 when it is close enough, so text stays sharp at 480p and
    720p.  tools\font\bakefont.py builds font_data.h.

    Font_Load may be called at any time after Render_Init, but not between
    BeginFrame and EndFrame.
---------------------------------------------------------------------------*/

typedef struct Font_s Font;

/* uHeightPx is the height of a capital letter.  pszPath is not used.       */
Font* Font_Load(const char* pszPath, unsigned uHeightPx);
void  Font_Free(Font* pFont);

/* y is the top of the capital letters.  The alpha of the colour fades both
   the text and its shadow.  Sets every state that it needs.                */
void  Font_Draw(Font* pFont, const char* pszText, float x, float y, DWORD color);
float Font_Width(Font* pFont, const char* pszText);
float Font_Height(Font* pFont);
