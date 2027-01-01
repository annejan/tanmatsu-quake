# Quake as an ESP-IDF component.
#
# The engine comes from the esp32-quake/ submodule (espressif/esp32-quake),
# unchanged: id Software's Quake as quakegeneric (erysdren/quakegeneric),
# with Espressif's fixes for the ESP32-P4 and the original sound mixer and
# network code put back. This file lists the sources that Espressif's own
# component (esp32-quake/components/quakegeneric/CMakeLists.txt) compiles,
# with these differences:
#  - port/q_sys.c takes the place of sys_null.c, port/q_vid.c that of
#    vid_null.c: the badge's files, display and way out;
#  - port/q_input.c, q_snd.c and q_cd.c are quakegeneric's input calls, the
#    sound DMA and the CD player, as Espressif's main/ has them for its
#    board;
#  - no Ethernet: the engine starts with -noudp.

set(E ${CMAKE_CURRENT_LIST_DIR}/esp32-quake/components/quakegeneric/quakegeneric/source)

if(NOT EXISTS ${E}/host.c)
    message(FATAL_ERROR "The Quake engine is missing. Run: git submodule update --init --recursive")
endif()

set(engine_srcs
    chase.c cl_demo.c cl_input.c cl_main.c cl_parse.c cl_tent.c cmd.c common.c
    console.c crc.c cvar.c d_edge.c d_fill.c d_init.c d_modech.c d_part.c
    d_polyse.c d_scan.c d_sky.c d_sprite.c d_surf.c d_vars.c d_zpoint.c draw.c
    host_cmd.c host.c in_null.c keys.c mathlib.c menu.c model.c net_loop.c
    net_main.c net_bsd.c net_udp.c net_dgrm.c net_vcr.c nonintel.c pr_cmds.c
    pr_edict.c pr_exec.c r_aclip.c r_alias.c r_bsp.c r_draw.c r_edge.c
    r_efrag.c r_light.c r_main.c r_misc.c r_part.c r_sky.c r_sprite.c r_surf.c
    r_vars.c sbar.c screen.c snd_dma.c snd_mem.c snd_mix.c sv_main.c sv_move.c
    sv_phys.c sv_user.c view.c wad.c world.c zone.c quakegeneric.c
)
list(TRANSFORM engine_srcs PREPEND ${E}/)

set(port_srcs
    port/audio.c
    port/cd_ogg.c
    port/display.c
    port/q_cd.c
    port/q_input.c
    port/q_pad.c
    port/q_snd.c
    port/q_sys.c
    port/q_tanmatsu.c
    port/q_vid.c
    port/sdlog.c
    port/stb_vorbis.c
    port/usb_mouse.c
    port/usb_pad.c
)
if(NOT Q_RELEASE)
    # Test runs from a script on the card, with a made-up gamepad
    list(APPEND port_srcs port/autorun.c port/usb_pad_test.c)
endif()

idf_component_register(
    SRCS ${engine_srcs} ${port_srcs}
    INCLUDE_DIRS port
    PRIV_REQUIRES
        badge-bsp
        esp_driver_i2s
        esp_driver_ppa
        esp_lcd
        esp_mm
        esp_pm
        esp_timer
        esp_system
        fatfs
        freertos
        lwip
        tpk_badge_hid
        tpk_crashlog
    LDFRAGMENTS linker.lf
)

# Where the port's files find the engine's headers. Not in the component's
# own list of folders: the engine has a common.h, a net.h, a sound.h and
# more with names that other headers could mean too. -iquote is only for
# #include "...", which is how the port asks for them.
target_compile_options(${COMPONENT_LIB} PRIVATE "-iquote${E}")

# GCC 15 compiles C23 by default, where false and true are keywords. The
# engine's common.h makes them an enum (qboolean): C11 for the whole
# component, the port's files too, because they include it.
target_compile_options(${COMPONENT_LIB} PRIVATE "-std=gnu11")

# q_vid.c reads the 8-bit picture and writes the RGB565 one 32 bits at a
# time, as the sibling ports do.
target_compile_options(${COMPONENT_LIB} PRIVATE "-fno-strict-aliasing")

# The engine is C of 1996: no warnings for it, and the old ways of C that
# newer compilers stop at are allowed.
set_source_files_properties(${engine_srcs} PROPERTIES COMPILE_OPTIONS
    "-w;-Wno-error=implicit-function-declaration;-Wno-error=int-conversion;-Wno-error=incompatible-pointer-types;-fno-strict-aliasing")

# stb_vorbis is one large file of someone else's: no warnings either.
set_source_files_properties(port/stb_vorbis.c PROPERTIES COMPILE_OPTIONS "-w")

# port/q_pad.c adds the gamepad's sticks to the player's move.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=IN_Move")
