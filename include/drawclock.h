/* The frames' blend clock (src/zig/drawclock.zig, the port's): the share of the way from the last simulation step
   to the next that a frame draws. Presentation only; tb.c tb_FrameAlpha gives it the timer's stamps. */
#ifndef DRAWCLOCK_H
#define DRAWCLOCK_H

/* now and count_at in a counter's units (QueryPerformanceCounter), count_period its units per timer count; owed: the
   counts after the last taken one, since_step: those taken since the last that ran a step, counts_per_step: 1, 20
   while the clock is slowed, serial: tb_SimSteps. 0 .. 1, never less than the frame before within one serial; 1
   when blend is 0 */
float drawclock_Alpha(unsigned long long now, unsigned long long count_at, unsigned int owed, unsigned int since_step,
                      double count_period, unsigned int counts_per_step, unsigned int serial, int blend);

#endif
