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
 * Input method tile and page, for the IBus input methods. The tile
 * switches between the two the user ticked on the page, as the panel
 * indicator does; a row on the page switches to that input method.
 */

#include "config.h"

#include <glib/gi18n-lib.h>

#include "shopno-qs-features.h"
#include "shopno-qs-ibus.h"
#include "shopno-qs-tile.h"
#include "shopno-qs-util.h"

#define PAGE_NAME  "input-method"
#define ENGINE_KEY "shopno-qs-engine"

static const gchar * const settings_commands[] =
{
  "ibus-setup",
  NULL
};

typedef struct
{
  ShopnoQsWindow   *window;
  ShopnoQsSettings *settings;
  ShopnoQsIBus     *ibus;

  GtkWidget        *tile;
  GtkWidget        *list;
} InputMethodTile;



static void
input_method_tick_clicked (GtkButton       *button,
                           InputMethodTile *input_method)
{
  const gchar *name = g_object_get_data (G_OBJECT (button), ENGINE_KEY);

  shopno_qs_ibus_set_preferred (input_method->ibus, input_method->settings, name,
                                !shopno_qs_ibus_is_preferred (input_method->ibus, input_method->settings, name));
}



/* A tick at the end of the row: greyed out until the user picks the
 * input method for quick switching */
static GtkWidget *
input_method_tick_new (InputMethodTile          *input_method,
                       const ShopnoQsIBusEngine *engine,
                       gboolean                  preferred,
                       gboolean                  full)
{
  GtkWidget *button;

  button = gtk_button_new_from_icon_name ("object-select-symbolic", GTK_ICON_SIZE_MENU);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button), "shopno-qs-row-tick");
  if (preferred)
    gtk_style_context_add_class (gtk_widget_get_style_context (button), "checked");

  /* Only two: untick one to pick another */
  gtk_widget_set_sensitive (button, preferred || !full);
  gtk_widget_set_tooltip_text (button,
                               preferred
                               ? _("Remove from quick switching")
                               : full
                               ? _("Two input methods are already picked for quick switching")
                               : _("Use for quick switching from the panel"));

  g_object_set_data_full (G_OBJECT (button), ENGINE_KEY, g_strdup (engine->name), g_free);
  g_signal_connect (button, "clicked", G_CALLBACK (input_method_tick_clicked), input_method);

  return button;
}



static void
input_method_update (InputMethodTile *input_method)
{
  ShopnoQsTile             *tile = SHOPNO_QS_TILE (input_method->tile);
  const ShopnoQsIBusEngine *current;
  GList                    *children;
  gchar                   **preferred;
  guint                     n_engines;
  gboolean                  full;

  n_engines = shopno_qs_ibus_get_n_engines (input_method->ibus);
  current = shopno_qs_ibus_get_current_engine (input_method->ibus);

  shopno_qs_tile_set_label (tile, current != NULL ? current->longname : _("Input method"));

  /* Shown with a single input method too, so people find where to add
   * more; the panel button waits for two */
  shopno_qs_window_set_tile_present (input_method->window, input_method->tile,
                                     shopno_qs_ibus_is_connected (input_method->ibus));
  if (n_engines < 2)
    shopno_qs_tile_set_tooltip (tile, _("Add input methods in IBus Preferences"));

  /* The page: each input method, the current one in bold, with a tick
   * on the two the panel switches between */
  children = gtk_container_get_children (GTK_CONTAINER (input_method->list));
  g_list_free_full (children, (GDestroyNotify) gtk_widget_destroy);

  preferred = shopno_qs_ibus_get_preferred (input_method->ibus, input_method->settings);
  full = g_strv_length (preferred) >= 2;

  for (guint i = 0; i < n_engines; i++)
    {
      const ShopnoQsIBusEngine *engine = shopno_qs_ibus_get_engine (input_method->ibus, i);
      gboolean                  is_preferred;
      GtkWidget                *row;
      const gchar              *subtitle = engine->language;

      /* "English (US)" says the language already */
      if (subtitle != NULL && g_str_has_prefix (engine->longname, subtitle))
        subtitle = NULL;

      is_preferred = g_strv_contains ((const gchar * const *) preferred, engine->name);

      row = gtk_list_box_row_new ();
      gtk_container_add (GTK_CONTAINER (row),
                         shopno_qs_row_new ("input-keyboard-symbolic", engine->longname, subtitle,
                                            input_method_tick_new (input_method, engine, is_preferred, full)));
      g_object_set_data_full (G_OBJECT (row), ENGINE_KEY, g_strdup (engine->name), g_free);
      if (current != NULL && g_strcmp0 (engine->name, current->name) == 0)
        gtk_style_context_add_class (gtk_widget_get_style_context (row), "current");

      gtk_widget_show (row);
      gtk_container_add (GTK_CONTAINER (input_method->list), row);
    }

  g_strfreev (preferred);
}



static void
input_method_row_activated (GtkListBox      *list,
                            GtkListBoxRow   *row,
                            InputMethodTile *input_method)
{
  shopno_qs_ibus_set_current (input_method->ibus, g_object_get_data (G_OBJECT (row), ENGINE_KEY));
}



/* With fewer than two input methods there is nothing to pick from, so
 * the tile opens IBus Preferences to add more */
static gboolean
input_method_open_setup (InputMethodTile *input_method)
{
  if (shopno_qs_ibus_get_n_engines (input_method->ibus) >= 2)
    return FALSE;

  if (!shopno_qs_launch (GTK_WIDGET (input_method->window), settings_commands))
    g_warning ("Failed to run \"%s\": not found", settings_commands[0]);

  return TRUE;
}



static void
input_method_details (InputMethodTile *input_method)
{
  if (!input_method_open_setup (input_method))
    shopno_qs_window_show_page (input_method->window, PAGE_NAME);
}



/* Like the panel indicator; until two input methods are ticked, the
 * page shows how to pick them */
static void
input_method_toggled (InputMethodTile *input_method)
{
  if (!input_method_open_setup (input_method)
      && !shopno_qs_ibus_switch (input_method->ibus, input_method->settings))
    shopno_qs_window_show_page (input_method->window, PAGE_NAME);
}



static void
input_method_free (gpointer data)
{
  InputMethodTile *input_method = data;

  g_signal_handlers_disconnect_by_data (input_method->ibus, input_method);
  g_signal_handlers_disconnect_by_data (input_method->settings, input_method);
  g_object_unref (input_method->ibus);
  g_free (input_method);
}



void
shopno_qs_input_method_attach (ShopnoQsWindow *window)
{
  InputMethodTile *input_method = g_new0 (InputMethodTile, 1);
  GtkWidget       *page;

  input_method->window = window;
  input_method->settings = shopno_qs_window_get_settings (window);
  input_method->ibus = shopno_qs_ibus_get_default ();
  g_object_set_data_full (G_OBJECT (window), "shopno-qs-input-method", input_method, input_method_free);

  input_method->tile = shopno_qs_tile_new ("input-keyboard-symbolic", _("Input method"), TRUE);
  g_signal_connect_swapped (input_method->tile, "toggled", G_CALLBACK (input_method_toggled), input_method);
  g_signal_connect_swapped (input_method->tile, "details", G_CALLBACK (input_method_details), input_method);
  shopno_qs_window_add_tile (window, SHOPNO_QS_TILE_INPUT_METHOD, input_method->tile);

  page = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

  input_method->list = gtk_list_box_new ();
  gtk_list_box_set_selection_mode (GTK_LIST_BOX (input_method->list), GTK_SELECTION_NONE);
  gtk_style_context_add_class (gtk_widget_get_style_context (input_method->list), "shopno-qs-list");
  gtk_style_context_add_class (gtk_widget_get_style_context (input_method->list), "shopno-qs-input-methods");
  g_signal_connect (input_method->list, "row-activated", G_CALLBACK (input_method_row_activated), input_method);
  gtk_box_pack_start (GTK_BOX (page), input_method->list, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (page),
                      shopno_qs_link_new (GTK_WIDGET (window), _("More input method settings"), settings_commands),
                      FALSE, FALSE, 0);

  shopno_qs_window_add_page (window, PAGE_NAME, _("Input method"), page);

  g_signal_connect_swapped (input_method->ibus, "changed", G_CALLBACK (input_method_update), input_method);
  g_signal_connect_swapped (input_method->settings, "notify::ibus-preferred",
                            G_CALLBACK (input_method_update), input_method);

  input_method_update (input_method);
}
