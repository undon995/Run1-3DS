#ifndef GFX_H
#define GFX_H
typedef struct { signed char x, y; } GfxOff;
typedef struct { short ch, img; signed char x, y; float adv; } GfxGlyph;
typedef struct { const GfxGlyph *g; int n; } GfxFont;
extern const GfxOff gfx_char[];
extern const int gfx_char_first[8][6], gfx_char_frames[8][6];
extern const int gfx_char_half;
extern const unsigned char gfx_starter[51];
extern const GfxFont font_level, font_start, font_ui, font_tiny, font_small, font_big;
enum { UI_COMPLETE, UI_OPTIONS, UI_INTENSE, UI_CHECK_BIG, UI_CHECK_SMALL, UI_BIG, UI_SMALL = UI_BIG + 11 };
#endif
