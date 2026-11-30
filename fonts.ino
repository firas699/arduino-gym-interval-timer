/**
 @file fonts.ino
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
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include <Bridgetek_EVE1.h>

/**
 @brief EVE library handle.
 @details This is the one instance of the EVE library. Available as a global.
 */
extern Bridgetek_EVE1 eve;

#include "fonts.h"

// The FT800 does not have the CMD_ROMFONT feature.
// This routine will map a bitmap handle onto a ROM font.
void EVE_CMD_ROMFONT(uint32_t font, uint32_t romfont)
{
    // Temporarily finish the coprocessor list
    eve.LIB_EndCoProList();

    uint32_t fontptr = font_getromptr(romfont);
    if (fontptr == 0)
    {
        // Not a valid ROM font: resume the list and leave the handle unchanged.
        eve.LIB_BeginCoProList();
        return;
    }
    uint32_t fontsrc = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, PointerToFontGraphicsData));
    uint32_t width = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontWidthInPixels));
    uint32_t height = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontHeightInPixels));
    uint32_t format = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontBitmapFormat));
    uint32_t linestride = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontLineStride));

    // Resume the list
    eve.LIB_BeginCoProList();
    eve.BEGIN(eve.BEGIN_BITMAPS);
    eve.BITMAP_HANDLE(font);
    eve.BITMAP_SOURCE(fontsrc);
    eve.BITMAP_LAYOUT(format, linestride, height);
    eve.BITMAP_SIZE(eve.FILTER_NEAREST, eve.WRAP_BORDER, eve.WRAP_BORDER, width, height);

    // Do not finish but a CMD_SWAP must be executed to update the changes made.
}

// Get the maximum number of fonts supported by a platform.
uint8_t font_getmax(void)
{
    return eve.ROMFONT_MAX;
}

// Obtain the address of a ROM font. Platform specific.
// If the font number is not a ROM font this will return a pointer of zero.
uint32_t font_getromptr(uint8_t fontnumber)
{
    uint32_t fontroot, fontptr;


    // FT8xx, FT81x, BT81x
    fontroot = eve.LIB_MemRead32(eve.ROMFONT_TABLEADDRESS);
    // ROM fonts are numbered 16 to ROMFONT_MAX
    if ((fontnumber >= 16) && (fontnumber <= font_getmax()))
    {
        fontptr = fontroot + ((uint32_t)(fontnumber - 16) * (uint32_t)sizeof(Bridgetek_EVE1::GPU_FONT_HEADER));
    }
    else
    {
        fontptr = 0;
    }

    return fontptr;
}

static void getfontinfocache(struct eve_font_cache *cache, uint8_t fontnumber, uint32_t fontptr, uint8_t first_character)
{
    uint32_t start_of_graphics;

    cache->legacy = 0;
    cache->handle = fontnumber;
    cache->first = first_character;

    // Read the first word of the font metric block.
    // This determines the format of the font and how it is handled.
    {
        // Legacy font.
        cache->legacy = 1;
        // Get the font pixel sizes.
        cache->width = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontWidthInPixels));
        cache->height = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontHeightInPixels));
        cache->format = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontBitmapFormat));
        cache->linestride = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontLineStride));
        // Get offset to glyphs.
        start_of_graphics = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, PointerToFontGraphicsData));
        // Load character widths and glyph pointers.
        int ch, w;
        for (ch = 0; ch < 128; ch += 4)
        {
            // Read character width as a 32 bit word.
            uint32_t width4 = eve.LIB_MemRead32(fontptr + (uint32_t)offsetof(Bridgetek_EVE1::GPU_FONT_HEADER, FontWidth) + ch);
            for (w = 0; w < 4; w++)
            {
                cache->widths[ch + w] = (width4 >> (w * 8)) & 0xff;
                // Construct glyph pointer.
                cache->glyphs[ch + w] = start_of_graphics + ((uint32_t)(ch + w - first_character) * cache->height * cache->linestride);
            }
        }
    }
}

void font_getfontinfocustom(struct eve_font_cache *cache, uint8_t fontnumber, uint32_t fontptr, uint8_t first_character)
{
    getfontinfocache(cache, fontnumber, fontptr, first_character);
}

void font_getfontinforom(struct eve_font_cache *cache, uint8_t fontnumber)
{
    uint32_t fontptr = font_getromptr(fontnumber);
    if (fontptr)
    {
        getfontinfocache(cache, fontnumber, fontptr, 0);
    }
    else
    {
        // Invalid font: return an empty (but safe) cache
        memset(cache, 0, sizeof(*cache));
    }
}

uint16_t font_getheight(struct eve_font_cache *cache)
{
    return cache->height;
}

uint16_t font_getwidth(struct eve_font_cache *cache)
{
    return cache->width;
}

uint16_t font_getcharwidth(struct eve_font_cache *cache, uint8_t ch)
{
    // Only characters 0 to 127 are cached
    if (ch >= FONT_MAX_CHARACTERS)
    {
        return 0;
    }
    return (uint16_t)cache->widths[ch];
}
