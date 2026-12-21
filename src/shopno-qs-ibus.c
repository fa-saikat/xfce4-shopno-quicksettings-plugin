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
 * the flyout tile. IBus applies the keyboard layout of an xkb: engine
 * itself, so switching is all the plugin has to do.
 */

#include "config.h"

#include <string.h>

#include <ibus.h>

#include "shopno-qs-ibus.h"

/* IBus Preferences keeps the added input methods here */
#define GENERAL_SCHEMA  "org.freedesktop.ibus.general"
#define PRELOAD_KEY     "preload-engines"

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

  /* Per connection, cancelled when ibus-daemon goes away */
  GCancellable *cancellable;

  /* Every installed engine, by name; filled once per connection */
  GHashTable   *all;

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
  g_free (engine);
}



static ShopnoQsIBusEngine *
shopno_qs_ibus_engine_new (IBusEngineDesc *desc)
{
  ShopnoQsIBusEngine *engine = g_new0 (ShopnoQsIBusEngine, 1);
  const gchar        *symbol = ibus_engine_desc_get_symbol (desc);
  const gchar        *language = ibus_engine_desc_get_language (desc);

  engine->name = g_strdup (ibus_engine_desc_get_name (desc));
  engine->longname = g_strdup (ibus_engine_desc_get_longname (desc));
  if (engine->longname == NULL || *engine->longname == '\0')
    {
      g_free (engine->longname);
      engine->longname = g_strdup (engine->name);
    }

  if (language != NULL && *language != '\0' && g_strcmp0 (language, "other") != 0)
    engine->language = ibus_get_language_name (language);

  /* Like IBus's own panel: the engine's symbol, else its language code */
  if (symbol != NULL && *symbol != '\0')
    engine->symbol = g_strdup (symbol);
  else if (engine->language != NULL)
    engine->symbol = g_utf8_strup (language, MIN (strlen (language), 2));
  else
    engine->symbol = g_utf8_strup (engine->longname, MIN (strlen (engine->longname), 2));

  return engine;
}



static void
shopno_qs_ibus_changed (ShopnoQsIBus *self)
{
  IBusEngineDesc *desc = NULL;

  g_clear_pointer (&self->current_engine, shopno_qs_ibus_engine_free);
  if (self->all != NULL && self->current != NULL)
    desc = g_hash_table_lookup (self->all, self->current);
  if (desc != NULL)
    self->current_engine = shopno_qs_ibus_engine_new (desc);

  g_signal_emit (self, signals[CHANGED], 0);
}



/* The added input methods, as IBus Preferences lists them */
static void
shopno_qs_ibus_update_engines (ShopnoQsIBus *self)
{
  gchar **names;

  g_ptr_array_set_size (self->engines, 0);

  if (self->all != NULL && self->general != NULL)
    {
      names = g_settings_get_strv (self->general, PRELOAD_KEY);
      for (guint i = 0; names[i] != NULL; i++)
        {
          IBusEngineDesc *desc = g_hash_table_lookup (self->all, names[i]);

          if (desc != NULL && shopno_qs_ibus_lookup (self, names[i]) == NULL)
            g_ptr_array_add (self->engines, shopno_qs_ibus_engine_new (desc));
        }
      g_strfreev (names);
    }

  shopno_qs_ibus_changed (self);
}



static void
shopno_qs_ibus_engines_listed (GObject      *source,
                               GAsyncResult *result,
                               gpointer      data)
{
  ShopnoQsIBus *self;
  GError       *error = NULL;
  GList        *list;

  list = ibus_bus_list_engines_async_finish (IBUS_BUS (source), result, &error);
  if (error != NULL)
    {
      if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        g_warning ("Failed to list the IBus input methods: %s", error->message);
      g_error_free (error);
      return;
    }

  self = SHOPNO_QS_IBUS (data);

  g_clear_pointer (&self->all, g_hash_table_unref);
  self->all = g_hash_table_new_full (g_str_hash, g_str_equal, NULL, g_object_unref);
  for (GList *l = list; l != NULL; l = l->next)
    g_hash_table_replace (self->all, (gpointer) ibus_engine_desc_get_name (l->data), l->data);
  g_list_free (list);

  shopno_qs_ibus_update_engines (self);
}



static void
shopno_qs_ibus_set_current_name (ShopnoQsIBus *self,
                                 const gchar  *name)
{
  if (g_strcmp0 (self->current, name) == 0)
    return;

  g_free (self->current);
  self->current = g_strdup (name);
  shopno_qs_ibus_changed (self);
}



static void
shopno_qs_ibus_global_engine_got (GObject      *source,
                                  GAsyncResult *result,
                                  gpointer      data)
{
  IBusEngineDesc *desc;
  GError         *error = NULL;

  desc = ibus_bus_get_global_engine_async_finish (IBUS_BUS (source), result, &error);
  if (error != NULL)
    {
      if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        g_warning ("Failed to get the current IBus input method: %s", error->message);
      g_error_free (error);
      return;
    }

  /* Documented as not ours, but IBus hands over a new floating object */
  if (desc != NULL)
    {
      g_object_ref_sink (desc);
      shopno_qs_ibus_set_current_name (SHOPNO_QS_IBUS (data), ibus_engine_desc_get_name (desc));
      g_object_unref (desc);
    }
}



static void
shopno_qs_ibus_global_engine_changed (IBusBus      *bus,
                                      const gchar  *name,
                                      ShopnoQsIBus *self)
{
  shopno_qs_ibus_set_current_name (self, name);
}



static void
shopno_qs_ibus_connected (ShopnoQsIBus *self)
{
  g_cancellable_cancel (self->cancellable);
  g_clear_object (&self->cancellable);
  self->cancellable = g_cancellable_new ();

  ibus_bus_list_engines_async (self->bus, -1, self->cancellable,
                               shopno_qs_ibus_engines_listed, self);
  ibus_bus_get_global_engine_async (self->bus, -1, self->cancellable,
                                    shopno_qs_ibus_global_engine_got, self);
}



static void
shopno_qs_ibus_disconnected (ShopnoQsIBus *self)
{
  g_cancellable_cancel (self->cancellable);
  g_clear_object (&self->cancellable);
  g_clear_pointer (&self->all, g_hash_table_unref);
  g_clear_pointer (&self->current, g_free);

  shopno_qs_ibus_update_engines (self);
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

  g_clear_pointer (&self->all, g_hash_table_unref);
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
      g_signal_connect_swapped (self->general, "changed::" PRELOAD_KEY,
                                G_CALLBACK (shopno_qs_ibus_update_engines), self);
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

  return ibus->all != NULL && ibus_bus_is_connected (ibus->bus);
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



const gchar *
shopno_qs_ibus_get_current (ShopnoQsIBus *ibus)
{
  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), NULL);

  return ibus->current;
}



const ShopnoQsIBusEngine *
shopno_qs_ibus_get_current_engine (ShopnoQsIBus *ibus)
{
  g_return_val_if_fail (SHOPNO_IS_QS_IBUS (ibus), NULL);

  return ibus->current_engine;
}



static void
shopno_qs_ibus_global_engine_set (GObject      *source,
                                  GAsyncResult *result,
                                  gpointer      data)
{
  GError *error = NULL;

  if (!ibus_bus_set_global_engine_async_finish (IBUS_BUS (source), result, &error))
    {
      if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        g_warning ("Failed to switch the IBus input method: %s", error->message);
      g_error_free (error);
    }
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
                                    shopno_qs_ibus_global_engine_set, NULL);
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
            && !g_strv_contains ((const gchar * const *) preferred->pdata, chosen[i]))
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
