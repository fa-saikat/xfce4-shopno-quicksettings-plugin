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
 * IBus input methods: the ones the user added in IBus Preferences, the
 * current one, and switching between them, for the panel indicator and
 * the flyout tile.
 */

#include "config.h"

#include <string.h>

#include <ibus.h>

#include "shopno-qs-ibus.h"

/* IBus Preferences keeps its settings here */
#define GENERAL_SCHEMA      "org.freedesktop.ibus.general"
#define PRELOAD_KEY         "preload-engines"
#define SYSTEM_LAYOUT_KEY   "use-system-keyboard-layout"

/* At most this many input methods to switch between, as on Windows */
#define N_PREFERRED 2

enum
{
  CHANGED,
  N_SIGNALS
};

struct _ShopnoQsIBus
{
  GObject       __parent__;

  IBusBus      *bus;
  GSettings    *general;
  gboolean      has_system_layout_key;

  /* Per connection, cancelled when ibus-daemon goes away */
  GCancellable *cancellable;

  /* The list has come in on this connection */
  gboolean      listed;

  /* ShopnoQsIBusEngine, in the order of IBus Preferences */
  GPtrArray    *engines;
  gchar        *current;

  /* The current one, also when it is not in the list */
  ShopnoQsIBusEngine *current_engine;
};

static guint         signals[N_SIGNALS];
static ShopnoQsIBus *default_ibus = NULL;

G_DEFINE_TYPE (ShopnoQsIBus, shopno_qs_ibus, G_TYPE_OBJECT)



static void
shopno_qs_ibus_engine_free (gpointer data)
{
  ShopnoQsIBusEngine *engine = data;

  g_free (engine->name);
  g_free (engine->longname);
  g_free (engine->language);
  g_free (engine->symbol);
  g_free (engine->layout);
  g_free (engine->layout_variant);
  g_free (engine->layout_option);
  g_free (engine);
}



static ShopnoQsIBusEngine *
shopno_qs_ibus_engine_copy (const ShopnoQsIBusEngine *engine)
{
  ShopnoQsIBusEngine *copy = g_new0 (ShopnoQsIBusEngine, 1);

  copy->name = g_strdup (engine->name);
  copy->longname = g_strdup (engine->longname);
  copy->language = g_strdup (engine->language);
  copy->symbol = g_strdup (engine->symbol);
  copy->layout = g_strdup (engine->layout);
  copy->layout_variant = g_strdup (engine->layout_variant);
  copy->layout_option = g_strdup (engine->layout_option);

  return copy;
}



/* The first two characters, in capitals; not bytes, so that a name
 * in another script is not cut in the middle of a character */
static gchar *
shopno_qs_ibus_symbol_from (const gchar *text)
{
  gchar *start = g_utf8_substring (text, 0, 2);
  gchar *symbol = g_utf8_strup (start, -1);

  g_free (start);

  return symbol;
}



/* NULL for an engine without a name, which cannot be switched to */
static ShopnoQsIBusEngine *
shopno_qs_ibus_engine_new (IBusEngineDesc *desc)
{
  ShopnoQsIBusEngine *engine;
  const gchar        *name = ibus_engine_desc_get_name (desc);
  const gchar        *longname = ibus_engine_desc_get_longname (desc);
  const gchar        *symbol = ibus_engine_desc_get_symbol (desc);
  const gchar        *language = ibus_engine_desc_get_language (desc);

  if (name == NULL || *name == '\0')
    return NULL;

  engine = g_new0 (ShopnoQsIBusEngine, 1);
  engine->name = g_strdup (name);
  engine->longname = g_strdup (longname != NULL && *longname != '\0' ? longname : name);

  if (language != NULL && *language != '\0' && g_strcmp0 (language, "other") != 0)
    engine->language = ibus_get_language_name (language);

  /* Like IBus's own panel: the engine's symbol, else its language code */
  if (symbol != NULL && *symbol != '\0')
    engine->symbol = g_strdup (symbol);
  else if (engine->language != NULL)
    engine->symbol = shopno_qs_ibus_symbol_from (language);
  else
    engine->symbol = shopno_qs_ibus_symbol_from (engine->longname);

  engine->layout = g_strdup (ibus_engine_desc_get_layout (desc));
  engine->layout_variant = g_strdup (ibus_engine_desc_get_layout_variant (desc));
  engine->layout_option = g_strdup (ibus_engine_desc_get_layout_option (desc));

  return engine;
}



static void
shopno_qs_ibus_global_engine_got (GObject      *source,
                                  GAsyncResult *result,
                                  gpointer      data)
{
  ShopnoQsIBus             *self;
  IBusEngineDesc           *desc;
  GError                   *error = NULL;
  const ShopnoQsIBusEngine *engine;

  desc = ibus_bus_get_global_engine_async_finish (IBUS_BUS (source), result, &error);
  if (error != NULL)
    {
      if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        g_warning ("Failed to get the current IBus input method: %s", error->message);
      g_error_free (error);
      return;
    }
  if (desc == NULL)
    return;

  self = SHOPNO_QS_IBUS (data);

  /* Documented as not ours, but IBus hands over a new floating object */
  g_object_ref_sink (desc);
  if (ibus_engine_desc_get_name (desc) != NULL)
    {
      g_free (self->current);
      self->current = g_strdup (ibus_engine_desc_get_name (desc));

      g_clear_pointer (&self->current_engine, shopno_qs_ibus_engine_free);
      engine = shopno_qs_ibus_lookup (self, self->current);
      self->current_engine = engine != NULL ? shopno_qs_ibus_engine_copy (engine)
                                            : shopno_qs_ibus_engine_new (desc);

      g_signal_emit (self, signals[CHANGED], 0);
    }
  g_object_unref (desc);
}



/* Keeps the details of the current input method up to date; for one
 * that is not in the list, asks IBus for them */
static void
shopno_qs_ibus_update_current (ShopnoQsIBus *self)
{
  const ShopnoQsIBusEngine *engine = shopno_qs_ibus_lookup (self, self->current);

  if (engine != NULL)
    {
      g_clear_pointer (&self->current_engine, shopno_qs_ibus_engine_free);
      self->current_engine = shopno_qs_ibus_engine_copy (engine);
    }
  else if (self->current_engine == NULL
           || g_strcmp0 (self->current_engine->name, self->current) != 0)
    {
      g_clear_pointer (&self->current_engine, shopno_qs_ibus_engine_free);
      if (self->current != NULL && self->cancellable != NULL)
        ibus_bus_get_global_engine_async (self->bus, -1, self->cancellable,
                                          shopno_qs_ibus_global_engine_got, self);
    }

  g_signal_emit (self, signals[CHANGED], 0);
}



static void
shopno_qs_ibus_engines_listed (GObject      *source,
                               GAsyncResult *result,
                               gpointer      data)
{
  ShopnoQsIBus *self;
  GError       *error = NULL;
  GList        *list;
  GHashTable   *installed;
  gchar       **names;

  list = ibus_bus_list_engines_async_finish (IBUS_BUS (source), result, &error);
  if (error != NULL)
    {
      if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        g_warning ("Failed to list the IBus input methods: %s", error->message);
      g_error_free (error);
      return;
    }

  self = SHOPNO_QS_IBUS (data);

  /* Every installed engine comes, nearly a thousand with the keyboard
   * layouts; keep only the ones added in IBus Preferences */
  installed = g_hash_table_new (g_str_hash, g_str_equal);
  for (GList *l = list; l != NULL; l = l->next)
    if (ibus_engine_desc_get_name (l->data) != NULL)
      g_hash_table_replace (installed, (gpointer) ibus_engine_desc_get_name (l->data), l->data);

  g_ptr_array_set_size (self->engines, 0);
  names = self->general != NULL ? g_settings_get_strv (self->general, PRELOAD_KEY) : NULL;
  for (guint i = 0; names != NULL && names[i] != NULL; i++)
    {
      IBusEngineDesc     *desc = g_hash_table_lookup (installed, names[i]);
      ShopnoQsIBusEngine *engine;

      if (desc != NULL && shopno_qs_ibus_lookup (self, names[i]) == NULL
          && (engine = shopno_qs_ibus_engine_new (desc)) != NULL)
        g_ptr_array_add (self->engines, engine);
    }
  g_strfreev (names);

  g_hash_table_unref (installed);
  g_list_free_full (list, g_object_unref);

  self->listed = TRUE;
  shopno_qs_ibus_update_current (self);
}



/* The added input methods changed in IBus Preferences */
static void
shopno_qs_ibus_list_engines (ShopnoQsIBus *self)
{
  if (self->cancellable != NULL)
    ibus_bus_list_engines_async (self->bus, -1, self->cancellable,
                                 shopno_qs_ibus_engines_listed, self);
}



static void
shopno_qs_ibus_global_engine_changed (IBusBus      *bus,
                                      const gchar  *name,
                                      ShopnoQsIBus *self)
{
  if (g_strcmp0 (self->current, name) == 0)
    return;

  g_free (self->current);
  self->current = g_strdup (name);
  shopno_qs_ibus_update_current (self);
}



static void
shopno_qs_ibus_connected (ShopnoQsIBus *self)
{
  g_cancellable_cancel (self->cancellable);
  g_clear_object (&self->cancellable);
  self->cancellable = g_cancellable_new ();
  self->listed = FALSE;

  shopno_qs_ibus_list_engines (self);
  ibus_bus_get_global_engine_async (self->bus, -1, self->cancellable,
                                    shopno_qs_ibus_global_engine_got, self);
}



static void
shopno_qs_ibus_disconnected (ShopnoQsIBus *self)
{
  g_cancellable_cancel (self->cancellable);
  g_clear_object (&self->cancellable);
  self->listed = FALSE;

  g_ptr_array_set_size (self->engines, 0);
  g_clear_pointer (&self->current, g_free);
  g_clear_pointer (&self->current_engine, shopno_qs_ibus_engine_free);

  g_signal_emit (self, signals[CHANGED], 0);
}



static void
shopno_qs_ibus_finalize (GObject *object)
{
  ShopnoQsIBus *self = SHOPNO_QS_IBUS (object);

  g_cancellable_cancel (self->cancellable);
  g_clear_object (&self->cancellable);

  if (self->general != NULL)
    {
      g_signal_handlers_disconnect_by_data (self->general, self);
      g_object_unref (self->general);
    }

  g_signal_handlers_disconnect_by_data (self->bus, self);
  g_object_unref (self->bus);

  g_ptr_array_unref (self->engines);
  g_free (self->current);
  g_clear_pointer (&self->current_engine, shopno_qs_ibus_engine_free);

  G_OBJECT_CLASS (shopno_qs_ibus_parent_class)->finalize (object);
}



static void
shopno_qs_ibus_class_init (ShopnoQsIBusClass *klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

  gobject_class->finalize = shopno_qs_ibus_finalize;

  signals[CHANGED] =
    g_signal_new ("changed", G_TYPE_FROM_CLASS (klass), G_SIGNAL_RUN_LAST,
                  0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}



static void
shopno_qs_ibus_init (ShopnoQsIBus *self)
{
  GSettingsSchemaSource *source = g_settings_schema_source_get_default ();
  GSettingsSchema       *schema = NULL;

  self->engines = g_ptr_array_new_with_free_func (shopno_qs_ibus_engine_free);

  /* The schema is missing when IBus is not installed */
  if (source != NULL)
    schema = g_settings_schema_source_lookup (source, GENERAL_SCHEMA, TRUE);
  if (schema != NULL)
    {
      self->general = g_settings_new (GENERAL_SCHEMA);
      self->has_system_layout_key = g_settings_schema_has_key (schema, SYSTEM_LAYOUT_KEY);
      g_signal_connect_swapped (self->general, "changed::" PRELOAD_KEY,
                                G_CALLBACK (shopno_qs_ibus_list_engines), self);
      g_settings_schema_unref (schema);
    }

  ibus_init ();

  /* Connects in the background, and again when ibus-daemon restarts */
  self->bus = ibus_bus_new_async ();
  ibus_bus_set_watch_ibus_signal (self->bus, TRUE);
  g_signal_connect_swapped (self->bus, "connected",
                            G_CALLBACK (shopno_qs_ibus_connected), self);
  g_signal_connect_swapped (self->bus, "disconnected",
                            G_CALLBACK (shopno_qs_ibus_disconnected), self);
  g_signal_connect (self->bus, "global-engine-changed",
                    G_CALLBACK (shopno_qs_ibus_global_engine_changed), self);

  if (ibus_bus_is_connected (self->bus))
    shopno_qs_ibus_connected (self);
}



ShopnoQsIBus *
shopno_qs_ibus_get_default (void)
{
  if (default_ibus != NULL)
    return g_object_ref (default_ibus);

  default_ibus = g_object_new (SHOPNO_TYPE_QS_IBUS, NULL);
  g_object_add_weak_pointer (G_OBJECT (default_ibus), (gpointer *) &default_ibus);

  return default_ibus;
}



gboolean
shopno_qs_ibus_is_connected (ShopnoQsIBus *ibus)
{
  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), FALSE);

  return ibus->listed && ibus_bus_is_connected (ibus->bus);
}



guint
shopno_qs_ibus_get_n_engines (ShopnoQsIBus *ibus)
{
  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), 0);

  return ibus->engines->len;
}



const ShopnoQsIBusEngine *
shopno_qs_ibus_get_engine (ShopnoQsIBus *ibus,
                           guint         index)
{
  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), NULL);
  g_return_val_if_fail (index < ibus->engines->len, NULL);

  return g_ptr_array_index (ibus->engines, index);
}



const ShopnoQsIBusEngine *
shopno_qs_ibus_lookup (ShopnoQsIBus *ibus,
                       const gchar  *name)
{
  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), NULL);

  for (guint i = 0; name != NULL && i < ibus->engines->len; i++)
    {
      ShopnoQsIBusEngine *engine = g_ptr_array_index (ibus->engines, i);

      if (strcmp (engine->name, name) == 0)
        return engine;
    }

  return NULL;
}



const ShopnoQsIBusEngine *
shopno_qs_ibus_get_current_engine (ShopnoQsIBus *ibus)
{
  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), NULL);

  return ibus->current_engine;
}



static gboolean
shopno_qs_ibus_is_set (const gchar *value)
{
  return value != NULL && *value != '\0' && strcmp (value, "default") != 0;
}



/* IBus leaves the keyboard layout alone when another program switches
 * the input method; its own switcher and `ibus engine` then run
 * setxkbmap with the engine's layout, so the plugin does the same.
 * NULL when there is nothing to run. */
static gchar **
shopno_qs_ibus_setxkbmap_argv (ShopnoQsIBus             *self,
                               const ShopnoQsIBusEngine *engine)
{
  GPtrArray *argv;

  if (engine == NULL
      || (self->has_system_layout_key && g_settings_get_boolean (self->general, SYSTEM_LAYOUT_KEY)))
    return NULL;

  argv = g_ptr_array_new ();
  g_ptr_array_add (argv, g_strdup ("setxkbmap"));
  if (shopno_qs_ibus_is_set (engine->layout))
    {
      g_ptr_array_add (argv, g_strdup ("-layout"));
      g_ptr_array_add (argv, g_strdup (engine->layout));
    }
  if (shopno_qs_ibus_is_set (engine->layout_variant))
    {
      g_ptr_array_add (argv, g_strdup ("-variant"));
      g_ptr_array_add (argv, g_strdup (engine->layout_variant));
    }
  /* Added to the user's own options, which `ibus engine` would clear */
  if (shopno_qs_ibus_is_set (engine->layout_option))
    {
      g_ptr_array_add (argv, g_strdup ("-option"));
      g_ptr_array_add (argv, g_strdup (engine->layout_option));
    }
  g_ptr_array_add (argv, NULL);

  if (argv->len == 2)
    {
      g_ptr_array_free (argv, TRUE);
      return NULL;
    }

  return (gchar **) g_ptr_array_free (argv, FALSE);
}



static void
shopno_qs_ibus_global_engine_set (GObject      *source,
                                  GAsyncResult *result,
                                  gpointer      data)
{
  gchar **argv = data;
  GError *error = NULL;

  if (!ibus_bus_set_global_engine_async_finish (IBUS_BUS (source), result, &error))
    {
      if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        g_warning ("Failed to switch the IBus input method: %s", error->message);
      g_error_free (error);
    }
  else if (argv != NULL
           && !g_spawn_async (NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, &error))
    {
      g_warning ("Failed to set the keyboard layout: %s", error->message);
      g_error_free (error);
    }

  g_strfreev (argv);
}



void
shopno_qs_ibus_set_current (ShopnoQsIBus *ibus,
                            const gchar  *name)
{
  g_return_if_fail (SHOPNO_IS_QS_IBUS (ibus));
  g_return_if_fail (name != NULL);

  if (!shopno_qs_ibus_is_connected (ibus))
    return;

  /* The indicator and tile follow once IBus reports the change */
  ibus_bus_set_global_engine_async (ibus->bus, name, -1, ibus->cancellable,
                                    shopno_qs_ibus_global_engine_set,
                                    shopno_qs_ibus_setxkbmap_argv (ibus, shopno_qs_ibus_lookup (ibus, name)));
}



gchar **
shopno_qs_ibus_get_preferred (ShopnoQsIBus     *ibus,
                              ShopnoQsSettings *settings)
{
  const gchar * const *chosen;
  GPtrArray           *preferred;

  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), NULL);
  g_return_val_if_fail (SHOPNO_IS_QS_SETTINGS (settings), NULL);

  preferred = g_ptr_array_new ();

  if (!shopno_qs_settings_get_ibus_preferred_chosen (settings) && ibus->engines->len == N_PREFERRED)
    {
      for (guint i = 0; i < ibus->engines->len; i++)
        g_ptr_array_add (preferred, g_strdup (((ShopnoQsIBusEngine *) g_ptr_array_index (ibus->engines, i))->name));
    }
  else
    {
      chosen = shopno_qs_settings_get_ibus_preferred (settings);
      for (guint i = 0; chosen[i] != NULL && preferred->len < N_PREFERRED; i++)
        if (shopno_qs_ibus_lookup (ibus, chosen[i]) != NULL
            && !g_ptr_array_find_with_equal_func (preferred, chosen[i], g_str_equal, NULL))
          g_ptr_array_add (preferred, g_strdup (chosen[i]));
    }

  g_ptr_array_add (preferred, NULL);

  return (gchar **) g_ptr_array_free (preferred, FALSE);
}



gboolean
shopno_qs_ibus_is_preferred (ShopnoQsIBus     *ibus,
                             ShopnoQsSettings *settings,
                             const gchar      *name)
{
  gchar  **preferred;
  gboolean is_preferred;

  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), FALSE);

  preferred = shopno_qs_ibus_get_preferred (ibus, settings);
  is_preferred = name != NULL && g_strv_contains ((const gchar * const *) preferred, name);
  g_strfreev (preferred);

  return is_preferred;
}



void
shopno_qs_ibus_set_preferred (ShopnoQsIBus     *ibus,
                              ShopnoQsSettings *settings,
                              const gchar      *name,
                              gboolean          preferred)
{
  gchar    **current;
  GPtrArray *list;

  g_return_if_fail (SHOPNO_IS_QS_IBUS (ibus));
  g_return_if_fail (SHOPNO_IS_QS_SETTINGS (settings));
  g_return_if_fail (name != NULL);

  /* Starts from what is in effect, so unticking one of two input
   * methods that were ticked by default keeps the other */
  current = shopno_qs_ibus_get_preferred (ibus, settings);
  if (g_strv_contains ((const gchar * const *) current, name) == preferred
      || (preferred && g_strv_length (current) >= N_PREFERRED))
    {
      g_strfreev (current);
      return;
    }

  list = g_ptr_array_new ();
  for (guint i = 0; current[i] != NULL; i++)
    if (strcmp (current[i], name) != 0)
      g_ptr_array_add (list, current[i]);
  if (preferred)
    g_ptr_array_add (list, (gpointer) name);
  g_ptr_array_add (list, NULL);

  shopno_qs_settings_set_ibus_preferred (settings, (const gchar * const *) list->pdata);

  g_ptr_array_free (list, TRUE);
  g_strfreev (current);
}



void
shopno_qs_ibus_keep_preferred (ShopnoQsIBus     *ibus,
                               ShopnoQsSettings *settings)
{
  gchar **preferred;

  g_return_if_fail (SHOPNO_IS_QS_IBUS (ibus));
  g_return_if_fail (SHOPNO_IS_QS_SETTINGS (settings));

  if (!shopno_qs_ibus_is_connected (ibus)
      || shopno_qs_settings_get_ibus_preferred_chosen (settings)
      || ibus->engines->len != N_PREFERRED)
    return;

  preferred = shopno_qs_ibus_get_preferred (ibus, settings);
  shopno_qs_settings_set_ibus_preferred (settings, (const gchar * const *) preferred);
  g_strfreev (preferred);
}



gboolean
shopno_qs_ibus_switch (ShopnoQsIBus     *ibus,
                       ShopnoQsSettings *settings)
{
  gchar  **preferred;
  gboolean possible;

  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), FALSE);

  preferred = shopno_qs_ibus_get_preferred (ibus, settings);
  possible = g_strv_length (preferred) == N_PREFERRED;
  if (possible)
    shopno_qs_ibus_set_current (ibus, g_strcmp0 (ibus->current, preferred[0]) == 0
                                      ? preferred[1] : preferred[0]);
  g_strfreev (preferred);

  return possible;
}
