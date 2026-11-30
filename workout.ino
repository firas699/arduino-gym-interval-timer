/**
 @file workout.ino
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
/* Workout state machine. It does not touch the display and advances by one
 * second per call of workout_tick(). */

#include <stddef.h>
#include <stdint.h>

#include "workout.h"


// Total running time of a workout in seconds (up to the "Workout Complete" message).
uint32_t workout_length(const struct workout_cfg *c)
{
    uint32_t per_cycle = ((uint32_t)c->intervals * c->timer) +
        ((uint32_t)(c->intervals - 1) * c->interval_rest);
    return ((uint32_t)c->cycles * per_cycle) + ((uint32_t)(c->cycles - 1) * c->cycle_rest);
}

void workout_start(struct workout_state *w, const struct workout_cfg *c)
{
    w->cycle = c->cycles;
    w->interval = c->intervals;
    w->timer = c->timer;
    w->rest = 0;
    w->rest_max = 0;
}

// Advance the workout by one second. 'skip' ends the current interval or rest early.
struct workout_event workout_tick(struct workout_state *w, const struct workout_cfg *c, int skip)
{
    struct workout_event ev;
    ev.sound = SND_NONE;
    ev.msg = NULL;

    if (w->rest == 0)
    {
        // An interval is running
        if (w->timer > 0)
        {
            w->timer--;
        }
        if (!skip && (w->timer > 0) && (w->timer < 4))
        {
            ev.sound = SND_CLICK;
        }

        if ((w->timer == 0) || skip)
        {
            w->interval--;
            if (w->interval > 0)
            {
                w->rest = c->interval_rest;
                w->rest_max = c->interval_rest;
                if (!skip)
                {
                    ev.msg = "Interval Complete";
                    ev.sound = SND_CHIME;
                }
            }
            else
            {
                w->cycle--;
                if (w->cycle > 0)
                {
                    w->rest = c->cycle_rest;
                    w->rest_max = c->cycle_rest;
                    if (!skip)
                    {
                        ev.msg = "Cycle Complete";
                        ev.sound = SND_CHIME;
                    }
                }
                else
                {
                    // All cycles done. Short pause, then back to the setup screen.
                    w->rest = WORKOUT_QUIT_REST;
                    w->rest_max = WORKOUT_QUIT_REST;
                    ev.msg = "Workout Complete";
                    ev.sound = SND_CHIME;
                }
            }
        }
    }
    else
    {
        // Resting
        w->rest--;
        if (skip)
        {
            w->rest = 0;
        }
        else if ((w->rest > 0) && (w->rest < 4))
        {
            ev.sound = SND_PIP;
        }

        if (w->rest == 0)
        {
            if (!skip)
            {
                ev.sound = SND_BELL;
            }
            if (w->cycle > 0)
            {
                // Start the next interval straight away
                w->timer = c->timer;
                if (w->interval == 0)
                {
                    w->interval = c->intervals;
                }
            }
        }
    }

    return ev;
}

