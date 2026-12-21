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

#ifndef __SHOPNO_QS_IBUS_H__
#define __SHOPNO_QS_IBUS_H__

#include <glib-object.h>

#include "shopno-qs-settings.h"

G_BEGIN_DECLS

#define SHOPNO_TYPE_QS_IBUS (shopno_qs_ibus_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoQsIBus, shopno_qs_ibus, SHOPNO, QS_IBUS, GObject)

/* One input method the user added in IBus Preferences */
typedef struct
{
  gchar *name;      /* IBus engine name, such as "xkb:us::eng" */
  gchar *longname;  /* "English (US)" */
  gchar *language;  /* "English", or NULL */
  gchar *symbol;    /* Short text for the panel, such as "EN" */

  /* The XKB layout it types with; NULL, empty or "default" if unset */
  gchar *layout;          /* "bd" */
  gchar *layout_variant;  /* "probhat" */
  gchar *layout_option;
}
ShopnoQsIBusEngine;

/* The panel indicator and the flyout tile share one connection to
 * ibus-daemon. Emits "changed" when the list, the current input method
 * or the connection changes. */
ShopnoQsIBus             *shopno_qs_ibus_get_default  (void);

/* Connected to ibus-daemon */
gboolean                  shopno_qs_ibus_is_connected (ShopnoQsIBus *ibus);

/* The input methods in IBus Preferences, in their order there */
guint                     shopno_qs_ibus_get_n_engines (ShopnoQsIBus *ibus);
const ShopnoQsIBusEngine *shopno_qs_ibus_get_engine   (ShopnoQsIBus *ibus,
                                                       guint         index);
const ShopnoQsIBusEngine *shopno_qs_ibus_lookup       (ShopnoQsIBus *ibus,
                                                       const gchar  *name);

/* Details of the current one, also when it is not in the list, or
 * NULL before IBus has said */
const ShopnoQsIBusEngine *shopno_qs_ibus_get_current_engine (ShopnoQsIBus *ibus);
void                      shopno_qs_ibus_set_current  (ShopnoQsIBus *ibus,
                                                       const gchar  *name);

/* The two input methods the indicator switches between, from the
 * settings, keeping only ones still in the list. With exactly two
 * input methods and nothing chosen yet, both. Free with g_strfreev(). */
gchar                   **shopno_qs_ibus_get_preferred (ShopnoQsIBus     *ibus,
                                                        ShopnoQsSettings *settings);
gboolean                  shopno_qs_ibus_is_preferred  (ShopnoQsIBus     *ibus,
                                                        ShopnoQsSettings *settings,
                                                        const gchar      *name);
void                      shopno_qs_ibus_set_preferred (ShopnoQsIBus     *ibus,
                                                        ShopnoQsSettings *settings,
                                                        const gchar      *name,
                                                        gboolean          preferred);

/* With exactly two input methods and nothing chosen yet, saves both as
 * chosen, so that the pair stays when a third one is added */
void                      shopno_qs_ibus_keep_preferred (ShopnoQsIBus     *ibus,
                                                         ShopnoQsSettings *settings);

/* Switches between the two preferred input methods. FALSE, and nothing
 * changes, when fewer than two are chosen. */
gboolean                  shopno_qs_ibus_switch       (ShopnoQsIBus     *ibus,
                                                       ShopnoQsSettings *settings);

G_END_DECLS

#endif /* !__SHOPNO_QS_IBUS_H__ */
