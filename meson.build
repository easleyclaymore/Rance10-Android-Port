project('system4', 'c',
        meson_version: '>= 0.59',
        default_options : ['c_std=c11'])

# SDL3 迁移过渡开关：先开旧名兼容层跑通；迁移批次验证后改为 false。
if get_option('sdl_old_names')
    add_project_arguments('-DSDL_ENABLE_OLD_NAMES', language : 'c')
endif
# [D329] SDL3 的 SDL.h 不再顺带包含 math/stdlib/ctype，统一在兼容头里补。
add_project_arguments('-include', meson.current_source_dir() / 'src/sdl3_compat.h', language : 'c')
add_project_arguments('-D_DEFAULT_SOURCE', language : 'c')
add_project_arguments('-DXSYS4_DEFAULT_DATA_DIR="' + get_option('prefix') / get_option('datadir') / 'xsystem4"', language : 'c')

if get_option('buildtype').startswith('release')
    add_project_arguments('-DRELEASE', language : 'c')
endif

static_libs = false
if host_machine.system() == 'windows'
    static_libs = true
endif

zlib = dependency('zlib', static : static_libs)
libm = meson.get_compiler('c').find_library('m', required: false)
sdl2 = dependency('sdl3', static : static_libs)
ft2 = dependency('freetype2', static : static_libs)
# [D131] 可选：GBK 中文版用 fontconfig 动态找 CJK 字体，避免硬编码字体路径。
# 平台没有 fontconfig 时行为与原来完全一致（回退内置 VL-Gothic）。
fontconfig = dependency('fontconfig', required: false, static : static_libs)
if fontconfig.found()
    add_project_arguments('-DHAVE_FONTCONFIG', language : 'c')
endif
ffi = dependency('libffi', static : static_libs)
tj = dependency('libturbojpeg', static : static_libs)
webp = dependency('libwebp', static : static_libs)
png = dependency('libpng', static : static_libs)
cglm = dependency('cglm', version : '>=0.9.2', fallback : ['cglm', 'cglm_dep'])
sndfile = dependency('sndfile', static : static_libs)

avcodec = dependency('libavcodec', version : '>=59.37.100', required: false, static : static_libs)
avformat = dependency('libavformat', required: false, static : static_libs)
avutil = dependency('libavutil', version : '>=57.28.100', required: false, static : static_libs)
swscale = dependency('libswscale', required: false, static : static_libs)

gles = dependency('glesv2', version : '>=3', required: get_option('opengles'))
if gles.found()
    gl_deps = [gles]
    add_project_arguments('-DUSE_GLES', language : 'c')
else
    gl = dependency('GL')
    glew = dependency('glew')
    gl_deps = [gl, glew]
endif

chibi = dependency('chibi-scheme', required : false, static : static_libs)
readline = dependency('readline', required : false, static : static_libs)

flex = find_program('flex')
bison = find_program('bison')

incdir = include_directories('include')

libsys4_proj = subproject('libsys4')
libsys4_dep = libsys4_proj.get_variable('libsys4_dep')

subdir('src')

install_subdir('shaders', install_dir : get_option('datadir') / 'xsystem4')
install_subdir('fonts', install_dir : get_option('datadir') / 'xsystem4')
install_data('debugger.scm', install_dir : get_option('datadir') / 'xsystem4')
