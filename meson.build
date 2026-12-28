# WebKit is built with cuarzo/build.sh, not by Meson (it takes too long, and needs its own compiler and flags).
# This lets the projects built along with this one (as subprojects) use what the script installed.
project(
    'cz-webkit',
    'cpp',
    version : '2.54.6',
    meson_version : '>= 0.60.0')

fs = import('fs')
libdir = meson.current_source_dir() / 'install/lib64'

# Installed at the end by the script
if not fs.exists(libdir / 'pkgconfig/libsoup-3.0.pc') or not fs.exists(libdir / 'pkgconfig/wpe-webkit-2.0.pc')
    error('WebKit is not built yet. Run first (it needs podman, and takes about an hour): ' + meson.current_source_dir() / 'cuarzo/build.sh' + '. Or build Cuarzo without it, Mail and its web browser: -Dwith_mail=false -Dwith_voyager=false -Dwith_webkit=false')
endif

cpp = meson.get_compiler('cpp')

cz_webkit_dep = declare_dependency(
    include_directories : include_directories(
        'install/include/wpe-webkit-2.0',
        'install/include/wpe-webkit-2.0/wpe-platform',
        'install/include/libsoup-3.0',
        is_system : true),
    dependencies : [
        cpp.find_library('WPEWebKit-2.0', dirs : libdir),
        cpp.find_library('soup-3.0', dirs : libdir),
        dependency('glib-2.0'),
        dependency('gobject-2.0'),
        dependency('gio-2.0')],
    variables : {'libdir' : libdir})

meson.override_dependency('wpe-webkit-2.0', cz_webkit_dep)
meson.override_dependency('wpe-platform-2.0', cz_webkit_dep)
