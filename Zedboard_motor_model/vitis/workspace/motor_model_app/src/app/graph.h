/*****************************************************************//**
 * @file graph.h
 *
 * @brief Simple two-panel strip-chart graph overlay on the VGA
 *        frame buffer. No axes labels - just a background, baseline,
 *        centre line (speed only), and a rolling pixel-per-sample plot.
 *
 * Layout (side by side, top-left anchored):
 *
 *   GRAPH_X_ORIGIN                       GRAPH_X_ORIGIN + GRAPH_W*2
 *   |<---- GRAPH_W ---->|<---- GRAPH_W ---->|
 *   +-------------------+-------------------+  GRAPH_Y_ORIGIN
 *   |   Position        |   Speed           |
 *   |   [0, 2π]         |  [-max, +max]     |
 *   +-------------------+-------------------+  GRAPH_Y_ORIGIN + GRAPH_H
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
#define GRAPH_Y_ORIGIN   40       /* top edge of both graphs (px)       */
#define GRAPH_W          400      /* width of each graph (px)           */
#define GRAPH_H          200      /* height of each graph (px)          */

/* Speed saturation - tune based on observed motor behaviour */
#define GRAPH_SPEED_MAX_RAD_S  25.0f

/* -------------------------------------------------------------------
 * Colours
 * ------------------------------------------------------------------- */
#define GRAPH_COLOR_BG       COLOR_BLACK
#define GRAPH_COLOR_AXIS     COLOR_GRAY
#define GRAPH_COLOR_POSITION COLOR_GREEN
#define GRAPH_COLOR_SPEED    COLOR_CYAN
#define GRAPH_COLOR_ERASE    COLOR_BLACK   /* column erase colour */

/* -------------------------------------------------------------------
 * API
 * ------------------------------------------------------------------- */

/**
 * Draw the static graph backgrounds, baseline, and speed centre line.
 * Call once after vga_dma_enable().
 * @param vga  Initialised VGA driver handle.
 */
void graph_init(vga_dma_t *vga);

/**
 * Plot one sample on both graphs and advance the rolling x index.
 * Call every plant tick (1 ms) or at a decimated rate.
 * @param vga      Initialised VGA driver handle.
 * @param position Current motor position in radians [0, 2π).
 * @param speed    Current motor speed in rad/s (can be negative).
 */
void graph_update(vga_dma_t *vga, float position, float speed);

#endif /* _GRAPH_H_INCLUDED */
