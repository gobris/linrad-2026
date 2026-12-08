// Modern appearance for Linrad: colours, anti-aliased text, smooth
// waterfall, connected spectrum and a clickable main menu.
// Display code only. Nothing here touches the signal processing.
// Copyright (c) 2026 TA2NC (github.com/gobris) and Linrad 2026 contributors
// MIT license, the same as Linrad. See LICENSE.

#define MODERN_WF_FIRST 60      // 128 waterfall colours, 60 to 187
#define MODERN_WF_COLORS 128
#define MODERN_AA_FIRST 188     // 3 shades for each of text colours 1 to 15
#define MODERN_FILL_FIRST 233   // 16 shades below the spectrum curve
#define MODERN_FILL_COLORS 16
#define MODERN_TRACE_COLOR 249
#define MODERN_ACCENT_COLOR 250
#define MODERN_BORDER_COLOR 251
#define MODERN_FRAME_COLOR 252
#define MODERN_BLACK 254        // Index 255 is never used.

#define MODERN_THEME_DARK 0
#define MODERN_THEME_CONTRAST 1
#define MODERN_THEME_CLASSIC 2

#define MODERN_FONT_AUTO 0
#define MODERN_FONT_CLASSIC 5

#define MODERN_SPECTRUM_FILLED 0
#define MODERN_SPECTRUM_LINE 1
#define MODERN_SPECTRUM_DOTS 2

typedef struct {
int theme;
int waterfall;
int font;
int spectrum;
int autozero;
int menu;
int check;
}MODERN_PARM;
extern MODERN_PARM modern;

typedef void (*MODERN_PLOT)(int x, int y, unsigned char color);

void modern_load(void);
void modern_palette_6bit(void);
void modern_palette_8bit(int rgb_order);
unsigned char modern_waterfall_color(float level);
int modern_waterfall_zero(const short int *data, int size, float db_unit,
                                               float gain, float *db_zero);
int modern_font_number(void);
int modern_expand_font(void);
unsigned char modern_frame_color(unsigned char color);
void modern_textcolor(unsigned char color);
void modern_wg_column(int xpix, int new_y, int old_y, int color,
                                                int cursor, int refresh);
void modern_bg_column(int xpix, int new_y, int ymin, int ymax);
int modern_main_menu(char *source);
void modern_menu_wait(void);
void modern_appearance_menu(void);
#if(OSNUM == OSNUM_WINDOWS)
void modern_win_set_palette(void);
#endif
