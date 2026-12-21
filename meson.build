project(
  'xfce4-shopno-quicksettings-plugin',
  'c',
  version: '0.5.0',
  license: 'GPL-2.0-or-later',
  meson_version: '>= 0.62.0',
  default_options: [
    'c_std=gnu11',
    'warning_level=2',
    'buildtype=debugoptimized',
  ],
)

gnome = import('gnome')
i18n = import('i18n')

gettext_package = meson.project_name()

prefix = get_option('prefix')
libdir = prefix / get_option('libdir')
datadir = prefix / get_option('datadir')
localedir = prefix / get_option('localedir')

glib = dependency('glib-2.0', version: '>= 2.70.0')
gio_unix = dependency('gio-unix-2.0', version: '>= 2.70.0')
gtk = dependency('gtk+-3.0', version: '>= 3.24.0')
libxfce4panel = dependency('libxfce4panel-2.0', version: '>= 4.18.0')
libxfce4ui = dependency('libxfce4ui-2', version: '>= 4.18.0')
libxfce4util = dependency('libxfce4util-1.0', version: '>= 4.18.0')
libxfconf = dependency('libxfconf-0', version: '>= 4.18.0')
libpulse = dependency('libpulse', version: '>= 15.0')
x11 = dependency('x11')
xrandr = dependency('xrandr', version: '>= 1.2')
libm = meson.get_compiler('c').find_library('m', required: false)
dbusmenu = dependency('dbusmenu-gtk3-0.4', version: '>= 16.04.0')
libnm = dependency('libnm', version: '>= 1.30')
libpulse_glib = dependency('libpulse-mainloop-glib', version: '>= 15.0')
# The input method indicator and tile; without IBus the plugin has neither
ibus = dependency('ibus-1.0', version: '>= 1.5.22', required: get_option('ibus'))

conf = configuration_data()
conf.set_quoted('GETTEXT_PACKAGE', gettext_package)
conf.set_quoted('PACKAGE_LOCALE_DIR', localedir)
conf.set_quoted('PACKAGE_VERSION', meson.project_version())
conf.set('HAVE_IBUS', ibus.found())
configure_file(output: 'config.h', configuration: conf)

config_inc = include_directories('.')

add_project_arguments(
  '-DG_LOG_DOMAIN="shopno-quicksettings"',
  '-Wno-unused-parameter',
  # Warn about API newer than the minimum versions above
  '-DGLIB_VERSION_MIN_REQUIRED=GLIB_VERSION_2_70',
  '-DGLIB_VERSION_MAX_ALLOWED=GLIB_VERSION_2_70',
  '-DGDK_VERSION_MIN_REQUIRED=GDK_VERSION_3_24',
  '-DGDK_VERSION_MAX_ALLOWED=GDK_VERSION_3_24',
  '-DNM_VERSION_MIN_REQUIRED=NM_VERSION_1_30',
  '-DNM_VERSION_MAX_ALLOWED=NM_VERSION_1_30',
  language: 'c',
)

subdir('po')
subdir('data')
subdir('src')

if get_option('preview')
  subdir('tools')
endif

gnome.post_install(gtk_update_icon_cache: true)
