# AmiWargus: Stratagus for AmigaOS 3 (68040/68060), built from the clean upstream copy plus patches.
# UP = patched copy of upstream/stratagus, GEN = generated files of the PC reference build
# (tolua.cpp, version-generated.h), PORT = this directory.
cmake_minimum_required(VERSION 3.25)
project(amiwargus C CXX)

set(UP "/work/src" CACHE PATH "patched stratagus tree")
set(GEN "/gen" CACHE PATH "generated files of the PC build")
set(PORT "${CMAKE_CURRENT_LIST_DIR}")
set(TP "${UP}/third-party")
set(SDLINC "${CMAKE_BINARY_DIR}/sdlinc")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS ON)

# SDL public headers with our SDL_config.h in place of the dispatching one
file(GLOB SDL_PUBLIC "${TP}/SDL/include/*.h")
file(COPY ${SDL_PUBLIC} DESTINATION "${SDLINC}")
file(COPY "${PORT}/sdl/SDL_config.h" DESTINATION "${SDLINC}")

# ---- SDL2 core (its surface / blit / event / RWops code, own drivers for video, audio and the timer in port/amiga/sdl)
file(GLOB SDL_SRC
  "${TP}/SDL/src/*.c" "${TP}/SDL/src/atomic/*.c" "${TP}/SDL/src/audio/*.c"
  "${TP}/SDL/src/cpuinfo/*.c" "${TP}/SDL/src/events/*.c" "${TP}/SDL/src/file/*.c"
  "${TP}/SDL/src/render/*.c" "${TP}/SDL/src/render/software/*.c" "${TP}/SDL/src/stdlib/*.c"
  "${TP}/SDL/src/thread/*.c" "${TP}/SDL/src/thread/generic/*.c"
  "${TP}/SDL/src/video/*.c" "${TP}/SDL/src/video/yuv2rgb/*.c"
  "${TP}/SDL/src/power/*.c" "${TP}/SDL/src/filesystem/dummy/*.c" "${TP}/SDL/src/loadso/dummy/*.c"
  "${TP}/SDL/src/misc/*.c" "${TP}/SDL/src/misc/dummy/*.c"
  "${TP}/SDL/src/locale/*.c" "${TP}/SDL/src/locale/dummy/*.c"
  "${TP}/SDL/src/joystick/*.c" "${TP}/SDL/src/joystick/dummy/*.c"
  "${TP}/SDL/src/haptic/*.c" "${TP}/SDL/src/haptic/dummy/*.c"
  "${TP}/SDL/src/sensor/*.c" "${TP}/SDL/src/sensor/dummy/*.c")
# SDL/src/timer is not built at all (it needs threads): port/amiga/sdl/amiga_timer.c has the whole timer
# SDL/src/video/dummy is not built either: port/amiga/sdl/amiga_video.c defines DUMMY_bootstrap (Picasso96 driver)
add_library(sdl2 STATIC ${SDL_SRC} "${PORT}/sdl/amiga_timer.c" "${PORT}/sdl/amiga_video.c"
  "${PORT}/sdl/amiga_audio.c") # amiga_audio.c defines DUMMYAUDIO_bootstrap (Paula driver)
target_include_directories(sdl2 PUBLIC "${SDLINC}" PRIVATE "${TP}/SDL/src" "${TP}/SDL/src/video/khronos")
# SDL_dynapi.h refuses SDL_DYNAMIC_API on the command line; SDL_THREAD_SAFETY_ANALYSIS is one of its
# own switches that turn the dynamic API off (and it changes nothing else with gcc).
target_compile_definitions(sdl2 PRIVATE SDL_THREAD_SAFETY_ANALYSIS)

# ---- zlib
file(GLOB ZLIB_SRC "${TP}/SDL_image/external/zlib/*.c")
add_library(z STATIC ${ZLIB_SRC})
target_include_directories(z PUBLIC "${TP}/SDL_image/external/zlib")
target_compile_options(z PRIVATE -include unistd.h)   # gzlib uses read/write/close/lseek

# ---- SDL_image (stb_image: PNG with palette, BMP; PNG saving through miniz)
# every IMG_*.c is built: without its LOAD_<format> define a file gives only the empty entry points IMG.c calls
file(GLOB IMG_SRC "${TP}/SDL_image/src/IMG*.c")
list(FILTER IMG_SRC EXCLUDE REGEX "/IMG_WIC\\.c$")
add_library(sdl2image STATIC ${IMG_SRC})
target_include_directories(sdl2image PUBLIC "${TP}/SDL_image/include")
target_compile_definitions(sdl2image PRIVATE USE_STBIMAGE LOAD_PNG LOAD_BMP LOAD_GIF LOAD_PCX
  SDL_IMAGE_SAVE_PNG=1 SDL_IMAGE_SAVE_JPG=0)
target_link_libraries(sdl2image PUBLIC sdl2)

# ---- SDL_mixer (WAV and Ogg Vorbis through stb_vorbis; no MIDI yet)
file(GLOB MIX_SRC "${TP}/SDL_mixer/src/*.c" "${TP}/SDL_mixer/src/codecs/*.c")
add_library(sdl2mixer STATIC ${MIX_SRC})
target_include_directories(sdl2mixer PUBLIC "${TP}/SDL_mixer/include"
  PRIVATE "${TP}/SDL_mixer/src" "${TP}/SDL_mixer/src/codecs")
target_compile_definitions(sdl2mixer PRIVATE MUSIC_WAV MUSIC_OGG OGG_USE_STB)
target_link_libraries(sdl2mixer PUBLIC sdl2)

# ---- Lua 5.1.5 + tolua++
file(GLOB LUA_SRC "${TP}/lua-5.1.5/src/*.c")
list(FILTER LUA_SRC EXCLUDE REGEX "/(lua|luac|print)\\.c$")
add_library(lua51 STATIC ${LUA_SRC}
  "${TP}/lua-5.1.5/toluapp-simple/tolua_event.c" "${TP}/lua-5.1.5/toluapp-simple/tolua_is.c"
  "${TP}/lua-5.1.5/toluapp-simple/tolua_map.c" "${TP}/lua-5.1.5/toluapp-simple/tolua_push.c"
  "${TP}/lua-5.1.5/toluapp-simple/tolua_to.c")
target_include_directories(lua51 PUBLIC "${TP}/lua-5.1.5/src" "${TP}/lua-5.1.5/toluapp-simple")

# ---- guisan
file(GLOB_RECURSE GUISAN_SRC "${TP}/guisan/src/*.cpp")
list(FILTER GUISAN_SRC EXCLUDE REGEX "/(opengl|allegro|irrlicht|openlayer|hge|directx3d)/")
add_library(guisan STATIC ${GUISAN_SRC})
target_include_directories(guisan PUBLIC "${TP}/guisan/include")
target_link_libraries(guisan PUBLIC sdl2 sdl2image)

# ---- Stratagus
file(GLOB_RECURSE ENGINE_SRC "${UP}/src/*.cpp")
list(FILTER ENGINE_SRC EXCLUDE REGEX "/src/(win32|beos|tolua)/")
list(FILTER ENGINE_SRC EXCLUDE REGEX "/network/mdns_wrapper\\.cpp$")   # port/amiga/src/mdns_amiga.cpp
list(FILTER ENGINE_SRC EXCLUDE REGEX "/video/shaders\\.cpp$")          # port/amiga/src/shaders_amiga.cpp
file(GLOB PORT_SRC "${PORT}/src/*.cpp" "${PORT}/src/*.c")
add_executable(stratagus ${ENGINE_SRC} "${GEN}/tolua.cpp" ${PORT_SRC})
target_include_directories(stratagus PRIVATE "${PORT}/compat" "${UP}/src/include" "${GEN}"
  "${TP}/spiritless_po/include")
# DYNAMIC_LOAD (an option of upstream): the pictures of units, missiles and constructions and the sound
# files are read when they are first used, not all of them when a game starts (7.5 s and 15 s on a 68060)
# the release number: one file, port/amiga/VERSION ($VER of the program, the release script checks it)
file(STRINGS "${PORT}/VERSION" AMIW_VERSION LIMIT_COUNT 1)
string(TIMESTAMP AMIW_DATE "%d.%m.%Y")
target_compile_definitions(stratagus PRIVATE AMIW_VERSION_STR="${AMIW_VERSION}" AMIW_DATE_STR="${AMIW_DATE}")
target_compile_definitions(stratagus PRIVATE NDEBUG USE_ZLIB USE_GAME_DIR HAVE_STRNLEN HAVE_GETOPT AMIWARGUS=1 DYNAMIC_LOAD
  "PIXMAPS=\"PROGDIR:\"" INADDR_LOOPBACK=0x7f000001UL)   # the AmigaOS netinet/in.h has no INADDR_LOOPBACK
target_compile_options(stratagus PRIVATE -fsigned-char)
option(AMIW_TRACE "start-up trace to RAM:amiw-trace.txt (port/amiga/src/amiga_trace.c)" OFF)
if(AMIW_TRACE)
  target_compile_definitions(stratagus PRIVATE AMIW_TRACE)
endif()
# socket: libnix libsocket (bsdsocket.library); the network game is not part of the first version,
# but the engine's network code is linked as it is
# /work/libamiwstdc++-3.a: copy of libstdc++.a with ___errno, __ctype_, _stat and _lstat renamed to ours
# (tools/build_amiga_inner.sh); it stands before the compiler's own -lstdc++, so its members are taken
target_link_libraries(stratagus PRIVATE guisan sdl2mixer sdl2image sdl2 lua51 z socket
  /work/libamiwstdc++-3.a m)
