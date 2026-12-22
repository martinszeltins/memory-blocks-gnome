project('memory-blocks', 'c',
  version: '1.0.0',
  meson_version: '>= 1.0.0',
  default_options: ['warning_level=2', 'c_std=gnu11'],
)

gnome = import('gnome')
add_project_arguments('-Wno-unused-parameter', '-Wno-missing-field-initializers', language: 'c')

subdir('data')
subdir('src')
subdir('tests')

gnome.post_install(gtk_update_icon_cache: true, update_desktop_database: true)
