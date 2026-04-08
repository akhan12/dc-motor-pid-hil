/*****************************************************************//**
 * @file graph.c
 *
 * @brief Simple two-panel strip-chart graph overlay on the VGA
 *        frame buffer.
 *********************************************************************/

#include "graph.h"

/* Rolling x index - shared across both graphs */
static int g_graph_x = 0;

/* -------------------------------------------------------------------
 * Internal helpers
 * ------------------------------------------------------------------- */

/* Map position [0, 2pi) to a y pixel within the position graph.
 * 0 rad -> bottom, 2pi -> top. */
static int pos_to_y(float position)
{
    float norm = position / 6.2831853f;   /* [0, 1) */
    /* Clamp in case of floating point overshoot */
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;
    /* Invert: y=0 is top of screen. Clamp to inner bounds to avoid
     * landing on the axis row which is never erased. */
    return GRAPH_Y_ORIGIN + GRAPH_H - 2 - (int)(norm * (GRAPH_H - 3));
}

/* Map speed [-max, +max] to a y pixel within the speed graph.
 * +max -> top, 0 -> centre, -max -> bottom. */
static int spd_to_y(float speed)
{
    int x_offset = GRAPH_W;   /* speed graph starts one width across */
    float norm;
    int centre;

    if (speed >  GRAPH_SPEED_MAX_RAD_S) speed =  GRAPH_SPEED_MAX_RAD_S;
    if (speed < -GRAPH_SPEED_MAX_RAD_S) speed = -GRAPH_SPEED_MAX_RAD_S;

    norm   = speed / GRAPH_SPEED_MAX_RAD_S;   /* [-1, 1] */
    centre = GRAPH_Y_ORIGIN + GRAPH_H / 2;
    (void)x_offset;

    /* Invert: positive speed goes upward. Clamp to inner bounds to avoid
     * landing on the top/bottom axis rows which are never erased. */
    return centre - (int)(norm * (GRAPH_H / 2.0f - 2.0f));
}

/* -------------------------------------------------------------------
 * Public functions
 * ------------------------------------------------------------------- */
void graph_init(vga_dma_t *vga)
{
    int spd_x = GRAPH_X_ORIGIN + GRAPH_W;   /* speed graph left edge */
    int centre_y = GRAPH_Y_ORIGIN + GRAPH_H / 2;
    int x;

    /* Black backgrounds */
    vga_dma_fill_rect(vga,
                      GRAPH_X_ORIGIN, GRAPH_Y_ORIGIN,
                      GRAPH_X_ORIGIN + GRAPH_W * 2 - 1, GRAPH_Y_ORIGIN + GRAPH_H - 1,
                      GRAPH_COLOR_BG);

    /* Baseline - bottom of both graphs */
    for (x = GRAPH_X_ORIGIN; x < GRAPH_X_ORIGIN + GRAPH_W * 2; x++)
        vga_dma_set_pixel(vga, x, GRAPH_Y_ORIGIN + GRAPH_H - 1, GRAPH_COLOR_AXIS);

    /* Top border - top of both graphs */
    for (x = GRAPH_X_ORIGIN; x < GRAPH_X_ORIGIN + GRAPH_W * 2; x++)
        vga_dma_set_pixel(vga, x, GRAPH_Y_ORIGIN, GRAPH_COLOR_AXIS);

    /* Vertical divider between the two graphs */
    {
        int y;
        for (y = GRAPH_Y_ORIGIN; y < GRAPH_Y_ORIGIN + GRAPH_H; y++)
            vga_dma_set_pixel(vga, spd_x, y, GRAPH_COLOR_AXIS);
    }

    /* Centre line for speed graph (y = 0) */
    for (x = spd_x; x < spd_x + GRAPH_W; x++)
        vga_dma_set_pixel(vga, x, centre_y, GRAPH_COLOR_AXIS);

    g_graph_x = 0;
}

void graph_update(vga_dma_t *vga, float position, float speed)
{
    int abs_x_pos  = GRAPH_X_ORIGIN + g_graph_x;
    int abs_x_spd  = GRAPH_X_ORIGIN + GRAPH_W + 1 + g_graph_x;
    int y_pos      = pos_to_y(position);
    int y_spd      = spd_to_y(speed);
    int centre_y   = GRAPH_Y_ORIGIN + GRAPH_H / 2;
    int next_x     = (g_graph_x + 1) % (GRAPH_W - 1);
    int abs_nx_pos = GRAPH_X_ORIGIN + next_x;
    int abs_nx_spd = GRAPH_X_ORIGIN + GRAPH_W + 1 + next_x;
    int y;

    /* Erase current column before plotting to clear previous sweep pixel */
    for (y = GRAPH_Y_ORIGIN + 1; y < GRAPH_Y_ORIGIN + GRAPH_H - 1; y++) {
        vga_dma_set_pixel(vga, abs_x_pos, y, GRAPH_COLOR_ERASE);
        vga_dma_set_pixel(vga, abs_x_spd, y, GRAPH_COLOR_ERASE);
    }
    /* Restore centre line on current speed column after erase */
    vga_dma_set_pixel(vga, abs_x_spd, centre_y, GRAPH_COLOR_AXIS);

    /* Plot new pixels */
    vga_dma_set_pixel(vga, abs_x_pos, y_pos, GRAPH_COLOR_POSITION);
    vga_dma_set_pixel(vga, abs_x_spd, y_spd, GRAPH_COLOR_SPEED);

    /* Erase next column as a sweep marker (visible leading edge) */
    for (y = GRAPH_Y_ORIGIN + 1; y < GRAPH_Y_ORIGIN + GRAPH_H - 1; y++) {
        vga_dma_set_pixel(vga, abs_nx_pos, y, GRAPH_COLOR_ERASE);
        vga_dma_set_pixel(vga, abs_nx_spd, y, GRAPH_COLOR_ERASE);
    }
    /* Restore centre line on next speed column */
    vga_dma_set_pixel(vga, abs_nx_spd, centre_y, GRAPH_COLOR_AXIS);

    /* Advance rolling index */
    g_graph_x = next_x;
}
