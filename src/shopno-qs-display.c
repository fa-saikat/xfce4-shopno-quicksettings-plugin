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
 * Display tile and layout page, like the Windows 11 Project menu: use
 * only the monitor the flyout is on, mirror the monitors, or extend to
 * the right or left of it.
 *
 * Layouts are applied by xfsettingsd, as Xfce's own display settings do,
 * so they survive a login. A new layout first goes into a profile of its
 * own; only when the user keeps it does it replace the Default profile.
 * Without an answer, the previous layout comes back.
 */

#include "config.h"

#include <math.h>
#include <string.h>

#include <glib/gi18n-lib.h>
#include <gdk/gdkx.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xrandr.h>
#include <xfconf/xfconf.h>

#include "shopno-qs-display-layout.h"
#include "shopno-qs-features.h"
#include "shopno-qs-tile.h"
#include "shopno-qs-util.h"

#define PAGE_NAME  "display"
#define LAYOUT_KEY "shopno-qs-layout"

/* xfsettingsd's channel, profile names and properties */
#define CHANNEL             "displays"
#define DEFAULT_SCHEME      "Default"
#define TRIAL_SCHEME        "ShopnoQuickSettings"
#define APPLY_PROP          "/Schemes/Apply"
#define ACTIVE_PROFILE_PROP "/ActiveProfile"
#define SETTINGS_DAEMON     "org.xfce.SettingsDaemon"

/* How long the user has to keep a new layout, as on Windows */
#define CONFIRM_SECONDS 15

/* A new layout takes a few screen changes to settle. Wait for them to
 * stop, but not forever. */
#define SETTLE_DELAY   700
#define SETTLE_TIMEOUT 5000

/* xfsettingsd reads the trial profile when told to apply it, so it is
 * removed only a while later */
#define CLEANUP_DELAY 5

static const gchar * const settings_commands[] =
{
  "xfce4-display-settings",
  NULL
};

static const struct
{
  ShopnoQsLayout layout;
  const gchar   *icon_name;
  const gchar   *label;
}
layouts[] =
{
  { SHOPNO_QS_LAYOUT_SINGLE, "video-single-display-symbolic", N_("This monitor only") },
  { SHOPNO_QS_LAYOUT_MIRROR, "view-mirror-symbolic", N_("Mirror") },
  { SHOPNO_QS_LAYOUT_EXTEND_RIGHT, "video-joined-displays-symbolic", N_("Extend right") },
  { SHOPNO_QS_LAYOUT_EXTEND_LEFT, "video-joined-displays-symbolic", N_("Extend left") },
};

typedef struct
{
  ShopnoQsWindow        *window;
  GdkScreen             *screen;
  XfconfChannel         *channel;
  guint                  watch_id;
  gboolean               daemon;

  GtkWidget             *tile;
  GtkWidget             *list;

  ShopnoQsDisplayOutput *outputs;
  guint                  n_outputs;
  guint                  current;
  guint                  main;
  ShopnoQsLayout         layout;

  /* A layout being tried, until the user keeps it or it is reverted */
  ShopnoQsDisplayOutput *trial;
  guint                  n_trial;
  ShopnoQsDisplayState  *before;
  ShopnoQsDisplayState  *after;
  gulong                 trial_output;
  gchar                 *old_profile;
  guint                  settle_id;
  guint                  settle_timeout_id;
  guint                  countdown_id;
  gint                   countdown;
  GtkWidget             *dialog;

  /* The profile to show as active once the trial profile is gone */
  gchar                 *cleanup_profile;
  guint                  cleanup_id;
} DisplayTile;



/*
 * Reading the outputs
 */

/* VR headsets and the like are not part of the desktop */
static gboolean
display_is_non_desktop (Display  *xdisplay,
                        RROutput  output)
{
  Atom     atom = XInternAtom (xdisplay, "non-desktop", True);
  Atom     type;
  gint     format;
  gulong   n_items, bytes_after;
  guchar  *data = NULL;
  gboolean non_desktop = FALSE;

  if (atom == None)
    return FALSE;

  if (XRRGetOutputProperty (xdisplay, output, atom, 0, 1, False, False, AnyPropertyType,
                            &type, &format, &n_items, &bytes_after, &data) == Success
      && type == XA_INTEGER && format == 32 && n_items == 1)
    non_desktop = *(long *) data != 0;

  if (data != NULL)
    XFree (data);

  return non_desktop;
}



static gchar *
display_property (const gchar *scheme,
                  const gchar *output,
                  const gchar *name)
{
  if (name == NULL)
    return g_strdup_printf ("/%s/%s", scheme, output);

  return g_strdup_printf ("/%s/%s/%s", scheme, output, name);
}



/* An output that is off gets what Xfce last saved for it when turned
 * on, else its preferred mode */
static void
display_load_saved (XfconfChannel         *channel,
                    ShopnoQsDisplayOutput *output)
{
  ShopnoQsDisplayState *state = &output->state;
  gchar                *property;
  gchar                *resolution;
  gchar                *reflection;
  gdouble               rate;
  gint                  rotation;

  state->mode = output->preferred >= 0 ? output->preferred : 0;
  state->rotation = 0;
  state->reflection = 0;
  state->scale = 1.0;

  if (channel == NULL)
    return;

  property = display_property (DEFAULT_SCHEME, output->name, "Resolution");
  resolution = xfconf_channel_get_string (channel, property, NULL);
  g_free (property);

  property = display_property (DEFAULT_SCHEME, output->name, "RefreshRate");
  rate = xfconf_channel_get_double (channel, property, 0.0);
  g_free (property);

  for (guint m = 0; resolution != NULL && m < output->n_modes; m++)
    {
      gchar *size = g_strdup_printf ("%dx%d", output->modes[m].width, output->modes[m].height);
      gboolean found = g_strcmp0 (size, resolution) == 0
                       && rint (output->modes[m].rate * 100) == rint (rate * 100);

      g_free (size);
      if (found)
        {
          state->mode = (gint) m;
          break;
        }
    }
  g_free (resolution);

  property = display_property (DEFAULT_SCHEME, output->name, "Rotation");
  rotation = xfconf_channel_get_int (channel, property, 0);
  if (rotation == 90 || rotation == 180 || rotation == 270)
    state->rotation = rotation;
  g_free (property);

  property = display_property (DEFAULT_SCHEME, output->name, "Reflection");
  reflection = xfconf_channel_get_string (channel, property, "0");
  if (strchr (reflection, 'X') != NULL)
    state->reflection |= SHOPNO_QS_REFLECT_X;
  if (strchr (reflection, 'Y') != NULL)
    state->reflection |= SHOPNO_QS_REFLECT_Y;
  g_free (reflection);
  g_free (property);

  /* Xfce 4.18 keeps the scale in Scale/X */
  property = display_property (DEFAULT_SCHEME, output->name, "Scale/X");
  state->scale = xfconf_channel_get_double (channel, property, 0.0);
  g_free (property);
  if (state->scale <= 0.0)
    {
      property = display_property (DEFAULT_SCHEME, output->name, "Scale");
      state->scale = xfconf_channel_get_double (channel, property, 1.0);
      g_free (property);
    }
  if (state->scale <= 0.0)
    state->scale = 1.0;
}



static void
display_load_crtc (Display               *xdisplay,
                   XRRCrtcInfo           *crtc_info,
                   RRCrtc                 crtc,
                   ShopnoQsDisplayOutput *output)
{
  ShopnoQsDisplayState      *state = &output->state;
  XRRCrtcTransformAttributes *transform = NULL;

  state->active = TRUE;
  state->x = crtc_info->x;
  state->y = crtc_info->y;
  state->mode = -1;

  for (guint m = 0; m < output->n_modes; m++)
    if (output->modes[m].id == crtc_info->mode)
      state->mode = (gint) m;

  if (crtc_info->rotation & RR_Rotate_90)
    state->rotation = 90;
  else if (crtc_info->rotation & RR_Rotate_180)
    state->rotation = 180;
  else if (crtc_info->rotation & RR_Rotate_270)
    state->rotation = 270;

  if (crtc_info->rotation & RR_Reflect_X)
    state->reflection |= SHOPNO_QS_REFLECT_X;
  if (crtc_info->rotation & RR_Reflect_Y)
    state->reflection |= SHOPNO_QS_REFLECT_Y;

  state->scale = 1.0;
  if (XRRGetCrtcTransform (xdisplay, crtc, &transform) && transform != NULL)
    {
      state->scale = XFixedToDouble (transform->currentTransform.matrix[0][0]);
      XFree (transform);
    }
  if (state->scale <= 0.0)
    state->scale = 1.0;
}



static ShopnoQsDisplayOutput *
display_read_outputs (DisplayTile *display,
                      guint   *n_outputs)
{
  GdkDisplay         *gdisplay = gdk_screen_get_display (display->screen);
  Display            *xdisplay = GDK_DISPLAY_XDISPLAY (gdisplay);
  Window              root = GDK_WINDOW_XID (gdk_screen_get_root_window (display->screen));
  XRRScreenResources *resources;
  RROutput            primary;
  GArray             *outputs = g_array_new (FALSE, TRUE, sizeof (ShopnoQsDisplayOutput));

  gdk_x11_display_error_trap_push (gdisplay);

  /* The current resources, without probing the outputs again */
  resources = XRRGetScreenResourcesCurrent (xdisplay, root);
  primary = XRRGetOutputPrimary (xdisplay, root);

  for (gint i = 0; resources != NULL && i < resources->noutput; i++)
    {
      XRROutputInfo         *info = XRRGetOutputInfo (xdisplay, resources, resources->outputs[i]);
      XRRCrtcInfo           *crtc_info = NULL;
      ShopnoQsDisplayOutput  output = { 0 };

      if (info == NULL)
        continue;

      if (info->connection != RR_Connected || info->nmode == 0
          || display_is_non_desktop (xdisplay, resources->outputs[i]))
        {
          XRRFreeOutputInfo (info);
          continue;
        }

      /* Named as in xfconf, the way xfsettingsd names them */
      output.id = resources->outputs[i];
      output.name = g_strndup (info->name, info->nameLen);
      g_strcanon (output.name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_<>", '_');
      output.primary = resources->outputs[i] == primary;
      output.preferred = -1;
      output.modes = g_new0 (ShopnoQsDisplayMode, info->nmode);

      for (gint j = 0; j < info->nmode; j++)
        for (gint k = 0; k < resources->nmode; k++)
          {
            XRRModeInfo         *mode_info = &resources->modes[k];
            ShopnoQsDisplayMode *mode = &output.modes[output.n_modes];

            if (mode_info->id != info->modes[j])
              continue;

            mode->id = mode_info->id;
            mode->width = (gint) mode_info->width;
            mode->height = (gint) mode_info->height;
            if (mode_info->hTotal != 0 && mode_info->vTotal != 0)
              mode->rate = (gdouble) mode_info->dotClock / ((gdouble) mode_info->hTotal * mode_info->vTotal);

            if (j < info->npreferred && output.preferred < 0)
              output.preferred = (gint) output.n_modes;

            output.n_modes++;
            break;
          }

      if (info->crtc != None)
        crtc_info = XRRGetCrtcInfo (xdisplay, resources, info->crtc);

      if (crtc_info != NULL && crtc_info->mode != None)
        display_load_crtc (xdisplay, crtc_info, info->crtc, &output);
      else
        display_load_saved (display->channel, &output);

      if (crtc_info != NULL)
        XRRFreeCrtcInfo (crtc_info);
      XRRFreeOutputInfo (info);

      if (output.n_modes == 0)
        {
          g_free (output.name);
          g_free (output.modes);
          continue;
        }

      g_array_append_val (outputs, output);
    }

  if (resources != NULL)
    XRRFreeScreenResources (resources);

  gdk_x11_display_error_trap_pop_ignored (gdisplay);

  *n_outputs = outputs->len;

  return (ShopnoQsDisplayOutput *) (gpointer) g_array_free (outputs, FALSE);
}



/* The output under the flyout, else the primary one, else any that is on */
static guint
display_find_current (DisplayTile *display)
{
  GdkMonitor *monitor = shopno_qs_window_get_monitor (display->window);
  gulong      id = monitor != NULL ? gdk_x11_monitor_get_output (monitor) : None;

  for (guint i = 0; i < display->n_outputs; i++)
    if (display->outputs[i].id == id && display->outputs[i].state.active)
      return i;

  for (guint i = 0; i < display->n_outputs; i++)
    if (display->outputs[i].primary && display->outputs[i].state.active)
      return i;

  for (guint i = 0; i < display->n_outputs; i++)
    if (display->outputs[i].state.active)
      return i;

  return 0;
}



/* The output Extend right and left are seen from. It must not depend on
 * where the outputs are or where the flyout is, or picking Extend right
 * could make the layout read as Extend left: the primary output, else a
 * laptop's built-in screen, else the first one RandR lists. */
static guint
display_find_main (DisplayTile *display)
{
  static const gchar *const built_in[] = { "eDP", "LVDS", "DSI" };

  for (guint i = 0; i < display->n_outputs; i++)
    if (display->outputs[i].primary)
      return i;

  for (guint i = 0; i < display->n_outputs; i++)
    for (guint j = 0; j < G_N_ELEMENTS (built_in); j++)
      if (g_str_has_prefix (display->outputs[i].name, built_in[j]))
        return i;

  return 0;
}



/*
 * Applying layouts through xfsettingsd
 */

static void
display_write (DisplayTile                 *display,
               const gchar                 *scheme,
               const ShopnoQsDisplayOutput *outputs,
               guint                        n_outputs,
               const ShopnoQsDisplayState  *states)
{
  XfconfChannel *channel = display->channel;

  for (guint i = 0; i < n_outputs; i++)
    {
      const ShopnoQsDisplayOutput *output = &outputs[i];
      const ShopnoQsDisplayState  *state = &states[i];
      const ShopnoQsDisplayMode   *mode;
      gchar                       *property;
      gchar                       *value;
      gboolean                     old_scale;

      /* The output's own property holds its name for people. Keep the
       * one Xfce found in the monitor's EDID. */
      property = display_property (DEFAULT_SCHEME, output->name, NULL);
      value = xfconf_channel_get_string (channel, property, output->name);
      g_free (property);
      property = display_property (scheme, output->name, NULL);
      xfconf_channel_set_string (channel, property, value);
      g_free (property);
      g_free (value);

      /* Read before Active, and for every output: which one is primary
       * stays as it is */
      property = display_property (scheme, output->name, "Primary");
      xfconf_channel_set_bool (channel, property, output->primary);
      g_free (property);

      property = display_property (scheme, output->name, "Active");
      xfconf_channel_set_bool (channel, property, state->active);
      g_free (property);

      if (!state->active || state->mode < 0)
        continue;

      mode = &output->modes[state->mode];

      property = display_property (scheme, output->name, "Resolution");
      value = g_strdup_printf ("%dx%d", mode->width, mode->height);
      xfconf_channel_set_string (channel, property, value);
      g_free (value);
      g_free (property);

      property = display_property (scheme, output->name, "RefreshRate");
      xfconf_channel_set_double (channel, property, mode->rate);
      g_free (property);

      property = display_property (scheme, output->name, "Rotation");
      xfconf_channel_set_int (channel, property, state->rotation);
      g_free (property);

      property = display_property (scheme, output->name, "Reflection");
      if (state->reflection == (SHOPNO_QS_REFLECT_X | SHOPNO_QS_REFLECT_Y))
        xfconf_channel_set_string (channel, property, "XY");
      else if (state->reflection == SHOPNO_QS_REFLECT_X)
        xfconf_channel_set_string (channel, property, "X");
      else if (state->reflection == SHOPNO_QS_REFLECT_Y)
        xfconf_channel_set_string (channel, property, "Y");
      else
        xfconf_channel_set_string (channel, property, "0");
      g_free (property);

      property = display_property (scheme, output->name, "Scale");
      xfconf_channel_set_double (channel, property, state->scale);
      g_free (property);

      /* Xfce 4.18 reads Scale/X and Scale/Y instead; write them where
       * Xfce saved them */
      property = display_property (DEFAULT_SCHEME, output->name, "Scale/X");
      old_scale = xfconf_channel_has_property (channel, property);
      g_free (property);
      if (old_scale)
        {
          property = display_property (scheme, output->name, "Scale/X");
          xfconf_channel_set_double (channel, property, state->scale);
          g_free (property);
          property = display_property (scheme, output->name, "Scale/Y");
          xfconf_channel_set_double (channel, property, state->scale);
          g_free (property);
        }

      property = display_property (scheme, output->name, "Position/X");
      xfconf_channel_set_int (channel, property, state->x);
      g_free (property);

      property = display_property (scheme, output->name, "Position/Y");
      xfconf_channel_set_int (channel, property, state->y);
      g_free (property);
    }
}



static gboolean
display_cleanup (gpointer data)
{
  DisplayTile *display = data;
  gchar       *profile;

  display->cleanup_id = 0;

  xfconf_channel_reset_property (display->channel, "/" TRIAL_SCHEME, TRUE);

  /* xfsettingsd names the trial profile as the active one */
  profile = xfconf_channel_get_string (display->channel, ACTIVE_PROFILE_PROP, NULL);
  if (g_strcmp0 (profile, TRIAL_SCHEME) == 0 && display->cleanup_profile != NULL)
    xfconf_channel_set_string (display->channel, ACTIVE_PROFILE_PROP, display->cleanup_profile);
  g_free (profile);

  g_clear_pointer (&display->cleanup_profile, g_free);

  return G_SOURCE_REMOVE;
}



/* Puts the states in the trial profile and has xfsettingsd apply it */
static void
display_apply_trial (DisplayTile                 *display,
                     const ShopnoQsDisplayOutput *outputs,
                     guint                        n_outputs,
                     const ShopnoQsDisplayState  *states)
{
  if (display->cleanup_id != 0)
    {
      g_source_remove (display->cleanup_id);
      display->cleanup_id = 0;
    }

  xfconf_channel_reset_property (display->channel, "/" TRIAL_SCHEME, TRUE);
  display_write (display, TRIAL_SCHEME, outputs, n_outputs, states);
  xfconf_channel_set_string (display->channel, APPLY_PROP, TRIAL_SCHEME);
}



static void
display_end_trial (DisplayTile *display,
                   const gchar *profile)
{
  if (display->settle_id != 0)
    g_source_remove (display->settle_id);
  if (display->settle_timeout_id != 0)
    g_source_remove (display->settle_timeout_id);
  if (display->countdown_id != 0)
    g_source_remove (display->countdown_id);
  display->settle_id = display->settle_timeout_id = display->countdown_id = 0;

  if (display->dialog != NULL)
    {
      g_signal_handlers_disconnect_by_data (display->dialog, display);
      gtk_widget_destroy (display->dialog);
      display->dialog = NULL;
    }

  g_free (display->cleanup_profile);
  display->cleanup_profile = g_strdup (profile);
  display->cleanup_id = g_timeout_add_seconds (CLEANUP_DELAY, display_cleanup, display);

  shopno_qs_display_outputs_free (display->trial, display->n_trial);
  display->trial = NULL;
  display->n_trial = 0;
  g_clear_pointer (&display->before, g_free);
  g_clear_pointer (&display->after, g_free);
  g_clear_pointer (&display->old_profile, g_free);
}



static void
display_keep (DisplayTile *display)
{
  display_write (display, DEFAULT_SCHEME, display->trial, display->n_trial, display->after);
  display_end_trial (display, DEFAULT_SCHEME);
}



static void
display_revert (DisplayTile *display)
{
  gchar *profile = g_strdup (display->old_profile);

  display_apply_trial (display, display->trial, display->n_trial, display->before);
  display_end_trial (display, profile);
  g_free (profile);
}



/*
 * Dialogs
 */

/* On the monitor the flyout was on: it stays on in every layout */
static void
display_place_dialog (DisplayTile *display,
                      GtkWidget   *dialog)
{
  GdkDisplay    *gdisplay = gdk_screen_get_display (display->screen);
  GdkMonitor    *monitor = NULL;
  GdkRectangle   geometry;
  GtkRequisition size;

  for (gint i = 0; i < gdk_display_get_n_monitors (gdisplay) && monitor == NULL; i++)
    {
      GdkMonitor *candidate = gdk_display_get_monitor (gdisplay, i);

      if (gdk_x11_monitor_get_output (candidate) == display->trial_output)
        monitor = candidate;
    }

  if (monitor == NULL)
    monitor = gdk_display_get_primary_monitor (gdisplay);
  if (monitor == NULL)
    monitor = gdk_display_get_monitor (gdisplay, 0);
  if (monitor == NULL)
    return;

  gdk_monitor_get_geometry (monitor, &geometry);
  gtk_widget_get_preferred_size (dialog, NULL, &size);
  gtk_window_move (GTK_WINDOW (dialog),
                   geometry.x + (geometry.width - size.width) / 2,
                   geometry.y + (geometry.height - size.height) / 2);
}



static void
display_update_countdown (DisplayTile *display)
{
  gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (display->dialog),
                                            ngettext ("Going back to the previous settings in %d second.",
                                                      "Going back to the previous settings in %d seconds.",
                                                      display->countdown),
                                            display->countdown);
}



static gboolean
display_countdown (gpointer data)
{
  DisplayTile *display = data;

  if (--display->countdown > 0)
    {
      display_update_countdown (display);
      return G_SOURCE_CONTINUE;
    }

  display->countdown_id = 0;
  display_revert (display);

  return G_SOURCE_REMOVE;
}



static void
display_confirm_response (GtkDialog   *dialog,
                          gint         response,
                          DisplayTile *display)
{
  if (response == GTK_RESPONSE_ACCEPT)
    display_keep (display);
  else
    display_revert (display);
}



static void
display_confirm (DisplayTile *display)
{
  display->dialog = gtk_message_dialog_new (NULL, 0, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                                            "%s", _("Keep these display settings?"));
  gtk_dialog_add_buttons (GTK_DIALOG (display->dialog),
                          _("_Revert"), GTK_RESPONSE_REJECT,
                          _("_Keep changes"), GTK_RESPONSE_ACCEPT,
                          NULL);
  gtk_dialog_set_default_response (GTK_DIALOG (display->dialog), GTK_RESPONSE_ACCEPT);
  gtk_window_set_title (GTK_WINDOW (display->dialog), _("Display"));
  gtk_window_set_icon_name (GTK_WINDOW (display->dialog), "video-display");
  gtk_window_set_keep_above (GTK_WINDOW (display->dialog), TRUE);

  display->countdown = CONFIRM_SECONDS;
  display_update_countdown (display);

  g_signal_connect (display->dialog, "response", G_CALLBACK (display_confirm_response), display);
  display_place_dialog (display, display->dialog);
  gtk_window_present (GTK_WINDOW (display->dialog));

  display->countdown_id = g_timeout_add_seconds (1, display_countdown, display);
}



static void
display_show_error (DisplayTile *display)
{
  GtkWidget *dialog;

  dialog = gtk_message_dialog_new (NULL, 0, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
                                   "%s", _("Couldn't change the display layout"));
  gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (dialog), "%s",
                                            _("Xfce's settings daemon did not apply it. "
                                              "Try Xfce's display settings instead."));
  gtk_window_set_title (GTK_WINDOW (dialog), _("Display"));
  gtk_window_set_icon_name (GTK_WINDOW (dialog), "video-display");
  g_signal_connect (dialog, "response", G_CALLBACK (gtk_widget_destroy), NULL);
  display_place_dialog (display, dialog);
  gtk_window_present (GTK_WINDOW (dialog));
}



/*
 * Tile and page
 */

static gboolean display_settle (gpointer data);

static void
display_update (DisplayTile *display)
{
  ShopnoQsTile         *tile = SHOPNO_QS_TILE (display->tile);
  ShopnoQsDisplayState *plan;
  const gchar          *icon_name = "video-display-symbolic";
  const gchar          *label = _("Custom");
  gboolean              available = display->channel != NULL && display->daemon;
  GList                *children;
  gint                  width, height;

  for (guint i = 0; i < G_N_ELEMENTS (layouts); i++)
    if (layouts[i].layout == display->layout)
      {
        icon_name = layouts[i].icon_name;
        label = _(layouts[i].label);
      }

  shopno_qs_tile_set_icon_name (tile, icon_name);
  shopno_qs_tile_set_label (tile, label);
  shopno_qs_tile_set_available (tile, available,
                                display->channel == NULL
                                ? _("The settings service is not running")
                                : _("Needs the Xfce settings daemon"));
  shopno_qs_window_set_tile_present (display->window, display->tile, display->n_outputs >= 2);

  /* The page: each layout, with a tick on the current one */
  children = gtk_container_get_children (GTK_CONTAINER (display->list));
  g_list_free_full (children, (GDestroyNotify) gtk_widget_destroy);

  if (display->n_outputs < 2)
    return;

  plan = g_new (ShopnoQsDisplayState, display->n_outputs);

  for (guint i = 0; i < G_N_ELEMENTS (layouts); i++)
    {
      GtkWidget *row;
      GtkWidget *check = NULL;
      gchar     *subtitle = NULL;
      gboolean   possible;

      possible = shopno_qs_display_layout_plan (display->outputs, display->n_outputs, display->current,
                                                display->main, layouts[i].layout, plan);

      if (layouts[i].layout == SHOPNO_QS_LAYOUT_MIRROR)
        {
          if (shopno_qs_display_mirror_size (display->outputs, display->n_outputs, &width, &height))
            subtitle = g_strdup_printf ("%d × %d", width, height);
          else
            subtitle = g_strdup (_("The monitors have no resolution in common"));
        }
      else if (possible
               && (layouts[i].layout == SHOPNO_QS_LAYOUT_EXTEND_RIGHT
                   || layouts[i].layout == SHOPNO_QS_LAYOUT_EXTEND_LEFT))
        {
          GPtrArray *order = shopno_qs_display_layout_order (display->outputs, display->n_outputs,
                                                             display->main, layouts[i].layout);
          GString   *names = g_string_new (NULL);

          for (guint k = 0; k < order->len; k++)
            {
              if (k > 0)
                /* Translators: between monitor names, in left to right order */
                g_string_append (names, C_("monitor order", ", "));
              g_string_append (names, display->outputs[GPOINTER_TO_UINT (g_ptr_array_index (order, k))].name);
            }

          /* Translators: %s is a list of monitor names such as "DP-1, HDMI-1" */
          subtitle = g_strdup_printf (_("Left to right: %s"), names->str);
          g_string_free (names, TRUE);
          g_ptr_array_unref (order);
        }

      if (layouts[i].layout == display->layout)
        check = gtk_image_new_from_icon_name ("object-select-symbolic", GTK_ICON_SIZE_MENU);

      row = gtk_list_box_row_new ();
      gtk_container_add (GTK_CONTAINER (row),
                         shopno_qs_row_new (layouts[i].icon_name, _(layouts[i].label), subtitle, check));
      g_object_set_data (G_OBJECT (row), LAYOUT_KEY, GINT_TO_POINTER (layouts[i].layout));
      gtk_widget_set_sensitive (row, possible && available);
      if (layouts[i].layout == display->layout)
        gtk_style_context_add_class (gtk_widget_get_style_context (row), "current");

      gtk_widget_show (row);
      gtk_container_add (GTK_CONTAINER (display->list), row);
      g_free (subtitle);
    }

  g_free (plan);
}



static void
display_refresh (DisplayTile *display)
{
  shopno_qs_display_outputs_free (display->outputs, display->n_outputs);
  display->outputs = display_read_outputs (display, &display->n_outputs);
  display->current = display_find_current (display);
  display->main = display_find_main (display);
  display->layout = shopno_qs_display_layout_detect (display->outputs, display->n_outputs,
                                                     display->main);

  display_update (display);
}



/* Whether the screen now shows the layout being tried */
static gboolean
display_trial_applied (DisplayTile *display)
{
  for (guint i = 0; i < display->n_trial; i++)
    {
      const ShopnoQsDisplayOutput *tried = &display->trial[i];
      const ShopnoQsDisplayOutput *live = NULL;
      ShopnoQsDisplayState         expected = display->after[i];

      for (guint j = 0; j < display->n_outputs && live == NULL; j++)
        if (display->outputs[j].id == tried->id)
          live = &display->outputs[j];

      if (live == NULL)
        return FALSE;

      /* The same mode, by its id, in the live output's list */
      if (expected.active)
        {
          gulong mode_id = tried->modes[expected.mode].id;

          expected.mode = -1;
          for (guint m = 0; m < live->n_modes; m++)
            if (live->modes[m].id == mode_id)
              expected.mode = (gint) m;
        }

      if (!shopno_qs_display_state_equal (live, &live->state, &expected))
        return FALSE;
    }

  return TRUE;
}



static gboolean
display_settle (gpointer data)
{
  DisplayTile *display = data;

  if (display->settle_id != 0)
    g_source_remove (display->settle_id);
  if (display->settle_timeout_id != 0)
    g_source_remove (display->settle_timeout_id);
  display->settle_id = display->settle_timeout_id = 0;

  display_refresh (display);

  if (display_trial_applied (display))
    {
      display_confirm (display);
    }
  else
    {
      /* Put back whatever part of it was applied */
      display_revert (display);
      display_show_error (display);
    }

  return G_SOURCE_REMOVE;
}



static void
display_monitors_changed (DisplayTile *display)
{
  /* While a layout is being applied, wait for it to settle */
  if (display->trial != NULL && display->dialog == NULL)
    {
      if (display->settle_id != 0)
        g_source_remove (display->settle_id);
      display->settle_id = g_timeout_add (SETTLE_DELAY, display_settle, display);
      return;
    }

  display_refresh (display);
}



static void
display_try (DisplayTile    *display,
             ShopnoQsLayout  layout)
{
  ShopnoQsDisplayState *plan;
  gboolean              changed = FALSE;

  if (display->trial != NULL || display->channel == NULL || !display->daemon)
    return;

  display_refresh (display);

  plan = g_new (ShopnoQsDisplayState, MAX (display->n_outputs, 1));
  if (!shopno_qs_display_layout_plan (display->outputs, display->n_outputs, display->current,
                                      display->main, layout, plan))
    {
      g_free (plan);
      return;
    }

  for (guint i = 0; i < display->n_outputs; i++)
    if (!shopno_qs_display_state_equal (&display->outputs[i], &display->outputs[i].state, &plan[i]))
      changed = TRUE;

  if (!changed)
    {
      g_free (plan);
      return;
    }

  /* The trial keeps the outputs as they were before it */
  display->trial = display->outputs;
  display->n_trial = display->n_outputs;
  display->outputs = NULL;
  display->n_outputs = 0;

  display->trial_output = display->trial[display->current].id;
  display->after = plan;
  display->before = g_new (ShopnoQsDisplayState, display->n_trial);
  for (guint i = 0; i < display->n_trial; i++)
    display->before[i] = display->trial[i].state;
  display->old_profile = xfconf_channel_get_string (display->channel, ACTIVE_PROFILE_PROP, DEFAULT_SCHEME);

  display_apply_trial (display, display->trial, display->n_trial, display->after);

  gtk_widget_hide (GTK_WIDGET (display->window));
  display_refresh (display);

  display->settle_timeout_id = g_timeout_add (SETTLE_TIMEOUT, display_settle, display);
}



static void
display_row_activated (GtkListBox    *list,
                       GtkListBoxRow *row,
                       DisplayTile   *display)
{
  display_try (display, GPOINTER_TO_INT (g_object_get_data (G_OBJECT (row), LAYOUT_KEY)));
}



static void
display_details (DisplayTile *display)
{
  shopno_qs_window_show_page (display->window, PAGE_NAME);
}



static void
display_daemon_appeared (GDBusConnection *connection,
                         const gchar     *name,
                         const gchar     *owner,
                         gpointer         data)
{
  DisplayTile *display = data;

  display->daemon = TRUE;
  display_update (display);
}



static void
display_daemon_vanished (GDBusConnection *connection,
                         const gchar     *name,
                         gpointer         data)
{
  DisplayTile *display = data;

  display->daemon = FALSE;
  display_update (display);
}



static void
display_free (gpointer data)
{
  DisplayTile *display = data;

  /* Never leave a layout the user did not keep. xfsettingsd has yet to
   * read the profile that reverts it, so that one stays. */
  if (display->trial != NULL)
    {
      display_revert (display);
      g_source_remove (display->cleanup_id);
      display->cleanup_id = 0;
    }
  else if (display->cleanup_id != 0)
    {
      g_source_remove (display->cleanup_id);
      display_cleanup (display);
    }

  g_free (display->cleanup_profile);

  if (display->watch_id != 0)
    g_bus_unwatch_name (display->watch_id);

  g_signal_handlers_disconnect_by_data (display->screen, display);

  if (display->channel != NULL)
    xfconf_shutdown ();

  shopno_qs_display_outputs_free (display->outputs, display->n_outputs);
  g_free (display);
}



void
shopno_qs_display_attach (ShopnoQsWindow *window)
{
  DisplayTile *display = g_new0 (DisplayTile, 1);
  GtkWidget   *page;
  GError      *error = NULL;

  display->window = window;
  display->screen = gtk_widget_get_screen (GTK_WIDGET (window));
  g_object_set_data_full (G_OBJECT (window), "shopno-qs-display", display, display_free);

  display->tile = shopno_qs_tile_new ("video-display-symbolic", _("Display"), TRUE);
  g_signal_connect_swapped (display->tile, "toggled", G_CALLBACK (display_details), display);
  g_signal_connect_swapped (display->tile, "details", G_CALLBACK (display_details), display);
  shopno_qs_window_add_tile (window, SHOPNO_QS_TILE_DISPLAY, display->tile);

  /* Layouts need XRandR and xfsettingsd's X11 display support */
  if (!GDK_IS_X11_DISPLAY (gdk_screen_get_display (display->screen)))
    {
      shopno_qs_window_set_tile_present (window, display->tile, FALSE);
      return;
    }

  if (xfconf_init (&error))
    {
      display->channel = xfconf_channel_get (CHANNEL);
    }
  else
    {
      g_warning ("Failed to connect to xfconf: %s", error->message);
      g_error_free (error);
    }

  page = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

  display->list = gtk_list_box_new ();
  gtk_list_box_set_selection_mode (GTK_LIST_BOX (display->list), GTK_SELECTION_NONE);
  gtk_style_context_add_class (gtk_widget_get_style_context (display->list), "shopno-qs-list");
  g_signal_connect (display->list, "row-activated", G_CALLBACK (display_row_activated), display);
  gtk_box_pack_start (GTK_BOX (page), display->list, FALSE, FALSE, 0);

  gtk_box_pack_start (GTK_BOX (page),
                      shopno_qs_link_new (GTK_WIDGET (window), _("More display settings"), settings_commands),
                      FALSE, FALSE, 0);

  shopno_qs_window_add_page (window, PAGE_NAME, _("Display"), page);

  display->watch_id = g_bus_watch_name (G_BUS_TYPE_SESSION, SETTINGS_DAEMON, G_BUS_NAME_WATCHER_FLAGS_NONE,
                                        display_daemon_appeared, display_daemon_vanished,
                                        display, NULL);

  /* Monitors can be plugged in while the flyout is closed, and which
   * one it opens on decides the layout */
  g_signal_connect_swapped (display->screen, "monitors-changed",
                            G_CALLBACK (display_monitors_changed), display);
  g_signal_connect_swapped (window, "show", G_CALLBACK (display_refresh), display);

  display_refresh (display);
}
