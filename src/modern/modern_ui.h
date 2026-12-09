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
#define MODERN_PEAK_COLOR 253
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
int layout;
int check;
}MODERN_PARM;
extern MODERN_PARM modern;

extern float *wg_spectrum_data;
extern int modern_color_now;
extern int modern_first_run;
extern volatile int modern_level_request;
extern volatile int modern_help_query;
extern int modern_help_no;

void modern_load(void);
void modern_make_folder(const char *name);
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
void modern_default_userint(void);
// modern_ui.c, building blocks for menu pages
void modern_page(const char *title, const char *right);
int modern_item(int key, int x, int y, int w, int chip, const char *name,
                                     const char *label, const char *note);
void modern_page_wait(void);
void modern_write_at(int x, int y, unsigned char color, const char *txt);
// modern_rx.c
int modern_toolbar_height(void);
int modern_place_graph(WG_PARMS *a);
int modern_mouse_press(void);
void modern_wheel(int direction);
int modern_rx_key(int key);
int modern_view_task(void);
int modern_scale_drag(void);
int modern_tuned_pixel(void);
void modern_clear_peak(void);
void modern_join_erase(int graph);
void modern_join_draw(int graph, int channels, int x1, int x2);
int modern_read_help(int no, char *out, int size);
void modern_rx_update(void);
void modern_rx_start(void);
float *modern_copy_spectrum(void);
extern int modern_filter;
extern int modern_digital;
void modern_baseband_defaults(void);
void modern_sound_filter(double *a1, double *a2, double *b1, double *b2);
void store_in_kbdbuf(int c);
// wide_graph.c
void modern_wg_save_old(void);
// modern_setup.c
void modern_forget_text(void);
void modern_record_text(int x, int y, const char *txt);
int modern_await_click(void);
// engine.c
extern int modern_engine;
int modern_engine_open(const char *name);
void modern_input_block(void);
void modern_output_block(const char *p, int bytes, double queue);
void modern_engine_question(const char *text);
int modern_engine_key(void);
void modern_engine_recording(int *repeat, int *iq, int *swap);
void modern_engine_view(int pixels);
void modern_engine_baseband(void);
void modern_engine_fft3(void);
void modern_engine_da_block(void);
int modern_engine_fast(void);
void modern_engine_await(void);
void modern_engine_text(int x, int y, const char *txt);
void modern_engine_clear(int first, int last);
void modern_engine_frequency(void);
void modern_engine_network(void);
void modern_audio_out(const char *p, int bytes);
void modern_read_screen(int x1, int y1, int x2, int y2, unsigned int *dst, int stride);
extern char modern_engine_folder[];

void modern_setup_wizard(void);
extern int modern_start_mode;
int modern_audio_input(void);
int modern_sound_devices(int output, char names[][40], int max);
int modern_use_sound_input(int dev, int speed);
int modern_use_sound_output(int dev);
int modern_choose_profile(void);
void modern_prepare_mode(int mode);
int modern_choose_hardware(void);
