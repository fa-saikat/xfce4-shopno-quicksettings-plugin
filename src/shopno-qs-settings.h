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

#ifndef __SHOPNO_QS_SETTINGS_H__
#define __SHOPNO_QS_SETTINGS_H__

#include <glib-object.h>

G_BEGIN_DECLS

/* Night light color temperature in kelvin; 6500 K is neutral */
#define SHOPNO_QS_NIGHT_LIGHT_MIN     1500
#define SHOPNO_QS_NIGHT_LIGHT_MAX     6000
#define SHOPNO_QS_NIGHT_LIGHT_DEFAULT 4000

#define SHOPNO_TYPE_QS_SETTINGS (shopno_qs_settings_get_type ())
G_DECLARE_FINAL_TYPE (ShopnoQsSettings, shopno_qs_settings, SHOPNO, QS_SETTINGS, GObject)

ShopnoQsSettings *shopno_qs_settings_new             (void);

gboolean          shopno_qs_settings_get_enable_blur (ShopnoQsSettings *settings);

gboolean          shopno_qs_settings_get_night_light (ShopnoQsSettings *settings);
void              shopno_qs_settings_set_night_light (ShopnoQsSettings *settings,
                                                      gboolean          night_light);
guint             shopno_qs_settings_get_night_light_temperature (ShopnoQsSettings *settings);

gboolean          shopno_qs_settings_is_tile_hidden  (ShopnoQsSettings *settings,
                                                      const gchar      *id);
void              shopno_qs_settings_set_tile_hidden (ShopnoQsSettings *settings,
                                                      const gchar      *id,
                                                      gboolean          hidden);

/* Tray apps shown on the panel, by their StatusNotifierItem id or
 * XEmbed window class; the
 * others wait in the overflow flyout, as on Windows 11 */
gboolean          shopno_qs_settings_is_tray_pinned  (ShopnoQsSettings *settings,
                                                      const gchar      *id);
void              shopno_qs_settings_set_tray_pinned (ShopnoQsSettings *settings,
                                                      const gchar      *id,
                                                      gboolean          pinned);

/* Tray apps not shown at all, such as nm-applet, whose job the plugin
 * does. Hidden wins over pinned. */
gboolean          shopno_qs_settings_is_tray_hidden  (ShopnoQsSettings *settings,
                                                      const gchar      *id);
void              shopno_qs_settings_set_tray_hidden (ShopnoQsSettings *settings,
                                                      const gchar      *id,
                                                      gboolean          hidden);

/* The IBus input methods the panel indicator switches between, by
 * engine name. Not chosen until first set, so a default can apply. */
const gchar * const *shopno_qs_settings_get_ibus_preferred        (ShopnoQsSettings    *settings);
gboolean             shopno_qs_settings_get_ibus_preferred_chosen (ShopnoQsSettings    *settings);
void                 shopno_qs_settings_set_ibus_preferred        (ShopnoQsSettings    *settings,
                                                                   const gchar * const *preferred);

G_END_DECLS

#endif /* !__SHOPNO_QS_SETTINGS_H__ */
