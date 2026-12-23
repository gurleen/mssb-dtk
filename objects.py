"""The game's source files, and the compiler and flags each is built with.

configure.py calls game_libs(). A mod's new files don't need to be listed here:
add_new_sources() finds them.
"""

import sys
from pathlib import Path
from typing import Any, Dict, List

from tools.project import Object, ProjectConfig

# The libraries Nintendo and Metrowerks supplied live in libs/, one folder per
# library, each with its own src/ and include/. The game's own code is in src/
# and include/. The C library headers (stl) come last, as before.
LIB_INCLUDE_FLAGS = [
    "-i libs/Dolphin/include",
    "-i libs/PowerPC_EABI_Support/include",
    "-i libs/Musyx/include",
    "-i libs/C3/include",
    "-i libs/HVQM4/include",
    "-i libs/PowerPC_EABI_Support/include/stl",
]

# Library sources: an object whose name starts with one of these prefixes is
# built from that library's src/ folder. Object names don't change, so unit
# names don't depend on which folder a file is in. The longest prefix wins.
LIB_SOURCE_DIRS = {
    "Dolphin/MSL_C/": "libs/PowerPC_EABI_Support/src/MSL_C",
    "Dolphin/Runtime/": "libs/PowerPC_EABI_Support/src/Runtime",
    "Dolphin/TRK_MINNOW_DOLPHIN/": "libs/TRK_MINNOW_DOLPHIN/src",
    "Dolphin/": "libs/Dolphin/src",
    "Musyx/": "libs/Musyx/src",
    "C3/": "libs/C3/src",
    "HVQM4/": "libs/HVQM4/src",
}


def game_libs(config: ProjectConfig, version_num: int, cflags_base: List[str],
              build_date_flags: List[str]) -> List[Dict[str, Any]]:
    """The libraries of the version in config, each with its objects."""
    # Metrowerks library flags
    cflags_runtime = [
        *cflags_base,
        "-use_lmw_stmw on",
        "-str reuse,pool,readonly",
        "-gccinc",
        "-common off",
        "-inline auto",
    ]

    # REL flags
    cflags_rel = [
        *cflags_base,
        "-sdata 0",
        "-sdata2 0",
        "-O4,p",
        "-sym on",
        "-inline deferred",
        # "-pool off",
        "-requireprotos",
        "-fp_contract on",
    ]

    # Helper function for Dolphin libraries
    def DolphinLib(lib_name: str, objects: List[Object], flags: list[str] = cflags_base, extra_cflags: list[str] = []) -> Dict[str, Any]:
        return {
            "lib": lib_name,
            "mw_version": "GC/1.2.5n",
            "cflags": flags + extra_cflags,
            "host": False,
            "objects": objects,
        }

    def RuntimeLib(lib_name:str, objects:List[object], flags :list[str]= cflags_base, extra_cflags:list[str]=[]) -> Dict[str, Any]:
        return {
            "lib": lib_name,
            "mw_version": "GC/2.6",
            "cflags": flags + extra_cflags,
            "host": False,
            "objects": objects,
        }

    def MusyxLib(lib_name:str, objects:List[object], flags :list[str]= cflags_base, extra_cflags:list[str]=[]) -> Dict[str, Any]:
        return {
            "lib": lib_name,
            "mw_version": "GC/1.3.2",
            "cflags": flags + extra_cflags,
            "host": False,
            "objects": objects,
        }

    def DebuggerLib(lib_name:str, objects:List[object], flags :list[str]= cflags_base, extra_cflags:list[str]=[]) -> Dict[str, Any]:
        return {
            "lib": lib_name,
            "mw_version": "GC/1.2.5",
            "cflags": flags + extra_cflags,
            "host": False,
            "objects": objects,
        }

    def TRKLib(lib_name:str, objects:List[object], flags :list[str]= cflags_base, extra_cflags:list[str]=[]) -> Dict[str, Any]:
        return {
            "lib": lib_name,
            "mw_version": "GC/2.6",
            "cflags": flags + extra_cflags,
            "host": False,
            "objects": objects,
        }

    # Helper function for REL script objects
    def Rel(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
        return {
            "lib": lib_name,
            # "progress_category": lib_name,
            "mw_version": "GC/2.6",
            "cflags": cflags_rel,
            "host": True,
            "objects": objects,
        }

    def MatchingFor(*versions):
        """The object matches, and is linked, in these versions only."""
        return config.version in versions

    # Matches in every version. An object that doesn't match in one of them names the others with
    # MatchingFor. docs/versions.md lists what differs.
    Matching = True
    NonMatching = False               # Object does not match and should not be linked
    Equivalent = config.non_matching  # Object should be linked when configured with --non-matching

    libs = [
        RuntimeLib(
            "Runtime",
            [
                Object(Matching, "Dolphin/Runtime/__va_arg.c"),
                Object(Matching, "Dolphin/Runtime/global_destructor_chain.c"),
                Object(Matching, "Dolphin/Runtime/runtime.c"),
                Object(Matching, "Dolphin/Runtime/__init_cpp_exceptions.cpp"),
                Object(Matching, "Dolphin/Runtime/Gecko_ExceptionPPC.cp",
                    extra_cflags=["-inline deferred", "-Cpp_exceptions on"],
                ),
                Object(Matching, "Dolphin/Runtime/GCN_mem_alloc.c"),
                Object(Matching, "Dolphin/Runtime/__mem.c", 
                       extra_cflags=["-inline deferred"]),
            ],
        ),
        RuntimeLib(
            "MSL_C",
            [
                Object(Matching, "Dolphin/MSL_C/PPC_EABI/abort_exit.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/alloc.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/ansi_files.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/ansi_fp.c",
                       extra_cflags=["-inline deferred", "-str pool"],
                ),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/buffer_io.c"),
                Object(Matching, "Dolphin/MSL_C/PPC_EABI/critical_regions.gamecube.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/ctype.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/direct_io.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/errno.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/file_io.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/FILE_POS.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/mbstring.c",
                       extra_cflags=["-inline noauto,deferred"],
                ),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/mem.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/mem_funcs.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/misc_io.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/printf.c",
                       extra_cflags=["-inline deferred", "-str pool"],
                ),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/rand.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/string.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/wchar_io.c"),
                Object(Matching, "Dolphin/MSL_C/PPC_EABI/uart_console_io_gcn.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common/float.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/e_acos.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/e_asin.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/e_atan2.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/e_fmod.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/e_pow.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/e_rem_pio2.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/k_cos.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/k_rem_pio2.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/k_sin.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/k_tan.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_atan.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_copysign.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_cos.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_floor.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_frexp.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_ldexp.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_modf.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_sin.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/s_tan.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/w_acos.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/w_asin.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/w_atan2.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/w_fmod.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/w_pow.c"),
                Object(Matching, "Dolphin/MSL_C/MSL_Common_Embedded/Math/Double_precision/e_sqrt.c"),
                Object(Matching, "Dolphin/MSL_C/PPC_EABI/math_ppc.c"),
            ],
            extra_cflags=["-inline deferred"]
        ),
        DolphinLib(
            "base",
            [
                Object(Matching, "Dolphin/base/PPCArch.c"),
            ],
        ),
        DolphinLib(
            "OS",
            [
                Object(Matching, "Dolphin/os/OS.c"),
                Object(Matching, "Dolphin/os/OSAlarm.c"),
                Object(Matching, "Dolphin/os/OSAlloc.c"),
                Object(Matching, "Dolphin/os/OSArena.c"),
                Object(Matching, "Dolphin/os/OSAudioSystem.c"),
                Object(Matching, "Dolphin/os/OSCache.c"),
                Object(Matching, "Dolphin/os/OSContext.c"),
                Object(Matching, "Dolphin/os/OSError.c"),
                Object(Matching, "Dolphin/os/OSExec.c"),
                Object(Matching, "Dolphin/os/OSFont.c"),
                Object(Matching, "Dolphin/os/OSInterrupt.c"),
                Object(Matching, "Dolphin/os/OSLink.c"),
                Object(Matching, "Dolphin/os/OSMemory.c"),
                Object(Matching, "Dolphin/os/OSMessage.c"),
                Object(Matching, "Dolphin/os/OSMutex.c"),
                Object(Matching, "Dolphin/os/OSReboot.c"),
                Object(Matching, "Dolphin/os/OSReset.c"),
                Object(Matching, "Dolphin/os/OSResetSW.c"),
                Object(Matching, "Dolphin/os/OSRtc.c"),
                Object(Matching, "Dolphin/os/OSSemaphore.c"),
                Object(Matching, "Dolphin/os/OSSync.c"),
                Object(Matching, "Dolphin/os/OSThread.c"),
                Object(Matching, "Dolphin/os/OSTime.c"),
                Object(Matching, "Dolphin/os/__start.c"),
                Object(Matching, "Dolphin/os/__ppc_eabi_init.cpp"),
            ],
            extra_cflags=["-str noreadonly", "-sym on"]
        ),
        DolphinLib(
            "db",
            [
                Object(Matching, "Dolphin/db/db.c")
            ],
            extra_cflags=["-str noreadonly"]
        ),
        DolphinLib(
            "mtx",
            [
                Object(Matching, "Dolphin/mtx/mtx.c"),
                Object(Matching, "Dolphin/mtx/mtxvec.c"),
                Object(Matching, "Dolphin/mtx/mtx44.c"),
                Object(Matching, "Dolphin/mtx/mtx44vec.c"),
                Object(Matching, "Dolphin/mtx/vec.c"),
                Object(Matching, "Dolphin/mtx/quat.c"),
                Object(Matching, "Dolphin/mtx/psmtx.c"),
            ],
            extra_cflags=["-fp_contract off"]
        ),
        DolphinLib(
            "dvd",
            [
                Object(Matching, "Dolphin/dvd/dvdlow.c"),
                Object(Matching, "Dolphin/dvd/dvdfs.c"),
                Object(Matching, "Dolphin/dvd/dvd.c"),
                Object(Matching, "Dolphin/dvd/dvdqueue.c"),
                Object(Matching, "Dolphin/dvd/dvderror.c"),
                Object(Matching, "Dolphin/dvd/dvdidutils.c"),
                Object(Matching, "Dolphin/dvd/dvdfatal.c"),
                Object(Matching, "Dolphin/dvd/fstload.c"),
            ],
            extra_cflags=["-str noreadonly"]
        ),
        DolphinLib(
            "vi",
            [
                Object(Matching, "Dolphin/vi/vi.c")
            ],
            extra_cflags=["-str noreadonly"]
        ),
        DolphinLib(
            "pad",
            [
                Object(Matching, "Dolphin/pad/Padclamp.c"),
                Object(Matching, "Dolphin/pad/Pad.c"),
            ],
            extra_cflags=["-str noreadonly"]
        ),
        DolphinLib(
            "ai",
            [
                Object(Matching, "Dolphin/ai/ai.c"),
            ],
            extra_cflags=["-str noreadonly"]
        ),
        DolphinLib(
            "ar",
            [
                Object(Matching, "Dolphin/ar/ar.c"),
                Object(Matching, "Dolphin/ar/arq.c"),
            ],
            extra_cflags=["-str noreadonly"]
        ),
        DolphinLib(
            "dsp",
            [
                Object(Matching, "Dolphin/dsp/dsp.c"),
                Object(Matching, "Dolphin/dsp/dsp_debug.c"),
                Object(Matching, "Dolphin/dsp/dsp_task.c"),
            ],
            extra_cflags=["-str noreadonly"]
        ),
        DolphinLib(
            "card",
            [
                Object(Matching, "Dolphin/card/CARDBios.c"),
                Object(Matching, "Dolphin/card/CARDUnlock.c"),
                Object(Matching, "Dolphin/card/CARDRdwr.c"),
                Object(Matching, "Dolphin/card/CARDBlock.c"),
                Object(Matching, "Dolphin/card/CARDDir.c"),
                Object(Matching, "Dolphin/card/CARDCheck.c"),
                Object(Matching, "Dolphin/card/CARDMount.c"),
                Object(Matching, "Dolphin/card/CARDFormat.c"),
                Object(Matching, "Dolphin/card/CARDOpen.c"),
                Object(Matching, "Dolphin/card/CARDCreate.c"),
                Object(Matching, "Dolphin/card/CARDRead.c"),
                Object(Matching, "Dolphin/card/CARDWrite.c"),
                Object(Matching, "Dolphin/card/CARDDelete.c"),
                Object(Matching, "Dolphin/card/CARDStat.c"),
                Object(Matching, "Dolphin/card/CARDStatEx.c"),
                Object(Matching, "Dolphin/card/CARDNet.c"),
            ],
            extra_cflags=["-str noreadonly"]
        ),
    
        DolphinLib(
            "gx",
            [
                Object(Matching, "Dolphin/gx/GXInit.c"),
                Object(Matching, "Dolphin/gx/GXFifo.c"),
                Object(Matching, "Dolphin/gx/GXAttr.c"),
                Object(Matching, "Dolphin/gx/GXMisc.c"),
                Object(Matching, "Dolphin/gx/GXGeometry.c"),
                Object(Matching, "Dolphin/gx/GXFrameBuf.c"),
                Object(Matching, "Dolphin/gx/GXLight.c"),
                Object(Matching, "Dolphin/gx/GXTexture.c"),
                Object(Matching, "Dolphin/gx/GXBump.c"),
                Object(Matching, "Dolphin/gx/GXTev.c"),
                Object(Matching, "Dolphin/gx/GXPixel.c"),
                Object(Matching, "Dolphin/gx/GXDraw.c"),
                Object(Matching, "Dolphin/gx/GXDisplayList.c"),
                Object(Matching, "Dolphin/gx/GXTransform.c"),
                Object(Matching, "Dolphin/gx/GXPerf.c"),
            ],
            extra_cflags=["-common off", "-str noreadonly", "-fp_contract off"]
        ),
        TRKLib(
            "TRK",
            [
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/mainloop.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/nubevent.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/nubinit.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/msg.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/msgbuf.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/serpoll.c",
                       extra_cflags=["-inline deferred", "-sdata 8"]),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/usr_put.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/dispatch.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/msghndlr.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/support.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/mutex_TRK.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/notify.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/flush_cache.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/mem_TRK.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/targimpl.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/targsupp.s"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/mpc_7xx_603e.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/__exception.s"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/dolphin_trk.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/main_TRK.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/dolphin_trk_glue.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/targcont.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/target_options.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/mslsupp.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/UDP_stubs.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/ddh/main.c",
                       extra_cflags=["-inline deferred", "-sdata 8"]),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/CircleBuffer.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/gdev/main.c",
                       extra_cflags=["-inline deferred", "-sdata 8"]),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/MWTRACE.c"),
                Object(Matching, "Dolphin/TRK_MINNOW_DOLPHIN/MWCriticalSection_gc.cpp"),
            ],
            extra_cflags=["-inline deferred", "-sdata 0", "-sdata2 0"]
        ),
        DolphinLib(
            "amcstubs",
            [
                Object(Matching, "Dolphin/amcstubs/AmcExi2Stubs.c"),
            ]
        ),
        DolphinLib(
            "odenotstub",
            [
                Object(Matching, "Dolphin/odenotstub/odenotstub.c"),
            ]
        ),
        DebuggerLib(
            "OdemuExi2",
            [
                # The demos (versions 0 and 1) link a later build of this library, made with another compiler
                # version. Its functions are in the opposite order, as -inline deferred leaves them.
                Object(Matching, "Dolphin/OdemuExi2/DebuggerDriver.c",
                       **({"mw_version": "GC/1.2.5n", "extra_cflags": ["-inline deferred"]} if version_num < 2 else {})),
            ]
        ),
        DolphinLib(
            "exi",
            [
                Object(Matching, "Dolphin/exi/EXIBios.c"),
                Object(Matching, "Dolphin/exi/EXIUart.c"),
            ],
            extra_cflags=["-str noreadonly"]
        ),
        DolphinLib(
            "si",
            [
                Object(Matching, "Dolphin/si/SIBios.c"),
                Object(Matching, "Dolphin/si/SISamplingRate.c"),
            ],
            extra_cflags=["-str noreadonly"]
        ),
        {
            "lib": "unk",
            "mw_version": "GC/2.6",
            "cflags": cflags_base + ["-O4,p", "-sym on"],
            "host": False,
            "objects": [
                Object(Matching, "main/file/aram_stack.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/file/disk_read.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/system/main.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/system/build_date.c", extra_cflags=build_date_flags),
                Object(Matching, "main/system/rel_loader.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/ui/bezier.c"),
                Object(Matching, "main/ui/ui_keyframe.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/ui/ui_draw.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/text/text.c",
                       extra_cflags=["-cpp_exceptions on", "-common on", f"-i build/{config.version}/include"]),
                Object(Matching, "main/text/text_draw_conditional.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/text/text_init.c"),
                Object(Matching, "main/model/y_scale.c"),
                Object(Matching, "main/model/model.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/ui/transition_portrait_draw.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/ui/match_transition.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/ui/scene_transition.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/sound/sound_setup.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/file/character_files.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/model/objinit.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/model/actor_array.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/model/character_lighting.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/system/progressive_mode.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/system/sub.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/model/morph_tracks.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/model/bone_look_at.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/effects/particle_effects.c", extra_cflags=["-cpp_exceptions on", "-inline deferred"]),
                Object(Matching, "main/ui/spani_default.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/team_state.c"),
                Object(Matching, "main/team_management/roster_data.c"),
                Object(Matching, "main/team_management/character_tables.c"),
                Object(Matching, "main/mcard/save_state.c"),
                Object(Matching, "main/model/stadium_lights.c"),
                Object(Matching, "main/ui/ui_pools.c", extra_cflags=["-common on"]),
                Object(Matching, "main/model/body_physics.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/graphics/screen_capture.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/graphics/shadow_blob.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/mcard/mcard_scene.c",
                       extra_cflags=["-cpp_exceptions on", f"-i build/{config.version}/include"]),
                Object(Matching, "main/mcard/save_data.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/challenge/cap_application.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/orderchange.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/team_management.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/team_management/create_team_management_ingame.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/create_team_management_pregame.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/graphics/gx_perf_overlay.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/start_game.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/frontend/control_options_screen.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/game_settings_input.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/game_settings_init.c", extra_cflags=["-common on"]),
                Object(Matching, "main/frontend/stadium_select_dol.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/game_settings_values.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/frontend/game_settings_update.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/game_settings_screen.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/mcard/mcard_message_box.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/effects/hand_foot_effects.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/effects/foot_effect.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/model/hand_items.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/effects/dust_window_effect.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/effects/dust.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/effects/slide_effect.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/character_select.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/model/actor_fade.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/graphics/camera_projection.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/frontend/menu_header.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/menu_state.c"),
                Object(Matching, "main/frontend/game_setup_screen.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/menu_numbers.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/star_progression_menu.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/check_stars_exit_view.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/check_stars_move.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/check_stars_menu.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/star_menu.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/scout_flag_menu.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/z_menu.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/menu_layouts.c"),
                Object(Matching, "main/team_management/team_management_screens.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/team_management/team_management_load.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/set_menu_number.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/process_code.c"),
                Object(Matching, "main/frontend/process_code_update.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/cursor_lock.c", extra_cflags=["-common on"]),
                Object(Matching, "main/sound/menu_sound.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/sound/menu_music.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/effects/terrain_effects.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/model/bone_matrix.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/model/bone_callbacks.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/effects/ball_water.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/mb_subfunc.c", extra_cflags=["-cpp_exceptions on", "-inline deferred", "-common on"]),
                Object(Matching, "main/frontend/end_demo.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/boot_scenes.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/stat_rating.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/effects/frame_effect_hooks.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "Dolphin/gd/GDTexture.c", mw_version="GC/1.2.5n"),
                Object(Matching, "main/model/actor_draw_table.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "HVQM4/hvqm4dec.c", mw_version="GC/1.2.5"),
                Object(Matching, "main/challenge/challenge_progress.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/frontend/menu_graphics_load.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/file/dvdsys.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/graphics/debug_font.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/graphics/graphic.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/sound/jukebox.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/system/controller.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/system/controller_init.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/mcard/mcard.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/system/memory_stack.c", extra_cflags=["-common on"]),
                Object(Matching, "main/movie/movie.c", extra_cflags=["-cpp_exceptions on", "-inline deferred", "-common on"]),
                Object(Matching, "main/movie/movie_stream.c", extra_cflags=["-cpp_exceptions on", "-common on"]),
                Object(Matching, "main/sound/sound.c", extra_cflags=["-cpp_exceptions on", "-inline deferred"]),
                Object(Matching, "main/graphics/sprt.c", extra_cflags=["-cpp_exceptions on", "-inline deferred", "-common on"]),
                Object(Matching, "main/graphics/shadow_map.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/graphics/texture_header.c"),
                Object(Matching, "main/system/merge_sort.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/graphics/look_at.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/system/scene_task_list.c", extra_cflags=["-common on"]),
                Object(Matching, "main/system/scene_task_run.c", extra_cflags=["-cpp_exceptions on"]),
                Object(Matching, "main/model/actor_object.c", extra_cflags=["-cpp_exceptions on"]),
            ],
        },
        {
            "lib": "C3",
            "mw_version": "GC/1.3.2",
            "cflags": cflags_base + ["-O4,p", "-sym on", "-cpp_exceptions on"],
            "host": False,
            "objects": [
                Object(Matching, "C3/texPalette/texPalette.c", mw_version="GC/1.2.5n"),
                Object(Matching, "C3/structures/List.c", mw_version="GC/1.2.5n"),
                Object(Matching, "C3/structures/dolphinString.c", mw_version="GC/1.2.5n"),
                Object(Matching, "C3/structures/Tree.c", mw_version="GC/1.2.5n"),
                Object(Matching, "C3/actor/act.c"),
                Object(Matching, "C3/actor/actorAnim.c"),
                Object(Matching, "C3/anim/animBank.c"),
                Object(Matching, "C3/anim/animPipe.c"),
                Object(Matching, "C3/actor/boneAnim.c"),
                Object(Matching, "C3/control/frustum.c", extra_cflags=["-common on"]),
                Object(Matching, "C3/control/control.c", extra_cflags=["-inline deferred"]),
                Object(Matching, "C3/geoPalette/DisplayObject.c", mw_version="GC/2.6", extra_cflags=["-common on"]),
                Object(Matching, "C3/geoPalette/normalTable.c"),
                Object(Matching, "C3/geoPalette/geoPalette.c"),
                Object(Matching, "C3/skinning/GQRSetup.c"),
                Object(Matching, "C3/light/light.c"),
                Object(Matching, "C3/skinning/SKNControl.c", extra_cflags=["-common on"]),
                Object(Matching, "C3/skinning/SKNAsm.c"),
            ],
        },
        MusyxLib(
            "musyx",
            [
                Object(Matching, "Musyx/seq.c"),
                Object(Matching, "Musyx/synth.c"),
                Object(Matching, "Musyx/seq_api.c"),
                Object(Matching, "Musyx/snd_synthapi.c"),
                Object(Matching, "Musyx/stream.c"),
                Object(Matching, "Musyx/synthdata.c"),
                Object(Matching, "Musyx/synthmacros.c"),
                Object(Matching, "Musyx/synthvoice.c"),
                Object(Matching, "Musyx/synth_ac.c"),
                Object(Matching, "Musyx/synth_adsr.c"),
                Object(Matching, "Musyx/synth_vsamples.c"),
                Object(Matching, "Musyx/synth_dbtab.c"),
                Object(Matching, "Musyx/s_data.c"),
                Object(Matching, "Musyx/hw_dspctrl.c"),
                Object(Matching, "Musyx/hw_volconv.c"),
                Object(Matching, "Musyx/snd3d.c"),
                Object(Matching, "Musyx/snd_init.c"),
                Object(Matching, "Musyx/snd_math.c"),
                Object(Matching, "Musyx/snd_midictrl.c"),
                Object(Matching, "Musyx/snd_service.c"),
                Object(Matching, "Musyx/hardware.c"),
                Object(Matching, "Musyx/hw_aramdma.c"),
                Object(Matching, "Musyx/dsp_import.c"),
                Object(Matching, "Musyx/hw_dolphin.c"),
                Object(Matching, "Musyx/hw_memory.c"),
                Object(Matching, "Musyx/reverb_fx.c"),
                Object(Matching, "Musyx/reverb.c"),
                Object(Matching, "Musyx/chorus_fx.c"),
            ],
            flags=[
                "-proc gekko",
                "-nodefaults",
                "-Cpp_exceptions off",
                "-RTTI off",
                "-fp hard",
                "-fp_contract on",
                "-O4,p",
                "-maxerrors 1",
                "-enum int",
                "-inline auto",
                "-str reuse",
                "-nosyspath",
                "-i include",
                *LIB_INCLUDE_FLAGS,
                f"-i build/{config.version}/include",
                f"-DVERSION={version_num}",
                "-DNONMATCHING=0",],
            extra_cflags=["-str reuse,pool,readonly",
                          "-fp_contract off", 
                          "-use_lmw_stmw off"]
        ),
        Rel(
            "game",
            [
                Object(Matching, "game/match_setup/game_rel_entry.c"),
                Object(Matching, "game/match_setup/loading_state.c"),
                Object(Matching, "game/ball/collision_primitives.c"),
                Object(Matching, "game/math/spline.c"),
                Object(Matching, "game/stadium/stadium_draw.c", extra_cflags=["-common on"]),
                Object(Matching, "game/ball/ball_physics.c"),
                Object(Matching, "game/batting/batter.c"),
                Object(Matching, "game/camera/camera.c", extra_cflags=["-common on"]),
                Object(Matching, "game/match_setup/ai_tables.c"),
                Object(Matching, "game/pitching/pitcher_stamina.c"),
                Object(Matching, "game/match_setup/ai_defaults.c"),
                Object(Matching, "game/match_setup/at_bat_setup.c"),
                Object(Matching, "game/batting/batter_ai.c"),
                Object(Matching, "game/pitching/pitcher_ai.c"),
                Object(Matching, "game/hud/runner_items.c"),
                Object(Matching, "game/match_setup/versus_screens.c"),
                Object(Matching, "game/animation/animation_init.c"),
                Object(Matching, "game/fielding/fielder.c"),
                Object(Matching, "game/match_setup/match_loading.c"),
                Object(Matching, "game/match_setup/gameplay_tables.c"),
                Object(Matching, "game/match_setup/match_main.c", extra_cflags=["-common on"]),
                Object(Matching, "game/match_setup/match_end.c"),
                Object(Matching, "game/match_setup/match_flow.c"),
                Object(Matching, "game/animation/animation_dispatch.c"),
                Object(Matching, "game/ball/ball_visuals.c"),
                Object(Matching, "game/match_setup/character_constants.c"),
                Object(Matching, "game/batting/star_hit_sprites.c"),
                Object(Matching, "game/animation/defence_animation.c"),
                Object(Matching, "game/match_setup/match_transitions.c"),
                Object(Matching, "game/match_setup/transition_init.c"),
                Object(Matching, "game/animation/offence_animation.c"),
                Object(Matching, "game/match_setup/scene_skip.c"),
                Object(Matching, "game/match_setup/controller_input.c"),
                Object(Matching, "game/stats/stat_lookups.c"),
                Object(Matching, "game/match_setup/roster_init.c"),
                Object(Matching, "game/pitching/pitcher.c"),
                Object(Matching, "game/stats/stat_tracking.c"),
                Object(Matching, "game/replay/replay_inputs.c", extra_cflags=["-common on"]),
                Object(Matching, "game/replay/replay_state.c", extra_cflags=["-common on"]),
                Object(Matching, "game/baserunning/runner.c", extra_cflags=["-common on"]),
                Object(Matching, "game/sound/m_sound.c", extra_cflags=["-common on"]),
                Object(Matching, "game/sound/sound_bank_loading.c"),
                Object(Matching, "game/hud/outs_indicator.c"),
                Object(Matching, "game/hud/toyfield_score_update.c"),
                Object(Matching, "game/hud/hud_scoreboard.c"),
                Object(Matching, "game/match_setup/match_scene.c"),
                Object(Matching, "game/hud/hud_gauges.c"),
                Object(Matching, "game/stats/run_scoring.c"),
                Object(Matching, "game/ball/ball_trajectory.c"),
                Object(Matching, "game/batting/at_bat_results.c"),
                Object(Matching, "game/math/game_math.c", extra_cflags=["-inline deferred,auto", "-fp_contract on"]),
                Object(Matching, "game/fielding/fielder_ai.c"),
                Object(Matching, "game/match_setup/pause_menu.c", extra_cflags=["-common on"]),
                Object(Matching, "game/practice/batting_practice.c", extra_cflags=["-common on"]),
                Object(Matching, "game/practice/fielding_practice.c"),
                Object(Matching, "game/practice/guided_practice.c"),
                Object(Matching, "game/practice/practice_menu.c"),
                Object(Matching, "game/practice/pitching_practice.c"),
                Object(Matching, "game/practice/baserunning_practice.c"),
                Object(Matching, "game/ball/foul_detection.c"),
                Object(Matching, "game/stadium/stadium_framework.c", extra_cflags=["-common on"]),
                Object(Matching, "game/animation/scene_effects.c", extra_cflags=["-common on"]),
                Object(Matching, "game/batting/charge_effects.c"),
                Object(Matching, "game/stadium/sta_c1.c"),
                Object(Matching, "game/animation/keyframed_sprite_effect.c"),
                Object(Matching, "game/stadium/sta_c0.c"),
                Object(Matching, "game/pitching/perfect_pitch_gfx.c"),
                Object(Matching, "game/pitching/pitcher_fire_effect.c"),
                Object(Matching, "game/stadium/stadium_star.c"),
                Object(Matching, "game/stadium/sta_c2.c"),
                Object(Matching, "game/minigame/toy_field.c"),
                Object(Matching, "game/minigame/minigame_fielder_anim.c"),
                Object(Matching, "game/stadium/sta_c3.c"),
                Object(Matching, "game/stadium/sta_c6.c"),
                Object(Matching, "game/minigame/toy_field_hud.c"),
                Object(Matching, "game/stadium/sta_c5.c"),
                Object(Matching, "game/stadium/sta_c4.c"),
                Object(Matching, "game/camera/camera_script.c"),
                Object(Matching, "game/minigame/minigame_framework.c", extra_cflags=["-common on"]),
                Object(Matching, "game/minigame/bobomb_derby.c"),
                Object(Matching, "game/minigame/wall_ball.c"),
                Object(Matching, "game/minigame/minigame_models.c"),
                Object(Matching, "game/minigame/minigame_hud.c"),
                Object(Matching, "game/minigame/barrel_batter.c"),
                Object(Matching, "game/minigame/star_dash.c"),
                Object(Matching, "game/minigame/chain_chomp_sprint.c"),
                Object(Matching, "game/minigame/piranha_panic.c"),
                Object(Matching, "game/minigame/minigame_effects.c"),
                Object(Matching, "game/practice/practice_scene.c"),
                Object(Matching, "game/practice/free_fielding_practice.c"),
                Object(Matching, "game/batting/star_swing_peach_daisy.c"),
                Object(Matching, "game/batting/star_effect_glow.c"),
                Object(Matching, "game/stats/stat_book.c"),
                Object(Matching, "game/batting/star_swing_bowser.c"),
                Object(Matching, "game/ball/ball_collision_burst.c"),
                Object(Matching, "game/minigame/minigame_winner_spotlight.c"),
                Object(Matching, "game/batting/star_swing_wario_waluigi.c"),
                Object(Matching, "game/challenge/star_missions.c", extra_cflags=["-common on"]),
                Object(Matching, "game/practice/practice_model_load.c"),
                Object(Matching, "game/animation/star_sparks.c"),
                Object(Matching, "game/animation/actor_transform.c"),
                Object(Matching, "game/minigame/kinoko.c"),
                Object(Matching, "game/ball/ball_fielder_collision.c"),
                Object(Matching, "game/stadium/stadium_scoreboard_digits.c"),
            ]
        ),
         Rel(
            "menus",
            [
                Object(Matching, "menus/system/menu_rel.c"),
                Object(Matching, "menus/system/empty_file_1.c"),
                Object(Matching, "menus/system/empty_file_2.c"),
                Object(Matching, "menus/system/empty_file_3.c"),
                Object(Matching, "menus/system/menu_boot.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/system/menu_music.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/system/yd_step.c"),
                Object(Matching, "menus/system/menu_utils.c"),
                Object(Matching, "menus/main_menu/main_menu.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/character_select/character_select.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/stadium_select/stadium_select.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/stadium_select/empty_file_4.c"),
                Object(Matching, "menus/captain_select/teamselect.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/captain_select/captain_select.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/captain_select/captain_model_load.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/options/options_screen.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/system/model_state_reset.c"),
                Object(Matching, "menus/system/after_match.c"),
                Object(Matching, "menus/system/menu_tables_init.c"),
                Object(Matching, "menus/challenge/challenge_screen.c"),
                Object(Matching, "menus/challenge/challenge_board.c"),
                Object(Matching, "menus/challenge/challenge_movie.c"),
                Object(Matching, "menus/challenge/challenge_popups.c"),
                Object(Matching, "menus/challenge/challenge_window_ui.c"),
                Object(Matching, "menus/challenge/challenge_windows.c"),
                Object(Matching, "menus/challenge/challenge_player_growth.c"),
                Object(Matching, "menus/challenge/challenge_map_warp.c"),
                Object(Matching, "menus/challenge/challenge_shop.c"),
                Object(Matching, "menus/challenge/challenge_map_events.c"),
                Object(Matching, "menus/challenge/challenge_script.c"),
                Object(Matching, "menus/challenge/challenge_common.c"),
                Object(Matching, "menus/challenge/challenge_message.c"),
                Object(Matching, "menus/challenge/challenge_save_select.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/dictionary/dictionary.c"),
                Object(Matching, "menus/records/records_screen.c"),
                Object(Matching, "menus/challenge/challenge_map_actors.c"),
                Object(Matching, "menus/main_menu/progressive_scan.c"),
                Object(Matching, "menus/character_select/character_select_overlay.c"),
                Object(Matching, "menus/captain_select/captain_select_overlay.c"),
                Object(Matching, "menus/character_select/team_select_ui.c"),
                Object(Matching, "menus/stadium_select/stadium_select_ui.c"),
                Object(Matching, "menus/records/records_trophy_scene.c"),
                Object(Matching, "menus/challenge/challenge_save_select_ui.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/challenge/challenge_map_models.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/main_menu/title_screen.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/challenge/challenge_map_objects.c"),
                Object(Matching, "menus/challenge/challenge_map_object_states.c"),
                Object(Matching, "menus/system/menu_camera.c"),
                Object(Matching, "menus/challenge/challenge_tables.c"),
                Object(Matching, "menus/options/options_ui.c"),
                Object(Matching, "menus/records/records_flags.c", extra_cflags=["-common on"]),
                Object(Matching, "menus/system/menu_work_buffer.c", extra_cflags=["-common on"]),
            ]
        ),
        Rel(
            "debug",
            [
                Object(Matching, "debug/debug_menu.c"),
                Object(Matching, "debug/stadium_viewer/collision_draw.c"),
                Object(Matching, "debug/stadium_viewer/stadium_viewer.c", extra_cflags=["-common on"]),
                Object(Matching, "debug/viewer_2d.c", extra_cflags=["-common on"]),
                Object(Matching, "debug/sound_test.c", extra_cflags=["-common on"]),
                Object(Matching, "debug/character_viewer.c"),
                Object(Matching, "debug/skin_test.c"),
                Object(Matching, "debug/test_scenes.c"),
                Object(Matching, "debug/hand_track.c", extra_cflags=["-common on"]),
                Object(Matching, "debug/debug_camera.c"),
                Object(Matching, "debug/particle_editor.c"),
                Object(Matching, "debug/movie_player.c"),
                Object(Matching, "debug/bat_sim.c"),
            ]
        )
    ]

    for lib in libs:
        for obj in lib["objects"]:
            for prefix in sorted(LIB_SOURCE_DIRS, key=len, reverse=True):
                if obj.name.startswith(prefix):
                    obj.options["src_dir"] = LIB_SOURCE_DIRS[prefix]
                    obj.options["source"] = obj.name[len(prefix):]
                    break

    return libs


# Each folder of src/ is a module. These are the libraries whose compiler
# settings a new file in it gets.
NEW_SOURCE_LIBS = {"main": "unk", "game": "game", "menus": "menus", "debug": "debug"}


def add_new_sources(config: ProjectConfig) -> Dict[str, List[str]]:
    """Add the files in src/ that game_libs() doesn't list, which a mod added.

    Returns their names by module. Only a --non-matching build takes them, so a
    stray file can't get into a build that is checked against the original.
    """
    listed = {obj.name for lib in config.libs for obj in lib["objects"]}
    found = sorted(
        path.relative_to("src").as_posix()
        for path in Path("src").rglob("*")
        if path.suffix in (".c", ".cp", ".cpp")
    )
    new = [name for name in found if name not in listed]
    if new and not config.non_matching:
        sys.exit(
            "Not listed in objects.py:\n"
            + "".join(f"  src/{name}\n" for name in new)
            + "To build a mod with new files, run: python configure.py --non-matching"
        )

    sources: Dict[str, List[str]] = {}
    for name in new:
        module = name.split("/")[0]
        if module not in NEW_SOURCE_LIBS:
            sys.exit(f"src/{name} must be in one of these folders of src/: {', '.join(NEW_SOURCE_LIBS)}")
        lib = next(lib for lib in config.libs if lib["lib"] == NEW_SOURCE_LIBS[module])
        lib["objects"].append(Object(True, name))
        sources.setdefault(module, []).append(name)
    return sources
