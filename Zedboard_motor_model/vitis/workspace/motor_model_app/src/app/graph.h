/*****************************************************************//**
 * @file graph.h
 *
 * @brief Three-panel strip-chart graph overlay on the VGA frame buffer.
 *        No axes labels - just backgrounds, baselines, centre lines,
 *        and a rolling pixel-per-sample plot.
 *
 * Layout (side by side, top-left anchored):
 *
 *   GRAPH_X_ORIGIN                                   GRAPH_X_ORIGIN + GRAPH_W*3
 *   |<---- GRAPH_W ---->|<---- GRAPH_W ---->|<---- GRAPH_W ---->|
 *   +-------------------+-------------------+-------------------+  GRAPH_Y_ORIGIN
 *   |   Position        |   Speed           |   Error           |
 *   |   [0, 2π]         |  [-max, +max]     |  [-max, +max]     |
 *   +-------------------+-------------------+-------------------+  GRAPH_Y_ORIGIN + GRAPH_H
 *
 * Each call to graph_update() plots one pixel column and advances
 * the x index, wrapping at the right edge (oscilloscope-style).
 *********************************************************************/

#ifndef _GRAPH_H_INCLUDED
#define _GRAPH_H_INCLUDED

#include "vga_dma_static_core.h"

/* -------------------------------------------------------------------
 * Graph geometry - adjust to taste
 * ------------------------------------------------------------------- */
#define GRAPH_X_ORIGIN   40       /* left edge of position graph (px)  */
#define GRAPH_Y_ORIGIN   40       /* top edge of all graphs (px)        */
#define GRAPH_W          400      /* width of each graph (px)           */
#define GRAPH_H          200      /* height of each graph (px)          */

/* Speed and error saturation - tune based on observed motor behaviour */
#define GRAPH_SPEED_MAX_RAD_S  25.0f
#define GRAPH_ERROR_MAX        32768.0f   /* half a revolution in counts */

/* -------------------------------------------------------------------
 * Colours
 * ------------------------------------------------------------------- */
#define GRAPH_COLOR_BG       COLOR_BLACK
#define GRAPH_COLOR_AXIS     COLOR_GRAY
#define GRAPH_COLOR_POSITION COLOR_GREEN
#define GRAPH_COLOR_SPEED    COLOR_CYAN
#define GRAPH_COLOR_ERROR    COLOR_YELLOW
#define GRAPH_COLOR_ERASE    COLOR_BLACK

/* -------------------------------------------------------------------
 * API
 * ------------------------------------------------------------------- */

/**
 * Draw the static graph backgrounds, baselines, and centre lines.
 * Call once after vga_dma_enable().
 * @param vga  Initialised VGA driver handle.
 */
void graph_init(vga_dma_t *vga);

/**
 * Plot one sample on all three graphs and advance the rolling x index.
 * @param vga      Initialised VGA driver handle.
 * @param position Current motor position in radians [0, 2π).
 * @param speed    Current motor speed in rad/s (can be negative).
 * @param error    Current control error in counts (setpoint - measured).
 */
void graph_update(vga_dma_t *vga, float position, float speed, float error);

#endif /* _GRAPH_H_INCLUDED */
