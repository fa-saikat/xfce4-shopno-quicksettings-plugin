<p align="center">
  <img src="docs/screenshots/banner.png" alt="Shopno Quick Settings: a Windows 11 style quick settings flyout and tray for the Xfce panel, showing the flyout with Wi-Fi, Bluetooth, Do not disturb, Night light, Display and Input method tiles and the brightness and volume sliders">
</p>

<p align="center">
  <a href="https://github.com/fa-saikat/xfce4-shopno-quicksettings-plugin/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/fa-saikat/xfce4-shopno-quicksettings-plugin?style=for-the-badge&color=8e5bd6&labelColor=2b2b33"></a>
  <a href="https://github.com/fa-saikat/xfce4-shopno-quicksettings-plugin/actions/workflows/build.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/fa-saikat/xfce4-shopno-quicksettings-plugin/build.yml?branch=main&style=for-the-badge&label=build&labelColor=2b2b33"></a>
  <img alt="Xfce 4.18+" src="https://img.shields.io/badge/Xfce-4.18%2B-2284f2?style=for-the-badge&labelColor=2b2b33&logo=xfce&logoColor=white">
  <a href="COPYING"><img alt="License: GPL-2.0-or-later" src="https://img.shields.io/badge/license-GPL--2.0+-6b7280?style=for-the-badge&labelColor=2b2b33"></a>
</p>

<p align="center">
  <a href="#features">Features</a> ·
  <a href="#options">Options</a> ·
  <a href="#requirements">Requirements</a> ·
  <a href="#installing">Install</a> ·
  <a href="#building">Build</a> ·
  <a href="#limitations">Limitations</a> ·
  <a href="#about-the-code">About the code</a> ·
  <a href="#credits">Credits</a>
</p>

> [!NOTE]
> Shopno Quick Settings is young. It works, but expect rough edges, and please
> [report them](https://github.com/fa-saikat/xfce4-shopno-quicksettings-plugin/issues/new/choose).

> [!WARNING]
> **This project is AI-assisted.** Most of the code was written by AI,
> directed and tested by the author. See [About the code](#about-the-code).

## Why this exists

I built it for [ShopnoOS](https://github.com/fa-saikat/shopno-os), next to
[Shopno Menu](https://github.com/fa-saikat/xfce4-shopno-menu-plugin) and
[Shopno Calendar](https://github.com/fa-saikat/xfce4-shopno-calendar-plugin).
Xfce spreads these controls over separate applets (nm-applet, Blueman, the
PulseAudio plugin, the power manager plugin), each with its own icon and
menu. People coming from Windows expect one flyout. There wasn't one for
Xfce under a free license, so I made it.

It works on any distribution with Xfce 4.18 or newer.

## Features

One button on the panel, with network, volume and battery icons as on the
Windows 11 taskbar. Click it for the flyout: tiles three to a row, then the
brightness and volume sliders, then the battery and a settings button. A
tile with a chevron opens a page of its own.

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/screenshots/wifi.gif" alt="Opening the Wi-Fi page, picking a secured network, typing its password in place and connecting">
      <p><b>Wi-Fi in place.</b> Networks in range, the connected one first, then the strongest. Pick one and type the password right in the list, with no dialog. Connected networks get a <b>Disconnect</b> button.</p>
    </td>
    <td width="50%" valign="top">
      <img src="docs/screenshots/bluetooth.gif" alt="Turning Bluetooth on, opening its page and connecting a pair of headphones, which then shows its battery level">
      <p><b>Bluetooth devices.</b> Turn the adapter on, lifting an rfkill block if needed, and connect or disconnect paired devices. Headphones show their battery level, and the tile shows the device's name.</p>
    </td>
  </tr>
  <tr>
    <td colspan="2" valign="top">
      <img src="docs/screenshots/tray.gif" alt="Clicking the ^ button for the hidden tray icons, right-clicking the Blueman icon for its menu, then the screen recorder's icon for its menu" width="660">
      <p><b>The system tray, built in.</b> Other apps' tray icons sit next to the button, so Xfce's System Tray plugin isn't needed. As on Windows 11, new apps wait behind a <b>^</b> button. Click an icon to open the app, right-click for its menu, middle-click for its second action. Older XEmbed icons (ibus, Wine and Java programs) work too.</p>
    </td>
  </tr>
  <tr>
    <td valign="top">
      <img src="docs/screenshots/toggles.gif" alt="Turning Do not disturb on and off, then turning Night light on">
      <p><b>Do not disturb and Night light.</b> Hold back notification popups from xfce4-notifyd, or warm the screen color. Night light stays on across restarts.</p>
    </td>
    <td valign="top">
      <img src="docs/screenshots/display.gif" alt="Opening the Display page with This monitor only, Mirror at 1920 × 1080, Extend right ticked with DP-5 then HDMI-0, and Extend left">
      <p><b>Multi-monitor layouts.</b> Shown while two or more monitors are connected: this monitor only, mirror, or extend right or left. Every change asks whether to keep it, and goes back by itself after 15 seconds.</p>
    </td>
  </tr>
  <tr>
    <td valign="top">
      <img src="docs/screenshots/input-method.gif" alt="Clicking EN on the panel to switch to Avro Phonetic, shown as BN, and back, then opening the Input method page and switching between Avro Phonetic and English (US) there">
      <p><b>Input methods.</b> With IBus, a button on the panel shows the current input method and switches between the two you pick, and the tile's page lists them all. With only one, the tile opens IBus Preferences to add more. See <a href="#input-methods">Input methods</a>.</p>
    </td>
    <td valign="top">
      <img src="docs/screenshots/brightness.gif" alt="Dragging the brightness slider in the flyout down and back up on a desktop PC, with a Brightness 100% tooltip">
      <p><b>Brightness on desktops too.</b> Laptops set the built-in screen; desktop PCs set external monitors over DDC/CI, with no extra programs. See <a href="#monitor-brightness">Monitor brightness</a>.</p>
    </td>
  </tr>
</table>

### Input methods

With [IBus](https://github.com/ibus/ibus) running, an **Input method** tile
shows the current input method. With only one, such as English (US), a
click on the tile opens IBus Preferences, where the **Input Method** tab
adds more. With two or more, the tile's page lists them all: click a row to
switch to it, and tick up to two on the right for quick switching. A button
left of the network icon then shows the current one, such as **EN** or
**BN**, and a click on it, or on the tile, switches to the other, like the
language button on the Windows taskbar. With exactly two input methods added, both are ticked to
start with. The keyboard layout changes with the input method, as with
IBus's own switcher, unless **Use system keyboard layout** is on in IBus
Preferences.

IBus has its own tray icon, which then shows behind the **^** button. To
hide it, turn off **Show icon on system tray** in IBus Preferences.

Also:

- **Ethernet tile**, shown while a cable is plugged in. Click it to
  disconnect, and again to connect.
- **Volume** with mute on the speaker icon. The chevron picks the output
  device.
- **Scroll on the panel button** to change the volume, and **hover** for a
  summary of the network, volume and battery.
- **Battery** level and time remaining in the footer, from UPower.
- **Missing services are explained.** A tile whose service isn't running is
  greyed out, with a tooltip saying why.
- **Escape** steps back from a page, then closes the flyout.
- **Any panel.** The flyout opens next to the button on any panel edge,
  including vertical panels and deskbars.
- Follows your **GTK theme**, light or dark, and its accent color.
- Optional **background blur** with [picom](https://github.com/yshui/picom).

### Display layouts

**This monitor only** keeps the monitor the flyout is on. **Extend right**
and **Extend left** place the other monitors right or left of the main one:
the primary monitor, else a laptop's built-in screen, else the first one
connected. Each row shows the order, and with three or more monitors Extend
puts them all in a row. Layouts are applied through Xfce's own display
settings, so a kept layout stays after logging in again. Saved display
profiles and the primary monitor are left alone.

## Options

Right-click the panel button and choose **Properties**. Changes apply
straight away.

| Option | What it does | Default |
|---|---|---|
| **Tiles** | Which tiles show: Wi-Fi, Ethernet, Bluetooth, Do not disturb, Night light, Display and Input method | All |
| **Night light color temperature** | From warmer (1500 K) to cooler (6000 K) | 4000 K |
| **Tray icons** | For each app: on the panel, behind ^, or not shown | Behind ^; nm-applet not shown, since the Wi-Fi tile does its job |
| **Blur the background behind the flyout** | Background blur, with picom | Off |

## Requirements

Each part talks to a system service directly. A tile whose service is
missing is greyed out with a tooltip saying why.

| Part            | Uses                                                               |
|-----------------|--------------------------------------------------------------------|
| Wi-Fi, network  | NetworkManager                                                     |
| Bluetooth       | BlueZ                                                              |
| Volume          | PipeWire (with pipewire-pulse) or PulseAudio                       |
| Brightness      | Laptops: systemd-logind (or elogind 243 or newer). Desktops: a     |
|                 | monitor with DDC/CI turned on in its menu                          |
| Battery         | UPower                                                             |
| Do not disturb  | xfce4-notifyd                                                      |
| Night light     | An X11 session with XRandR                                         |
| Display         | xfsettingsd (part of xfce4-settings) on X11                        |
| Input method    | IBus 1.5.22 or newer, and setxkbmap for the keyboard layouts       |
| Tray icons      | Apps that use StatusNotifierItem (KDE/AppIndicator tray icons), or |
|                 | the older XEmbed tray on X11                                       |

The **More … settings** links open nm-connection-editor, blueman-manager,
pavucontrol, xfce4-display-settings, xfce4-power-manager-settings,
xfce4-settings-manager and ibus-setup when they are installed.

Remove Xfce's **System Tray** plugin from the panel: Shopno Quick Settings
shows tray icons itself, and with both, icons would show twice. Properties
warns when another tray is running.

Stop nm-applet and the Blueman applet from starting (**Settings > Session
and Startup > Application Autostart**), and remove the PulseAudio and power
manager plugins, to avoid duplicate icons. There is one thing they still do:
pairing a new Bluetooth device needs **More Bluetooth settings** (Blueman)
for now.

## Installing

Download the package for your distribution from the
[latest release](https://github.com/fa-saikat/xfce4-shopno-quicksettings-plugin/releases/latest),
then install it:

| Distribution             | File                         | Install with                                                    |
|--------------------------|------------------------------|-----------------------------------------------------------------|
| Debian 13                | `*.debian13_amd64.deb`       | `sudo apt install ./xfce4-shopno-quicksettings-plugin_*.deb`    |
| Ubuntu 24.04, Mint 22    | `*.ubuntu24.04_amd64.deb`    | `sudo apt install ./xfce4-shopno-quicksettings-plugin_*.deb`    |
| Fedora                   | `*.fc*.x86_64.rpm`           | `sudo dnf install ./xfce4-shopno-quicksettings-plugin-*.rpm`    |
| Arch Linux               | `*.pkg.tar.zst`              | `sudo pacman -U xfce4-shopno-quicksettings-plugin-*.pkg.tar.zst`|

Each release also has a `SHA256SUMS` file to check the downloads with
`sha256sum -c --ignore-missing SHA256SUMS`.

Then restart the panel (`xfce4-panel -r`), right-click it, choose
**Panel > Add New Items…**, and add **Shopno Quick Settings**.

## Building

Dependencies:

| Library                                          | Minimum version |
|--------------------------------------------------|-----------------|
| GTK                                              | 3.24            |
| libxfce4panel, libxfce4ui, libxfce4util, xfconf  | 4.18            |
| libnm                                            | 1.30            |
| libpulse, libpulse-mainloop-glib                 | 15.0            |
| libX11, libXrandr                                | any, RandR 1.2  |
| libdbusmenu-gtk3                                 | 16.04           |
| libibus (optional)                               | 1.5.22          |

You also need `meson`, `ninja`, a C compiler, and `gettext`. The input
method tile is built when libibus is found; `-Dibus=disabled` leaves it out
and `-Dibus=enabled` makes libibus required.

**Debian / Ubuntu**

```sh
sudo apt install build-essential meson ninja-build gettext pkg-config \
  libgtk-3-dev libxfce4panel-2.0-dev libxfce4ui-2-dev libxfce4util-dev libxfconf-0-dev \
  libnm-dev libpulse-dev libx11-dev libxrandr-dev libdbusmenu-gtk3-dev libibus-1.0-dev
```

**Fedora**

```sh
sudo dnf install gcc meson ninja-build gettext gtk3-devel \
  xfce4-panel-devel libxfce4ui-devel libxfce4util-devel xfconf-devel \
  NetworkManager-libnm-devel pulseaudio-libs-devel libX11-devel libXrandr-devel \
  libdbusmenu-gtk3-devel ibus-devel
```

**Arch Linux**

```sh
sudo pacman -S --needed base-devel meson gettext gtk3 xfce4-panel libxfce4ui libxfce4util xfconf \
  libnm libpulse libx11 libxrandr libdbusmenu-gtk3 libibus
```

Build and install:

```sh
meson setup build --prefix=/usr
meson compile -C build
sudo meson install -C build
```

The prefix must match the one Xfce is installed to (`/usr` on almost every
distribution), otherwise the panel will not find the plugin. After the first
install, restart once for [monitor brightness](#monitor-brightness).

## Monitor brightness

On a desktop PC, the brightness slider sets external monitors over DDC/CI,
the control channel in the video cable that most monitors support. The
plugin talks to the monitors itself, so nothing else needs to be installed.
With several monitors, the slider sets them all to the same level. On
laptops it sets the built-in screen, as before.

To get the slider:

1. Turn on **DDC/CI** in the monitor's own on-screen menu. Many monitors
   have it on already.
2. Restart once after installing. The plugin installs a udev rule that lets
   the logged-in user reach the graphics card's I2C buses, and loads the
   `i2c-dev` module at boot. To apply both without restarting:

   ```sh
   sudo modprobe i2c-dev
   sudo udevadm trigger --subsystem-match=i2c-dev
   ```

The slider shows the monitors' level when the flyout opens, and finds them
again after they are plugged in, turned on or wake from sleep. Only the
I2C buses of the graphics card are opened, never other devices on the
motherboard.

If the slider does not show, run the panel with debug messages to see what
the plugin finds on each bus:

```sh
xfce4-panel -q
G_MESSAGES_DEBUG=shopno-quicksettings xfce4-panel
```

`no EDID` means nothing answers on that connector, and `no DDC/CI answer`
means a monitor is there but DDC/CI is off or not supported.
`Permission denied` means the udev rule has not been applied yet. With the
NVIDIA driver, a DisplayPort monitor sometimes stops answering for a
while; the slider then sets the other monitors.

## Background blur

Blur is drawn by the compositor, so it needs [picom](https://github.com/yshui/picom)
instead of the built-in Xfce compositor:

1. Turn off the Xfce compositor in **Settings > Window Manager Tweaks >
   Compositor**, and run picom with a blur method such as
   `blur-method = "dual_kawase";`.
2. Add the rules from
   [`extras/picom/shopno-quicksettings.conf`](extras/picom/shopno-quicksettings.conf)
   to your picom configuration.
3. Right-click the panel button, choose **Properties**, and turn on **Blur
   the background behind the flyout**.

With blur off, the flyout works with any compositor, or none.

## Theming

Colors come from your GTK theme: active tiles and sliders use its accent
(selected) color. To change the layout or colors, override the
`.shopno-qs-*` CSS classes in `~/.config/gtk-3.0/gtk.css`. The default rules
are in
[`src/resources/shopno-quicksettings.css`](src/resources/shopno-quicksettings.css).

## Limitations

- **X11 only.** Night light, display layouts, input method keyboard
  layouts and the input grab need X11.
- **IBus only.** The input method tile and button work with IBus, not
  Fcitx or Xfce's keyboard layouts.
- **No Bluetooth pairing yet.** Pairing new devices needs a PIN agent; use
  Blueman for that.
- **No enterprise Wi-Fi in the flyout.** 802.1X networks open
  nm-connection-editor.
- **One brightness slider.** On desktops it sets all monitors to the same
  level. On laptops it sets only the built-in screen, not external monitors.
- **Night light and redshift** both set the gamma ramps; use one of them.
- **No tile editing in the flyout.** Choose tiles in Properties instead.
- **XEmbed icons are the app's own.** Older apps draw and handle their
  icons themselves, so these do not light up on hover, and Escape does not
  close the ^ flyout while the pointer is on one of them.
- **No dragging of tray icons.** Choose which show on the panel in
  Properties.
- **Borrowed icon.** It uses the ShopnoOS logo until it has one of its own.

If one of these matters to you,
[open a feature request](https://github.com/fa-saikat/xfce4-shopno-quicksettings-plugin/issues/new/choose).

## About the code

Shopno Quick Settings is AI-assisted. Most of the code was written by AI,
and directed, reviewed and tested by me. I decided what it does and how it
should look, checked each change on my own machine or a VM before merging
it, and sent back what didn't work. After the first commit, every change
went through its own pull request, so the history shows how it was built.

How it is checked today:

- CI builds the plugin with warnings as errors on Debian 13, Ubuntu 24.04
  (Xfce 4.18), Fedora and Arch, and builds and install-tests the packages
  for each of them. The Debian package also goes through lintian.
- Before each release since 0.5.0, it goes through valgrind in a real
  panel on a test screen, GCC's static analyzer, cppcheck and lintian at its
  strictest settings. What they find in the plugin's own code is fixed
  before the release.
- There is no automated test suite in the repository yet.

If you find something wrong in the code, please say so in an issue. It gets
the same attention as any other bug.

## Contributing

Bug reports, translations, and patches are welcome. See
[CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

Shopno Quick Settings builds on:

- **Xfce**: the [panel plugin API](https://gitlab.xfce.org/xfce/xfce4-panel),
  [xfconf](https://gitlab.xfce.org/xfce/xfconf),
  [libxfce4ui](https://gitlab.xfce.org/xfce/libxfce4ui) and
  [libxfce4util](https://gitlab.xfce.org/xfce/libxfce4util), on
  [GTK 3](https://gtk.org/).
- The services it talks to: [NetworkManager](https://networkmanager.dev/)
  through libnm, [BlueZ](https://www.bluez.org/),
  [PulseAudio](https://www.freedesktop.org/wiki/Software/PulseAudio/) and
  [PipeWire](https://pipewire.org/), [UPower](https://upower.freedesktop.org/),
  systemd-logind and xfce4-notifyd.
- The system tray follows the code of Xfce's
  [systray plugin](https://gitlab.xfce.org/xfce/xfce4-panel/-/tree/master/plugins/systray)
  (GPL-2.0-or-later): its StatusNotifierItem part by Viktor Odintsev, and
  its XEmbed part by Anders Carlsson, Vincent Untz and Nick Schermer. It uses
  [libdbusmenu](https://launchpad.net/libdbusmenu) for apps' menus.
- Projects it learned from: [network-manager-applet](https://gitlab.gnome.org/GNOME/network-manager-applet),
  [xfce4-pulseaudio-plugin](https://gitlab.xfce.org/panel-plugins/xfce4-pulseaudio-plugin),
  [xfce4-power-manager](https://gitlab.xfce.org/xfce/xfce4-power-manager) and
  [redshift](https://github.com/jonls/redshift), and
  Tanner Helland's color temperature approximation.
- **Windows 11**, whose quick settings it imitates in layout only.

## License

Shopno Quick Settings is released under the
[GNU General Public License v2.0 or later](COPYING).

The icon in `data/icons/shopno-quicksettings.svg` is the ShopnoOS logo,
© 2026 JaduPc, licensed under the
[GNU General Public License v3.0 or later](LICENSES/GPL-3.0-or-later.txt). It
stands in until Shopno Quick Settings has a logo of its own. ShopnoOS Linux is
a trademark of JaduPc.

Windows is a trademark of Microsoft Corporation. This project is not
affiliated with or endorsed by Microsoft.
