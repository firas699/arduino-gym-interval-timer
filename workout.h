/**
 @file workout.h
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

#ifndef EVE_WORKOUT_H
#define EVE_WORKOUT_H

#include <stdint.h>

/**
 @brief Rest time in seconds shown after the last interval ("Workout Complete")
        or after FINISH was pressed ("Quit"), before the setup screen returns.
 */
#define WORKOUT_QUIT_REST 10

/** @brief Settings of a workout. */
struct workout_cfg
{
    int cycles;         ///< number of cycles
    int cycle_rest;     ///< rest between cycles in seconds
    int intervals;      ///< number of intervals (sets) per cycle
    int interval_rest;  ///< rest between intervals in seconds
    int timer;          ///< length of one interval in seconds
};

/** @brief Running state of a workout. */
struct workout_state
{
    int cycle;      ///< cycles left, including the current one
    int interval;   ///< intervals left in this cycle, including the current one
    int timer;      ///< seconds left in the current interval
    int rest;       ///< seconds left in the current rest, zero when not resting
    int rest_max;   ///< length of the current rest
};

/** @brief Sound to play for a tick. */
enum workout_sound { SND_NONE, SND_CLICK, SND_CHIME, SND_PIP, SND_BELL };

/** @brief Result of one second of workout time. */
struct workout_event
{
    enum workout_sound sound;
    const char *msg;        ///< message to show or NULL
};

/** @brief Message which fades away at the top of the timer screen. */
struct message
{
    const char *text;
    uint8_t timer;
    uint8_t alpha;
};

/** @brief Total running time of a workout in seconds (up to "Workout Complete"). */
uint32_t workout_length(const struct workout_cfg *c);

/** @brief Set the state to the start of a workout. */
void workout_start(struct workout_state *w, const struct workout_cfg *c);

/**
 @brief Advance the workout by one second.
 @param skip non-zero to end the current interval or rest early.
 */
struct workout_event workout_tick(struct workout_state *w, const struct workout_cfg *c, int skip);

#endif // EVE_WORKOUT_H
