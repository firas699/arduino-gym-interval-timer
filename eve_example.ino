/**
 @file eve_example.ino
 */
/*
 * ============================================================================
 * (C) Copyright,  Bridgetek Pte. Ltd.
 * ============================================================================
 *
 * This source code ("the Software") is provided by Bridgetek Pte Ltd
 * ("Bridgetek") subject to the licence terms set out
 * https://brtchip.com/wp-content/uploads/2021/11/BRT_Software_License_Agreement.pdf ("the Licence Terms").
 * You must read the Licence Terms before downloading or using the Software.
 * By installing or using the Software you agree to the Licence Terms. If you
 * do not agree to the Licence Terms then do not download or use the Software.
 *
 * Without prejudice to the Licence Terms, here is a summary of some of the key
 * terms of the Licence Terms (and in the event of any conflict between this
 * summary and the Licence Terms then the text of the Licence Terms will
 * prevail).
 *
 * The Software is provided "as is".
 * There are no warranties (or similar) in relation to the quality of the
 * Software. You use it at your own risk.
 * The Software should not be used in, or for, any medical device, system or
 * appliance. There are exclusions of Bridgetek liability for certain types of loss
 * such as: special loss or damage; incidental loss or damage; indirect or
 * consequential loss or damage; loss of income; loss of business; loss of
 * profits; loss of revenue; loss of contracts; business interruption; loss of
 * the use of money or anticipated savings; loss of information; loss of
 * opportunity; loss of goodwill or reputation; and/or loss of, damage to or
 * corruption of data.
 * There is a monetary cap on Bridgetek's liability.
 * The Software may have subsequently been amended by another user and then
 * distributed by that other user ("Adapted Software").  If so that user may
 * have additional licence terms that apply to those amendments. However, Bridgetek
 * has no liability in relation to those amendments.
 * ============================================================================
 */

#include "eve_example.h"

/**
 @brief EVE library handle.
 @details This is the one instance of the EVE library. Available as a global to other files.
 */
Bridgetek_EVE1 eve;

#ifndef MAX
#define MAX(x, y) (((x) > (y)) ? (x) : (y))
#endif
#ifndef MIN
#define MIN(x, y) (((x) < (y)) ? (x) : (y))
#endif

// Bitmap handle to use for scaled fonts
#define SCALED_FONT 14

// Speed of simulation... milliseconds per tick
const uint32_t tick = 1000;

// Angle (in furmans, 0x10000 = full turn) of the top of the rings
const uint16_t furmans_top = 0x8000;

#define ARC_CLOCK_WIDTH (eve.DISP_HEIGHT() / 32)
#define ARC_CYCLE_WIDTH (eve.DISP_HEIGHT() / 32)

#define ARC_GAP(A) ((A) * 8 / 10)

// A ring with more segments than this is drawn as one continuous progress
// arc. Each arc needs about 40 display list entries and the whole display
// list of a FT800 only holds 2048 entries.
#define RING_SEGMENTS_MAX 20

// Colours in hexadecimal RGB
const uint32_t col_timer_active = 0x6666ff;
const uint32_t col_rest_active = 0x444466;

const uint32_t col_interval_active = 0x00ff00;
const uint32_t col_interval_inactive = 0x446644;

const uint32_t col_cycle_active = 0xff0000;
const uint32_t col_cycle_inactive = 0x664444;

const uint32_t col_clock = 0xffffff;

struct eve_font_cache clockfont;

const int cycle_count_max = 99;
const int interval_count_max = 99;
const int timer_max = (59*60) + 59;

// Rest time (seconds) shown after the last interval ("Workout Complete")
// or after pressing FINISH ("Quit") before returning to the setup screen
const int quit_rest_count = WORKOUT_QUIT_REST;

const int key_debounce_filter = 3;

// Turn an unsigned integer (0 to 999) into a string.
static void uint2str(uint16_t val, char *str)
{
    if (val < 10)
    {
        str[0] = '0' + val % 10;
        str[1] = 0;
    }
    else if (val < 100)
    {
        str[0] = '0' + val / 10;
        str[1] = '0' + val % 10;
        str[2] = 0;
    }
    else
    {
        str[0] = '0' + (val / 100) % 10;
        str[1] = '0' + (val / 10) % 10;
        str[2] = '0' + val % 10;
        str[3] = 0;
    }
}

// Turn a number of seconds (val) into a time string "MM:SS" or "H:MM:SS".
// Times of 100 hours or more are shown as 99:59:59.
static void time2str(uint32_t val, char *str)
{
    int i = 0;
    if (val > 359999UL)
    {
        val = 359999UL;
    }
    if (val >= 3600)
    {
        if (val >= 36000)
        {
            str[i++] = '0' + ((val / 36000) % 10);
        }
        str[i++] = '0' + ((val / 3600) % 10);
        str[i++] = ':';
        val = (val % 3600);
    }
    str[i++] = '0' + ((val / 600) % 10);
    str[i++] = '0' + ((val / 60) % 10);
    str[i++] = ':';
    str[i++] = '0' + ((val % 60) / 10);
    str[i++] = '0' + (val % 10);
    str[i++] = '\0';
}

static void chardraw(struct eve_font_cache *cache, int16_t x, int16_t y, char ch)
{
    const uint8_t cell = (uint8_t)ch;

    if (cache->legacy)
    {
        // This is a legacy font.
        if ((x >= 0) && (y >= 0) && (x <= 511) && (y <= 511))
        {
            eve.VERTEX2II(x, y, cache->handle, cell);
        }
        else if ((x > -1024) && (x < 1024) && (y > -1024) && (y < 1024))
        {
            // VERTEX2II only reaches 0 to 511. Use 1/16 pixel positions instead.
            eve.BITMAP_HANDLE(cache->handle);
            eve.CELL(cell);
            eve.VERTEX2F(x * 16, y * 16);
        }
        // else: completely off screen, nothing to draw
    }
    else
    {
        // This is a RAM font.
        eve.BITMAP_SOURCE(cache->glyphs[cell & (FONT_MAX_CHARACTERS - 1)]);
        if ((x > -1024) && (x < 1024) && (y > -1024) && (y < 1024))
        {
            eve.VERTEX2F(x * 16, y * 16);
        }
    }
}

static void setupzoom(struct eve_font_cache *cache, uint32_t zoom)
{
    // Size of one glyph after zooming, rounded up so that no pixel row/column is cut off.
    uint32_t w = (((uint32_t)font_getwidth(cache) * zoom) + 0xffff) / 0x10000;
    uint32_t h = (((uint32_t)font_getheight(cache) * zoom) + 0xffff) / 0x10000;
    // BITMAP_SIZE holds 9 bits per dimension
    if (w > 511) w = 511;
    if (h > 511) h = 511;

    eve.BEGIN(eve.BEGIN_BITMAPS);
    // Manipulate the font display.
    eve.CMD_LOADIDENTITY();
    // Select the handle for the font.
    eve.BITMAP_HANDLE(cache->handle);
    eve.BITMAP_SIZE(eve.FILTER_NEAREST, eve.WRAP_BORDER, eve.WRAP_BORDER, w, h);
    eve.CMD_SCALE(zoom, zoom);
    eve.CMD_SETMATRIX();
}

static void stringdraw(struct eve_font_cache *cache, uint32_t zoom, int16_t x, int16_t y, const char *str)
{
    const char *ch = str;

    while (*ch)
    {
        chardraw(cache, x, y, *ch);

        // Move the cursor in the x-axis.
        x = x + (((uint32_t)font_getcharwidth(cache, *ch) * zoom) / 0x10000);
        ch++;
    }
}

static uint16_t stringwidth(struct eve_font_cache *cache, uint32_t zoom, const char *str)
{
    uint16_t x = 0;
    const char *ch = str;

    while (*ch)
    {
        // Move the cursor in the x-axis.
        x = x + (((uint32_t)font_getcharwidth(cache, *ch) * zoom) / 0x10000);
        ch++;
    }

    return x;
}

/* Finish a display list, show it and wait for the co-processor.
 * Returns zero on success, -1 if the co-processor reported a fault. */
static int frame_end(void)
{
    eve.DISPLAY();
    eve.CMD_SWAP();
    eve.LIB_EndCoProList();
    return (eve.LIB_AwaitCoProEmpty() != 0) ? -1 : 0;
}

/* Half of the angular gap (furmans) left free at both ends of a ring segment
 * so that the rounded ends of neighbouring segments do not touch. */
static uint16_t ring_gap(uint16_t r1, uint16_t width)
{
    uint16_t d = (width > 0) ? ((r1 * 8) / width) : 0;
    if (d < 4)
    {
        d = 4;
    }
    return (uint16_t)(0x10000UL / d);
}

/* Draw an arc which starts at angle 'start' and is 'len' furmans long.
 * Nothing is drawn if the arc is too short to be visible. (arc_simple()
 * would draw the complement of a very short or negative arc, which shows as
 * an almost closed ring.) */
static void arc_len(int16_t x, int16_t y, uint16_t r0, uint16_t r1, uint16_t start, int32_t len)
{
    if (len < 0x20)
    {
        return;
    }
    if (len > 0xffe0L)
    {
        len = 0xffe0L;
    }
    arc_simple(x, y, r0, r1, start, (uint16_t)(start + (uint16_t)len));
}

/* Draw a ring of 'count' segments of which the first 'active' are drawn in
 * the active colour. A ring with many segments is drawn as two continuous
 * arcs (done / remaining) to keep the display list small. */
static void draw_ring(int16_t x, int16_t y, uint16_t r0, uint16_t r1, uint16_t gap,
    int count, int active, uint32_t col_active, uint32_t col_inactive)
{
    int i;

    if (count <= 1)
    {
        return;
    }

    if (count <= RING_SEGMENTS_MAX)
    {
        const uint32_t seg = 0x10000UL / count;
        uint16_t g = gap;
        if (seg < (4UL * g))
        {
            // Segments are too short for the normal gap
            g = (uint16_t)(seg / 4);
        }
        for (i = 0; i < count; i++)
        {
            eve.COLOR((i < active) ? col_active : col_inactive);
            arc_len(x, y, r0, r1,
                (uint16_t)(furmans_top + ((i * 0x10000UL) / count) + g),
                (int32_t)(((i + 1) * 0x10000UL) / count) - (int32_t)((i * 0x10000UL) / count) - 2L * g);
        }
    }
    else
    {
        const uint32_t split = (0x10000UL * active) / count;
        eve.COLOR(col_active);
        arc_len(x, y, r0, r1, (uint16_t)(furmans_top + gap), (int32_t)split - 2L * gap);
        eve.COLOR(col_inactive);
        arc_len(x, y, r0, r1, (uint16_t)(furmans_top + split + gap), (int32_t)(0x10000UL - split) - 2L * gap);
    }
}

static void play_sound(enum workout_sound s)
{
    switch (s)
    {
        case SND_CLICK: playClick(); break;
        case SND_CHIME: playChimes(NOTE_C3); break;
        case SND_PIP:   playPip(NOTE_C3); break;
        case SND_BELL:  playBell(NOTE_C3); break;
        default: break;
    }
}

static void message_set(struct message *m, const char *text)
{
    m->text = text;
    m->alpha = 0;   // restart the display time and fade
    m->timer = 0;
}

/* Run the countdown screen.
 * Returns zero when the workout ended (or was finished), -1 on a display fault. */
static int timer_page(int cycle_count, int cycle_rest_count, int interval_count, int interval_rest_count, int timer_count)
{
    // Radius of timerclock arc
    const uint16_t r1_timer = (eve.DISP_WIDTH() / 4);
    const uint16_t r0_timer = (eve.DISP_WIDTH() / 4) - ((ARC_CLOCK_WIDTH * 3) / 2);

    // Radius of interval counter arc
    const uint16_t r1_interval = ARC_GAP(eve.DISP_WIDTH() / 4);
    const uint16_t r0_interval = ARC_GAP((eve.DISP_WIDTH() / 4) - ARC_CLOCK_WIDTH);

    // Radius of cycle counter arc
    const uint16_t r1_cycle = ARC_GAP(ARC_GAP(eve.DISP_WIDTH() / 4));
    const uint16_t r0_cycle = ARC_GAP(ARC_GAP((eve.DISP_WIDTH() / 4) - ARC_CYCLE_WIDTH));

    // Gaps at the ends of the arcs
    const uint16_t gap_cycle = ring_gap(r1_cycle, ARC_CYCLE_WIDTH);
    const uint16_t gap_interval = ring_gap(r1_interval, ARC_CLOCK_WIDTH);
    const uint16_t gap_timer = gap_cycle;

    // Full extents of clock image arcs
    const uint16_t r_inner = (eve.DISP_WIDTH() / 6);
    const uint16_t r_outer = (eve.DISP_WIDTH() / 4) + ARC_CLOCK_WIDTH;

    // Centre point for clock arcs
    const int16_t centre_x = eve.DISP_WIDTH() / 2;
    const int16_t centre_y = eve.DISP_HEIGHT() / 2;

    struct workout_cfg cfg;
    struct workout_state w;
    int skip = 0;
    int pause = 0;

    cfg.cycles = cycle_count;
    cfg.cycle_rest = cycle_rest_count;
    cfg.intervals = interval_count;
    cfg.interval_rest = interval_rest_count;
    cfg.timer = timer_count;
    workout_start(&w, &cfg);

    // Touchscreen debounce
    int key_debounce = 0;
    uint8_t key_prev = 0;

    // The finger which pressed "GO" may still be on the screen
    eve_wait_release(2000);

    uint32_t curr_time = platform_get_time();
    uint32_t prev_time = curr_time;

    // Zoom for buttons
    const uint32_t button_zoom = (0x10000UL * (centre_x - (r_outer / 2))) / (font_getwidth(&clockfont) * 8);
    const int16_t button_h_zoom = ((uint32_t)font_getheight(&clockfont) * button_zoom) / 0x10000;
    const int16_t button_x1_zoom = (centre_x - r_outer) - (int16_t)((4UL * font_getwidth(&clockfont) * button_zoom) / 0x10000);
    const int16_t button_x2_zoom = (centre_x + r_outer) + (int16_t)(((uint32_t)font_getwidth(&clockfont) * button_zoom) / 0x10000);
    const int16_t button_y_zoom = centre_y - (button_h_zoom / 2);
    const int16_t button_y1_zoom = (centre_y / 2) - (button_h_zoom / 2);
    const int16_t button_y2_zoom = ((centre_y * 3) / 2) - (button_h_zoom / 2);

    // Touch areas: the size of the text plus a margin
    const int16_t pad = 6;
    const int16_t finish_w = stringwidth(&clockfont, button_zoom, "FINISH") + (2 * pad);
    const int16_t skip_w = stringwidth(&clockfont, button_zoom, "SKIP") + (2 * pad);
    const int16_t pause_w = MAX(stringwidth(&clockfont, button_zoom, "PAUSE"),
        stringwidth(&clockfont, button_zoom, "GO!")) + (2 * pad);

    // Initial message... motivate
    struct message msg;
    msg.text = "Start!";
    msg.timer = 0;
    msg.alpha = 0;

    while ((w.cycle > 0) || (w.rest > 0))
    {
        curr_time = platform_get_time();

        // Signed difference: still correct when the millisecond counter wraps
        if ((int32_t)(curr_time - prev_time) >= (int32_t)tick)
        {
            // Ensure that timing is accurate
            prev_time = prev_time + tick;

            // Flash on/off display when paused
            if (pause == 1)
            {
                pause = 2;
            }
            else if (pause == 2)
            {
                pause = 1;
            }
            else
            {
                // Update cycle, interval and timer values
                struct workout_event ev = workout_tick(&w, &cfg, skip);
                if (ev.msg)
                {
                    message_set(&msg, ev.msg);
                }
                play_sound(ev.sound);
                skip = 0;
            }

            if (msg.timer > 0)
            {
                msg.timer--;
            }
        }

        // Clock string to show in countdown
        char clock[8];

        // Use the rest timer if we are resting or the countdown timer
        int clock_val = (w.rest == 0) ? w.timer : w.rest;

        if (clock_val > 59)
        {
            time2str(clock_val, clock);     // "1:23" or "12:56"
        }
        else
        {
            uint2str(clock_val, clock);     // "9" or "21"
        }

        // Work out maximum zoom for the clock string
        uint32_t clock_zoom = 0x10000;

        if (clock_val < 60)
        {
            // Magnify based on height e.g. "23"
            clock_zoom = (clock_zoom * r_inner) / font_getheight(&clockfont);
        }
        else
        {
            // Magnify based on 4 times the width e.g. "45:15"
            clock_zoom = (clock_zoom * r_inner * 2) / (4 * font_getwidth(&clockfont));
        }

        // Calculate origin for zoomed text
        int16_t clock_x_zoom = centre_x - (stringwidth(&clockfont, clock_zoom, clock) / 2);
        int16_t clock_y_zoom = centre_y - (((font_getheight(&clockfont) * clock_zoom) / 0x10000) / 2);

        eve.LIB_BeginCoProList();
        eve.CMD_DLSTART();
        eve.CLEAR_COLOR_RGB(0, 0, 0);
        eve.CLEAR(1,1,1);

        // Invisible touch areas (limited to the screen). VERTEX2F takes 1/16 pixel units.
        eve.TAG_MASK(1);
        eve.BEGIN(eve.BEGIN_RECTS);
        eve.COLOR_MASK(0, 0, 0, 0);
        eve.TAG(1);
        // Finish active area
        eve.VERTEX2F((button_x1_zoom - pad) * 16, (button_y_zoom - pad) * 16);
        eve.VERTEX2F(MIN(button_x1_zoom - pad + finish_w, (int)eve.DISP_WIDTH()) * 16, (button_y_zoom + button_h_zoom + pad) * 16);
        eve.TAG(2);
        // Skip active area
        eve.VERTEX2F((button_x2_zoom - pad) * 16, (button_y1_zoom - pad) * 16);
        eve.VERTEX2F(MIN(button_x2_zoom - pad + skip_w, (int)eve.DISP_WIDTH()) * 16, (button_y1_zoom + button_h_zoom + pad) * 16);
        eve.TAG(3);
        // Pause active area
        eve.VERTEX2F((button_x2_zoom - pad) * 16, (button_y2_zoom - pad) * 16);
        eve.VERTEX2F(MIN(button_x2_zoom - pad + pause_w, (int)eve.DISP_WIDTH()) * 16, (button_y2_zoom + button_h_zoom + pad) * 16);
        eve.COLOR_MASK(1, 1, 1, 1);
        eve.TAG_MASK(0);

        // Draw countdown
        eve.COLOR(col_clock);

        // Flash remaining time if paused
        if (pause < 2)
        {
            setupzoom(&clockfont, clock_zoom);
            stringdraw(&clockfont, clock_zoom, clock_x_zoom, clock_y_zoom, clock);
        }

        eve.TAG_MASK(1);
        setupzoom(&clockfont, button_zoom);
        eve.TAG(1);
        stringdraw(&clockfont, button_zoom, button_x1_zoom, button_y_zoom, "FINISH");
        eve.TAG(2);
        stringdraw(&clockfont, button_zoom, button_x2_zoom, button_y1_zoom, "SKIP");
        eve.TAG(3);
        stringdraw(&clockfont, button_zoom, button_x2_zoom, button_y2_zoom,
            (pause == 0) ? "PAUSE" : "GO!");
        eve.TAG_MASK(0);

        // Draw segments around the circle - Cycles remaining
        draw_ring(centre_x, centre_y, r0_cycle, r1_cycle, gap_cycle,
            cycle_count, w.cycle, col_cycle_active, col_cycle_inactive);

        // Draw segments around the circle - Intervals remaining
        draw_ring(centre_x, centre_y, r0_interval, r1_interval, gap_interval,
            interval_count, w.interval, col_interval_active, col_interval_inactive);

        if (w.rest == 0)
        {
            // Time left in this interval
            eve.COLOR(col_timer_active);
            arc_len(centre_x, centre_y, r0_timer, r1_timer,
                (uint16_t)(furmans_top + gap_timer),
                (int32_t)((0x10000UL * w.timer) / timer_count) - (2L * gap_timer));
        }
        else
        {
            // Time already rested
            eve.COLOR(col_rest_active);
            if (w.rest < w.rest_max)
            {
                const uint32_t left = (0x10000UL * w.rest) / w.rest_max;
                arc_len(centre_x, centre_y, r0_timer, r1_timer,
                    (uint16_t)(furmans_top + left + gap_timer),
                    (int32_t)(0x10000UL - left) - (2L * gap_timer));
            }
        }

        if (msg.text)
        {
            uint32_t msg_zoom = (0x10000UL * eve.DISP_WIDTH()) / (stringwidth(&clockfont, 0x10000, msg.text)) / 2;

            if (msg.alpha == 0)
            {
                msg.alpha = 255;
                msg.timer = 5;
            }

            eve.COLOR(col_clock);
            eve.COLOR_A(msg.alpha);

            setupzoom(&clockfont, msg_zoom);
            stringdraw(&clockfont, msg_zoom,
                centre_x - (stringwidth(&clockfont, msg_zoom, msg.text) / 2),
                (eve.DISP_HEIGHT() / 32), msg.text);

            if (msg.timer == 0)
            {
                if (msg.alpha > 16)
                {
                    msg.alpha -= 16;
                }
                else
                {
                    msg.text = NULL;
                    msg.alpha = 0;
                }
            }
        }

        if (frame_end() != 0)
        {
            return -1;
        }

        uint8_t key = 0;
        if (eve_read_tag(&key))
        {
            key_debounce++;
            if ((key_debounce > key_debounce_filter) && (key != key_prev))
            {
                key_prev = key;
                if (key == 1)
                {
                    pause = 0;
                    if (w.cycle > 0)
                    {
                        // Finish
                        w.cycle = 0;
                        w.rest = quit_rest_count;
                        w.rest_max = quit_rest_count;

                        message_set(&msg, "Quit");
                    }
                    else
                    {
                        // Immediate finish
                        w.rest = 0;
                        w.rest_max = 0;
                    }
                }
                else if (key == 2)
                {
                    // Skip
                    skip = 1;
                    pause = 0;

                    message_set(&msg, "Skipped");
                }
                else if (key == 3)
                {
                    // Pause
                    if (pause == 0)
                    {
                        pause = 1;

                        message_set(&msg, "Pause");
                    }
                    else
                    {
                        pause = 0;

                        message_set(&msg, "Start");
                    }
                }
            }
        }
        else
        {
            key_debounce = 0;
            key_prev = 0;
        }
    }

    return 0;
}

/* Run the setup screen.
 * Returns zero when "GO" was pressed, -1 on a display fault. */
static int setup_page(int *cycle_count, int *cycle_rest_count, int *interval_count, int *interval_rest_count, int *timer_count)
{
    int i;
    uint32_t text_zoom;
    uint32_t num_zoom;
    uint32_t time_zoom;

    // Top of the first row of text (also used as margin at the bottom)
    const int16_t top_y = eve.DISP_HEIGHT() / 32;

    // Make the setup screen fit on the screen.
    // There need to be 15 rows of text (the last one shows the workout length)
    // between the top and bottom margin, or 30 characters width (whichever is smaller).
    text_zoom = MIN((0x10000UL * (eve.DISP_WIDTH()) / (font_getwidth(&clockfont) * 30)),
        (0x10000UL * (eve.DISP_HEIGHT() - (2 * top_y)) / (font_getheight(&clockfont) * 15)));
    num_zoom = text_zoom * 3;
    time_zoom = text_zoom * 2;

    // Height of one row of text
    const int16_t row_h = ((uint32_t)font_getheight(&clockfont) * text_zoom) / 0x10000;

    const char *msg_text;
    char num_text[16];
    uint8_t selected = 1;

    uint32_t col_text = 0xffffff;
    uint32_t col_selected = 0x00cc00;
    uint32_t col_idle = 0x000000;

    uint16_t dial_track = 0;
    uint32_t dial_prev = 0;
    int dial_active = 0;        // finger was already on the dial in the previous frame
    int dial_units_prev = 0;
    const int dial_number_units = 5;
    const int dial_time_units = 60;
    const int dial_time_step = 5;

    // Touchscreen debounce
    int key_debounce = 0;
    uint8_t key_prev = 0;

    struct workout_cfg cfg;

    // The finger from the last screen may still be on the display
    eve_wait_release(2000);

    while (1)
    {
        cfg.cycles = *cycle_count;
        cfg.cycle_rest = *cycle_rest_count;
        cfg.intervals = *interval_count;
        cfg.interval_rest = *interval_rest_count;
        cfg.timer = *timer_count;

        eve.LIB_BeginCoProList();
        eve.CMD_DLSTART();
        eve.CLEAR_COLOR_RGB(0, 0, 0);
        eve.CLEAR(1,1,1);

        eve.TAG_MASK(1);
        eve.BEGIN(eve.BEGIN_RECTS);
        // Top row active rectangles
        for (i = 0; i < 3; i++)
        {
            eve.TAG(i + 1);
            if (selected == i + 1)
            {
                eve.COLOR(col_selected);
            }
            else
            {
                eve.COLOR(col_idle);
            }
            eve.VERTEX2F((eve.DISP_WIDTH() * (1 + (2 * i)) / 8) * 16, (top_y + (row_h * 0)) * 16);
            eve.VERTEX2F((eve.DISP_WIDTH() * (3 + (2 * i)) / 8) * 16, (top_y + (row_h * 6)) * 16);
        }
        // Middle row active rectangles
        for (i = 0; i < 2; i++)
        {
            eve.TAG(i + 4);
            if (selected == i + 4)
            {
                eve.COLOR(col_selected);
            }
            else
            {
                eve.COLOR(col_idle);
            }
            eve.VERTEX2F((eve.DISP_WIDTH() * (1 + (2 * i)) / 8) * 16, (top_y + (row_h * 7)) * 16);
            eve.VERTEX2F((eve.DISP_WIDTH() * (3 + (2 * i)) / 8) * 16, (top_y + (row_h * 13)) * 16);
        }

        eve.TAG_MASK(0);

        eve.COLOR(col_text);
        setupzoom(&clockfont, text_zoom);

        // Top row titles
        msg_text = "CYCLES";
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 1 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 0), msg_text);

        msg_text = "SETS";
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 2 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 0), msg_text);
        msg_text = "PER CYCLE";
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 2 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 1), msg_text);

        msg_text = "SET";
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 3 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 0), msg_text);
        msg_text = "TIMER";
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 3 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 1), msg_text);

        // Second row titles
        msg_text = "RECOVERY";
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 1 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 7), msg_text);
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 2 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 7), msg_text);

        msg_text = "TIME";
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 1 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 8), msg_text);

        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 2 / 4) - (stringwidth(&clockfont, text_zoom, msg_text) / 2),
            top_y + (row_h * 8), msg_text);

        // Top row numbers
        setupzoom(&clockfont, num_zoom);

        uint2str(*cycle_count, num_text);
        stringdraw(&clockfont, num_zoom,
            (eve.DISP_WIDTH() * 1 / 4) - (stringwidth(&clockfont, num_zoom, num_text) / 2),
            top_y + (row_h * 2), num_text);

        uint2str(*interval_count, num_text);
        stringdraw(&clockfont, num_zoom,
            (eve.DISP_WIDTH() * 2 / 4) - (stringwidth(&clockfont, num_zoom, num_text) / 2),
            top_y + (row_h * 2), num_text);

        // Second row times
        setupzoom(&clockfont, time_zoom);

        time2str(*cycle_rest_count, num_text);
        stringdraw(&clockfont, time_zoom,
            (eve.DISP_WIDTH() * 1 / 4) - (stringwidth(&clockfont, time_zoom, num_text) / 2),
            top_y + (row_h * 10), num_text);

        time2str(*interval_rest_count, num_text);
        stringdraw(&clockfont, time_zoom,
            (eve.DISP_WIDTH() * 2 / 4) - (stringwidth(&clockfont, time_zoom, num_text) / 2),
            top_y + (row_h * 10), num_text);

        // Top row time
        time2str(*timer_count, num_text);
        stringdraw(&clockfont, time_zoom,
            (eve.DISP_WIDTH() * 3 / 4) - (stringwidth(&clockfont, time_zoom, num_text) / 2),
            top_y + (row_h * 3), num_text);

        // Active areas to adjust values
        // tag and add a tracker to the arc gauge point
        eve.TAG_MASK(1); // enable tagging
        eve.TAG(100);
        arc_simple_gauge(
            (eve.DISP_WIDTH() * 3 / 4),
            top_y + (row_h * 10),
            ((row_h * 3) * 8) / 10,
            (row_h * 3),
            0x8000, 0x8000,
            dial_track);
        // add tracker in the centre of the point
        eve.CMD_TRACK((eve.DISP_WIDTH() * 3 / 4),
            top_y + (row_h * 10),
            1, 1, 100);

        setupzoom(&clockfont, text_zoom);
        eve.TAG_MASK(0); // disable tagging
        msg_text = "WORKOUT LENGTH:  ";
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 1 / 4),
            top_y + (row_h * 14), msg_text);
        time2str(workout_length(&cfg), num_text);
        stringdraw(&clockfont, text_zoom,
            (eve.DISP_WIDTH() * 1 / 4) + (stringwidth(&clockfont, text_zoom, msg_text)),
            top_y + (row_h * 14), num_text);


        eve.TAG_MASK(1); // enable tagging
        msg_text = "GO";
        eve.COLOR(col_selected);
        eve.TAG(101);
        // Start active area
        eve.BEGIN(eve.BEGIN_POINTS);
        eve.POINT_SIZE((stringwidth(&clockfont, time_zoom, msg_text) * 3 / 5) * 16);
        eve.VERTEX2F((eve.DISP_WIDTH() * 3 / 4) * 16,
            (top_y + (row_h * 10)) * 16);

        eve.COLOR(col_text);
        setupzoom(&clockfont, time_zoom);
        stringdraw(&clockfont, time_zoom,
            (eve.DISP_WIDTH() * 3 / 4) - (stringwidth(&clockfont, time_zoom, msg_text) / 2),
            top_y + (row_h * 9), msg_text);
        eve.TAG_MASK(0);

        if (frame_end() != 0)
        {
            return -1;
        }

        uint8_t key = 0;
        if (eve_read_tag(&key))
        {
            key_debounce++;
            if ((key_debounce > key_debounce_filter) && (key != key_prev))
            {
                key_prev = key;
                if ((key > 0) && (key < 100))
                {
                    selected = key;
                }
                else if (key == 101)
                {
                    // Start!
                    playBell(NOTE_C3);
                    return 0;
                }
            }

            if (key == 100)
            {
                uint32_t trackVal;
                // register has a different name for the FT80x series
                trackVal = eve.LIB_MemRead32(eve.REG_TRACK);
                trackVal >>= 16;

                int units;
                int step;
                int adjust = 0;
                uint32_t dial_pos;

                if (selected >= 3)
                {
                    units = dial_time_units / dial_time_step;
                    step = dial_time_step;
                }
                else
                {
                    units = dial_number_units;
                    step = 1;
                }

                dial_pos = (trackVal * units) / 0x10000;

                if (!dial_active || (dial_units_prev != units))
                {
                    // The finger has just arrived on the dial: take the position
                    // as the starting point instead of counting a jump.
                    dial_active = 1;
                    dial_units_prev = units;
                }
                else
                {
                    // Number of detents moved, shortest way round the dial
                    int d = (int)dial_pos - (int)dial_prev;
                    if (d > (units / 2))
                    {
                        d -= units;
                    }
                    else if (d < -(units / 2))
                    {
                        d += units;
                    }
                    if (d != 0)
                    {
                        adjust = d * step;
                        playClick();
                    }
                }
                dial_prev = dial_pos;

                // Update the selected value
                if (selected == 1)
                {
                    *cycle_count += adjust;
                    if (*cycle_count < 1) *cycle_count = 1;
                    if (*cycle_count > cycle_count_max) *cycle_count = cycle_count_max;
                }
                else if (selected == 2)
                {
                    *interval_count += adjust;
                    if (*interval_count < 1) *interval_count = 1;
                    if (*interval_count > interval_count_max) *interval_count = interval_count_max;
                }
                else if (selected == 3)
                {
                    *timer_count += adjust;
                    if (*timer_count < dial_time_step) *timer_count = dial_time_step;
                    if (*timer_count > timer_max) *timer_count = timer_max;
                }
                else if (selected == 4)
                {
                    *cycle_rest_count += adjust;
                    if (*cycle_rest_count < dial_time_step) *cycle_rest_count = dial_time_step;
                    if (*cycle_rest_count > timer_max) *cycle_rest_count = timer_max;
                }
                else if (selected == 5)
                {
                    *interval_rest_count += adjust;
                    if (*interval_rest_count < dial_time_step) *interval_rest_count = dial_time_step;
                    if (*interval_rest_count > timer_max) *interval_rest_count = timer_max;
                }

                dial_track = (trackVal + furmans_top) & 0xffff;
            }
            else
            {
                dial_active = 0;
            }
        }
        else
        {
            key_debounce = 0;
            key_prev = 0;
            dial_active = 0;
        }
    }
}

/* Setup screen and timer screen in turn.
 * Only returns if a display fault was detected. */
static void eve_display(void)
{
    // Standard setup values
    int cycle_count = 3;
    int cycle_rest_count = 60;
    int interval_count = 4;
    int interval_rest_count = 15;
    int timer_count = 90;

    while (1)
    {
        if (setup_page(&cycle_count, &cycle_rest_count, &interval_count, &interval_rest_count, &timer_count) != 0)
        {
            return;
        }
        if (timer_page(cycle_count, cycle_rest_count, interval_count, interval_rest_count, timer_count) != 0)
        {
            return;
        }
    }
}

void eve_example(void)
{
    // Setup the EVE library (WQVGA, 480x272)
    eve.setup(WQVGA);
    // Initialise the display
    eve.Init();

    // eve.Init() leaves the sound volume at zero: switch the sound on
    enableSound();

    // Get a cache of the ROM font we want to use.
    font_getfontinforom(&clockfont, eve.ROMFONT_MAX);

    // Map the ROM font we are using onto a normal bitmap.
    eve.LIB_BeginCoProList();
    eve.CMD_DLSTART();
    EVE_CMD_ROMFONT(SCALED_FONT, eve.ROMFONT_MAX);
    eve.DISPLAY();
    eve.CMD_SWAP();
    eve.LIB_EndCoProList();
    if (eve.LIB_AwaitCoProEmpty() != 0)
    {
        Serial.print("Exception...\n");
        return;
    }

    // Tell the program to use the mapped handle instead of the ROM font handle.
    clockfont.handle = SCALED_FONT;

    // Calibrate the display
    Serial.print("Calibrating display...\n");
    if (eve_calibrate() != 0)
    {
        Serial.print("Exception...\n");
        return;
    }

    // Start example code
    Serial.print("Starting demo...\n");
    eve_display();
}
