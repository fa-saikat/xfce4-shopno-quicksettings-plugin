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

/*
 * Display layouts as in the Windows 11 Project menu, worked out from the
 * outputs alone so they do not depend on X. Positions follow xfsettingsd:
 * outputs sit in a row along the top edge, and an output's size is its
 * mode turned by its rotation and multiplied by its scale.
 */

#include "config.h"

#include <math.h>

#include "shopno-qs-display-layout.h"



void
shopno_qs_display_outputs_free (ShopnoQsDisplayOutput *outputs,
                                guint                  n_outputs)
{
  for (guint i = 0; i < n_outputs; i++)
    {
      g_free (outputs[i].name);
      g_free (outputs[i].modes);
    }

  g_free (outputs);
}



/* The size an output takes on the screen, after rotation and scale */
static void
shopno_qs_display_state_size (const ShopnoQsDisplayOutput *output,
                              const ShopnoQsDisplayState  *state,
                              gint                        *width,
                              gint                        *height)
{
  const ShopnoQsDisplayMode *mode;
  gint                       w, h;

  if (state->mode < 0 || (guint) state->mode >= output->n_modes)
    {
      *width = *height = 0;
      return;
    }

  mode = &output->modes[state->mode];
  w = mode->width;
  h = mode->height;

  if (state->rotation == 90 || state->rotation == 270)
    {
      gint swap = w;

      w = h;
      h = swap;
    }

  /* Rounded as xfsettingsd does when it sizes the screen */
  *width = (gint) round (w * state->scale);
  *height = (gint) round (h * state->scale);
}



static gboolean
shopno_qs_display_same_mode (const ShopnoQsDisplayOutput *output,
                             gint                         a,
                             gint                         b)
{
  const ShopnoQsDisplayMode *mode_a, *mode_b;

  if (a == b)
    return TRUE;

  if (a < 0 || b < 0)
    return FALSE;

  mode_a = &output->modes[a];
  mode_b = &output->modes[b];

  /* xfsettingsd compares refresh rates to two decimals */
  return mode_a->width == mode_b->width
         && mode_a->height == mode_b->height
         && rint (mode_a->rate * 100) == rint (mode_b->rate * 100);
}



gboolean
shopno_qs_display_state_equal (const ShopnoQsDisplayOutput *output,
                               const ShopnoQsDisplayState  *a,
                               const ShopnoQsDisplayState  *b)
{
  if (a->active != b->active)
    return FALSE;

  /* An output that stays off keeps whatever it had */
  if (!a->active)
    return TRUE;

  return shopno_qs_display_same_mode (output, a->mode, b->mode)
         && a->x == b->x
         && a->y == b->y
         && a->rotation == b->rotation
         && a->reflection == b->reflection
         && fabs (a->scale - b->scale) < 0.001;
}



static gint
shopno_qs_display_find_size (const ShopnoQsDisplayOutput *output,
                             gint                         width,
                             gint                         height)
{
  for (guint m = 0; m < output->n_modes; m++)
    if (output->modes[m].width == width && output->modes[m].height == height)
      return (gint) m;

  return -1;
}



gboolean
shopno_qs_display_mirror_size (const ShopnoQsDisplayOutput *outputs,
                               guint                        n_outputs,
                               gint                        *width,
                               gint                        *height)
{
  gint best_width = 0, best_height = 0;

  if (n_outputs == 0)
    return FALSE;

  for (guint m = 0; m < outputs[0].n_modes; m++)
    {
      gint     w = outputs[0].modes[m].width;
      gint     h = outputs[0].modes[m].height;
      gboolean common = TRUE;

      if ((gint64) w * h <= (gint64) best_width * best_height)
        continue;

      for (guint i = 1; i < n_outputs && common; i++)
        common = shopno_qs_display_find_size (&outputs[i], w, h) >= 0;

      if (common)
        {
          best_width = w;
          best_height = h;
        }
    }

  if (best_width == 0)
    return FALSE;

  *width = best_width;
  *height = best_height;

  return TRUE;
}



/* The mode of that size to mirror with: the one the output uses or would
 * use, else its preferred one, else the fastest */
static gint
shopno_qs_display_mirror_mode (const ShopnoQsDisplayOutput *output,
                               gint                         width,
                               gint                         height)
{
  gint best = -1;

  for (guint m = 0; m < output->n_modes; m++)
    {
      const ShopnoQsDisplayMode *mode = &output->modes[m];

      if (mode->width != width || mode->height != height)
        continue;

      if ((gint) m == output->state.mode)
        return (gint) m;

      if ((gint) m == output->preferred
          || best < 0
          || (best != output->preferred && mode->rate > output->modes[best].rate))
        best = (gint) m;
    }

  return best;
}



static gint
shopno_qs_display_compare_x (gconstpointer a,
                             gconstpointer b,
                             gpointer      user_data)
{
  const ShopnoQsDisplayOutput *outputs = user_data;
  guint                        i = GPOINTER_TO_UINT (*(gconstpointer *) a);
  guint                        j = GPOINTER_TO_UINT (*(gconstpointer *) b);

  /* Outputs that are on keep their order; the others follow them */
  if (outputs[i].state.active != outputs[j].state.active)
    return outputs[i].state.active ? -1 : 1;

  if (outputs[i].state.active && outputs[i].state.x != outputs[j].state.x)
    return outputs[i].state.x < outputs[j].state.x ? -1 : 1;

  return i < j ? -1 : (i > j ? 1 : 0);
}



/* The outputs from left to right as they are now, as indexes */
static GPtrArray *
shopno_qs_display_order (const ShopnoQsDisplayOutput *outputs,
                         guint                        n_outputs)
{
  GPtrArray *order = g_ptr_array_sized_new (n_outputs);

  for (guint i = 0; i < n_outputs; i++)
    g_ptr_array_add (order, GUINT_TO_POINTER (i));

  g_ptr_array_sort_with_data (order, shopno_qs_display_compare_x, (gpointer) outputs);

  return order;
}



ShopnoQsLayout
shopno_qs_display_layout_detect (const ShopnoQsDisplayOutput *outputs,
                                 guint                        n_outputs,
                                 guint                        main)
{
  const ShopnoQsDisplayState *here;
  GPtrArray                  *order;
  ShopnoQsLayout              layout = SHOPNO_QS_LAYOUT_CUSTOM;
  guint                       n_active = 0;
  gint                        width, height;
  gboolean                    mirrored = TRUE;
  gboolean                    in_row = TRUE;
  gint                        next_x = 0;
  gint                        row_y = 0;

  if (n_outputs < 2 || main >= n_outputs)
    return SHOPNO_QS_LAYOUT_CUSTOM;

  for (guint i = 0; i < n_outputs; i++)
    if (outputs[i].state.active)
      n_active++;

  if (n_active == 1)
    return SHOPNO_QS_LAYOUT_SINGLE;

  if (n_active < n_outputs)
    return SHOPNO_QS_LAYOUT_CUSTOM;

  /* Mirrored: all at the same place, with the same size */
  here = &outputs[main].state;
  shopno_qs_display_state_size (&outputs[main], here, &width, &height);

  for (guint i = 0; i < n_outputs && mirrored; i++)
    {
      gint w, h;

      shopno_qs_display_state_size (&outputs[i], &outputs[i].state, &w, &h);
      mirrored = outputs[i].state.x == here->x && outputs[i].state.y == here->y
                 && w == width && h == height;
    }

  if (mirrored)
    return SHOPNO_QS_LAYOUT_MIRROR;

  /* Extended: side by side along the top edge, with no gaps */
  order = shopno_qs_display_order (outputs, n_outputs);

  for (guint k = 0; k < order->len && in_row; k++)
    {
      const ShopnoQsDisplayOutput *output = &outputs[GPOINTER_TO_UINT (g_ptr_array_index (order, k))];
      gint                         w, h;

      shopno_qs_display_state_size (output, &output->state, &w, &h);

      if (k == 0)
        {
          next_x = output->state.x;
          row_y = output->state.y;
        }

      in_row = output->state.x == next_x && output->state.y == row_y;
      next_x += w;
    }

  if (in_row)
    {
      if (GPOINTER_TO_UINT (g_ptr_array_index (order, 0)) == main)
        layout = SHOPNO_QS_LAYOUT_EXTEND_RIGHT;
      else if (GPOINTER_TO_UINT (g_ptr_array_index (order, order->len - 1)) == main)
        layout = SHOPNO_QS_LAYOUT_EXTEND_LEFT;
    }

  g_ptr_array_unref (order);

  return layout;
}



GPtrArray *
shopno_qs_display_layout_order (const ShopnoQsDisplayOutput *outputs,
                                guint                        n_outputs,
                                guint                        main,
                                ShopnoQsLayout               layout)
{
  GPtrArray *order;

  if (n_outputs < 2 || main >= n_outputs
      || (layout != SHOPNO_QS_LAYOUT_EXTEND_RIGHT && layout != SHOPNO_QS_LAYOUT_EXTEND_LEFT))
    return NULL;

  for (guint i = 0; i < n_outputs; i++)
    if (outputs[i].state.mode < 0)
      return NULL;

  /* The main output at one end, the others in their order */
  order = shopno_qs_display_order (outputs, n_outputs);
  g_ptr_array_remove (order, GUINT_TO_POINTER (main));
  if (layout == SHOPNO_QS_LAYOUT_EXTEND_RIGHT)
    g_ptr_array_insert (order, 0, GUINT_TO_POINTER (main));
  else
    g_ptr_array_add (order, GUINT_TO_POINTER (main));

  return order;
}



gboolean
shopno_qs_display_layout_plan (const ShopnoQsDisplayOutput *outputs,
                               guint                        n_outputs,
                               guint                        current,
                               guint                        main,
                               ShopnoQsLayout               layout,
                               ShopnoQsDisplayState        *plan)
{
  GPtrArray *order;
  gint       width, height;
  gint       x = 0;

  if (n_outputs < 2 || current >= n_outputs || main >= n_outputs)
    return FALSE;

  for (guint i = 0; i < n_outputs; i++)
    plan[i] = outputs[i].state;

  switch (layout)
    {
    case SHOPNO_QS_LAYOUT_SINGLE:
      if (plan[current].mode < 0)
        return FALSE;

      for (guint i = 0; i < n_outputs; i++)
        plan[i].active = (i == current);

      plan[current].x = 0;
      plan[current].y = 0;
      return TRUE;

    case SHOPNO_QS_LAYOUT_MIRROR:
      if (!shopno_qs_display_mirror_size (outputs, n_outputs, &width, &height))
        return FALSE;

      /* As Xfce's own mirroring: same mode, no rotation or scaling */
      for (guint i = 0; i < n_outputs; i++)
        {
          plan[i].active = TRUE;
          plan[i].mode = shopno_qs_display_mirror_mode (&outputs[i], width, height);
          plan[i].x = 0;
          plan[i].y = 0;
          plan[i].rotation = 0;
          plan[i].reflection = 0;
          plan[i].scale = 1.0;
        }
      return TRUE;

    case SHOPNO_QS_LAYOUT_EXTEND_RIGHT:
    case SHOPNO_QS_LAYOUT_EXTEND_LEFT:
      order = shopno_qs_display_layout_order (outputs, n_outputs, main, layout);
      if (order == NULL)
        return FALSE;

      for (guint k = 0; k < order->len; k++)
        {
          guint i = GPOINTER_TO_UINT (g_ptr_array_index (order, k));

          plan[i].active = TRUE;
          plan[i].x = x;
          plan[i].y = 0;
          shopno_qs_display_state_size (&outputs[i], &plan[i], &width, &height);
          x += width;
        }

      g_ptr_array_unref (order);
      return TRUE;

    case SHOPNO_QS_LAYOUT_CUSTOM:
    default:
      return FALSE;
    }
}
