/*****************************************************************//**
 * @file graph.c
 *
 * @brief Three-panel strip-chart graph overlay on the VGA frame buffer.
 *********************************************************************/

#include "graph.h"

/* Rolling x index - shared across all graphs */
static int g_graph_x = 0;

/* -------------------------------------------------------------------
 * Internal helpers
 * ------------------------------------------------------------------- */

/* Map position [0, 2pi) to a y pixel within the position graph.
 * 0 rad -> bottom, 2pi -> top. */
static int pos_to_y(float position)
{
    float norm = position / 6.2831853f;
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;
    /* Invert: y=0 is top of screen. Clamp to inner bounds. */
    return GRAPH_Y_ORIGIN + GRAPH_H - 2 - (int)(norm * (GRAPH_H - 3));
}

/* Map a signed value [-max, +max] to a y pixel.
 * +max -> top, 0 -> centre, -max -> bottom. */
static int centred_to_y(float value, float max)
{
    float norm;
    int centre = GRAPH_Y_ORIGIN + GRAPH_H / 2;

    if (value >  max) value =  max;
    if (value < -max) value = -max;

    norm = value / max;   /* [-1, 1] */
    /* Invert: positive goes upward. Clamp to inner bounds. */
    return centre - (int)(norm * (GRAPH_H / 2.0f - 2.0f));
}

/* -------------------------------------------------------------------
 * Public functions
 * ------------------------------------------------------------------- */
void graph_init(vga_dma_t *vga)
{
    int spd_x = GRAPH_X_ORIGIN + GRAPH_W;       /* speed graph left edge */
    int err_x = GRAPH_X_ORIGIN + GRAPH_W * 2;   /* error graph left edge */
    int centre_y = GRAPH_Y_ORIGIN + GRAPH_H / 2;
    int x, y;

    /* Black background across all three panels */
    vga_dma_fill_rect(vga,
                      GRAPH_X_ORIGIN, GRAPH_Y_ORIGIN,
                      GRAPH_X_ORIGIN + GRAPH_W * 3 - 1, GRAPH_Y_ORIGIN + GRAPH_H - 1,
                      GRAPH_COLOR_BG);

    /* Baseline and top border across all three panels */
    for (x = GRAPH_X_ORIGIN; x < GRAPH_X_ORIGIN + GRAPH_W * 3; x++) {
        vga_dma_set_pixel(vga, x, GRAPH_Y_ORIGIN + GRAPH_H - 1, GRAPH_COLOR_AXIS);
        vga_dma_set_pixel(vga, x, GRAPH_Y_ORIGIN, GRAPH_COLOR_AXIS);
    }

    /* Vertical dividers */
    for (y = GRAPH_Y_ORIGIN; y < GRAPH_Y_ORIGIN + GRAPH_H; y++) {
        vga_dma_set_pixel(vga, spd_x, y, GRAPH_COLOR_AXIS);
        vga_dma_set_pixel(vga, err_x, y, GRAPH_COLOR_AXIS);
    }

    /* Centre lines for speed and error graphs */
    for (x = spd_x; x < spd_x + GRAPH_W; x++)
        vga_dma_set_pixel(vga, x, centre_y, GRAPH_COLOR_AXIS);
    for (x = err_x; x < err_x + GRAPH_W; x++)
        vga_dma_set_pixel(vga, x, centre_y, GRAPH_COLOR_AXIS);

    g_graph_x = 0;
}

void graph_update(vga_dma_t *vga, float position, float speed, float error)
{
    int abs_x_pos  = GRAPH_X_ORIGIN + g_graph_x;
    int abs_x_spd  = GRAPH_X_ORIGIN + GRAPH_W + 1 + g_graph_x;
    int abs_x_err  = GRAPH_X_ORIGIN + GRAPH_W * 2 + 1 + g_graph_x;
    int y_pos      = pos_to_y(position);
    int y_spd      = centred_to_y(speed, GRAPH_SPEED_MAX_RAD_S);
    int y_err      = centred_to_y(error, GRAPH_ERROR_MAX);
    int centre_y   = GRAPH_Y_ORIGIN + GRAPH_H / 2;
    int next_x     = (g_graph_x + 1) % (GRAPH_W - 1);
    int abs_nx_pos = GRAPH_X_ORIGIN + next_x;
    int abs_nx_spd = GRAPH_X_ORIGIN + GRAPH_W + 1 + next_x;
    int abs_nx_err = GRAPH_X_ORIGIN + GRAPH_W * 2 + 1 + next_x;
    int y;

    /* Erase current column across all three panels */
    for (y = GRAPH_Y_ORIGIN + 1; y < GRAPH_Y_ORIGIN + GRAPH_H - 1; y++) {
        vga_dma_set_pixel(vga, abs_x_pos, y, GRAPH_COLOR_ERASE);
        vga_dma_set_pixel(vga, abs_x_spd, y, GRAPH_COLOR_ERASE);
        vga_dma_set_pixel(vga, abs_x_err, y, GRAPH_COLOR_ERASE);
    }
    /* Restore centre lines after erase */
    vga_dma_set_pixel(vga, abs_x_spd, centre_y, GRAPH_COLOR_AXIS);
    vga_dma_set_pixel(vga, abs_x_err, centre_y, GRAPH_COLOR_AXIS);

    /* Plot new pixels */
    vga_dma_set_pixel(vga, abs_x_pos, y_pos, GRAPH_COLOR_POSITION);
    vga_dma_set_pixel(vga, abs_x_spd, y_spd, GRAPH_COLOR_SPEED);
    vga_dma_set_pixel(vga, abs_x_err, y_err, GRAPH_COLOR_ERROR);

    /* Erase next column as sweep marker */
    for (y = GRAPH_Y_ORIGIN + 1; y < GRAPH_Y_ORIGIN + GRAPH_H - 1; y++) {
        vga_dma_set_pixel(vga, abs_nx_pos, y, GRAPH_COLOR_ERASE);
        vga_dma_set_pixel(vga, abs_nx_spd, y, GRAPH_COLOR_ERASE);
        vga_dma_set_pixel(vga, abs_nx_err, y, GRAPH_COLOR_ERASE);
    }
    /* Restore centre lines on next column */
    vga_dma_set_pixel(vga, abs_nx_spd, centre_y, GRAPH_COLOR_AXIS);
    vga_dma_set_pixel(vga, abs_nx_err, centre_y, GRAPH_COLOR_AXIS);

    /* Advance rolling index */
    g_graph_x = next_x;
}
