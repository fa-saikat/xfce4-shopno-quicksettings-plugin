/*
 * Copyright (C) 2026 FA Saikat
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 */

#ifndef __SHOPNO_QS_DISPLAY_LAYOUT_H__
#define __SHOPNO_QS_DISPLAY_LAYOUT_H__

#include <glib.h>

G_BEGIN_DECLS

/* The layouts the display tile offers. Any other arrangement is custom. */
typedef enum
{
  SHOPNO_QS_LAYOUT_CUSTOM,
  SHOPNO_QS_LAYOUT_SINGLE,
  SHOPNO_QS_LAYOUT_MIRROR,
  SHOPNO_QS_LAYOUT_EXTEND_RIGHT,
  SHOPNO_QS_LAYOUT_EXTEND_LEFT,
} ShopnoQsLayout;

#define SHOPNO_QS_REFLECT_X (1 << 0)
#define SHOPNO_QS_REFLECT_Y (1 << 1)

typedef struct
{
  gulong  id;
  gint    width;
  gint    height;
  gdouble rate;
} ShopnoQsDisplayMode;

/* How one output is set up. An inactive output keeps the mode, rotation
 * and scale it would get when turned on. */
typedef struct
{
  gboolean active;
  gint     mode;
  gint     x;
  gint     y;
  gint     rotation;
  guint    reflection;
  gdouble  scale;
} ShopnoQsDisplayState;

/* A connected output: its modes, largest first as RandR lists them */
typedef struct
{
  gulong               id;
  gchar               *name;
  ShopnoQsDisplayMode *modes;
  guint                n_modes;
  gint                 preferred;
  gboolean             primary;
  ShopnoQsDisplayState state;
} ShopnoQsDisplayOutput;

void           shopno_qs_display_outputs_free   (ShopnoQsDisplayOutput      *outputs,
                                                 guint                       n_outputs);

/* The size an output takes on the screen, after rotation and scale */
void           shopno_qs_display_state_size     (const ShopnoQsDisplayOutput *output,
                                                 const ShopnoQsDisplayState  *state,
                                                 gint                        *width,
                                                 gint                        *height);

gboolean       shopno_qs_display_state_equal    (const ShopnoQsDisplayOutput *output,
                                                 const ShopnoQsDisplayState  *a,
                                                 const ShopnoQsDisplayState  *b);

/* The largest resolution all outputs have. FALSE when there is none. */
gboolean       shopno_qs_display_mirror_size    (const ShopnoQsDisplayOutput *outputs,
                                                 guint                        n_outputs,
                                                 gint                        *width,
                                                 gint                        *height);

/* Which layout the outputs are in. Extend right and left are seen from
 * the main output, which does not move when the layout changes. */
ShopnoQsLayout shopno_qs_display_layout_detect  (const ShopnoQsDisplayOutput *outputs,
                                                 guint                        n_outputs,
                                                 guint                        main);

/* Fills plan, one state per output, with the layout. A single output
 * keeps the current one on; extending puts the others to the right or
 * left of the main one. FALSE when the outputs cannot be put in that
 * layout. */
gboolean       shopno_qs_display_layout_plan    (const ShopnoQsDisplayOutput *outputs,
                                                 guint                        n_outputs,
                                                 guint                        current,
                                                 guint                        main,
                                                 ShopnoQsLayout               layout,
                                                 ShopnoQsDisplayState        *plan);

/* The outputs from left to right in the layout, as indexes. NULL when
 * the outputs cannot be put in that layout. Free with g_ptr_array_unref. */
GPtrArray     *shopno_qs_display_layout_order   (const ShopnoQsDisplayOutput *outputs,
                                                 guint                        n_outputs,
                                                 guint                        main,
                                                 ShopnoQsLayout               layout);

G_END_DECLS

#endif /* !__SHOPNO_QS_DISPLAY_LAYOUT_H__ */
