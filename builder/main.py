# Copyright 2014-present PlatformIO <contact@platformio.org>
# Modified for platform-ambiq
# SPDX-License-Identifier: Apache-2.0

import sys
from os import makedirs
from os.path import join

from SCons.Script import (
    COMMAND_LINE_TARGETS,
    AlwaysBuild,
    Builder,
    Default,
    DefaultEnvironment,
)

env = DefaultEnvironment()
board = env.BoardConfig()

env.Replace(
    AR="arm-none-eabi-gcc-ar",
    AS="arm-none-eabi-as",
    CC="arm-none-eabi-gcc",
    CXX="arm-none-eabi-g++",
    GDB="arm-none-eabi-gdb",
    OBJCOPY="arm-none-eabi-objcopy",
    RANLIB="arm-none-eabi-gcc-ranlib",
    SIZETOOL="arm-none-eabi-size",
    ARFLAGS=["rc"],
    SIZEPROGREGEXP=r"^(?:\.text|\.ARM\.extab|\.ARM\.exidx|\.data)\s+(\d+).*",
    SIZEDATAREGEXP=r"^(?:\.data|\.bss|\.noinit)\s+(\d+).*",
    SIZECHECKCMD="$SIZETOOL -A -d $SOURCES",
    SIZEPRINTCMD="$SIZETOOL -B -d $SOURCES",
    PROGSUFFIX=".elf",
)

# Allow user to override via pre:script
if env.get("PROGNAME", "program") == "program":
    env.Replace(PROGNAME="firmware")


def objcopy(fmt, suffix):
    return Builder(
        action=env.VerboseAction(
            "$OBJCOPY -O %s $SOURCES $TARGET" % fmt, "Building $TARGET"
        ),
        suffix=suffix,
    )


env.Append(
    BUILDERS=dict(ElfToBin=objcopy("binary", ".bin"), ElfToHex=objcopy("ihex", ".hex"))
)

if not env.get("PIOFRAMEWORK"):
    sys.stderr.write("Error: this platform needs 'framework = arduino'\n")
    env.Exit(1)

#
# Build
#

if "nobuild" in COMMAND_LINE_TARGETS:
    target_elf = join("$BUILD_DIR", "${PROGNAME}.elf")
    target_hex = join("$BUILD_DIR", "${PROGNAME}.hex")
    target_bin = join("$BUILD_DIR", "${PROGNAME}.bin")
else:
    target_elf = env.BuildProgram()
    target_hex = env.ElfToHex(join("$BUILD_DIR", "${PROGNAME}"), target_elf)
    target_bin = env.ElfToBin(join("$BUILD_DIR", "${PROGNAME}"), target_elf)
    env.Depends(target_hex, "checkprogsize")

AlwaysBuild(env.Alias("nobuild", target_hex))
target_buildprog = env.Alias("buildprog", [target_hex, target_bin])

target_size = env.AddPlatformTarget(
    "size",
    target_elf,
    env.VerboseAction("$SIZEPRINTCMD", "Calculating size $SOURCE"),
    "Program Size",
    "Calculate program size",
)

#
# Upload. There is no "erase" target on purpose: a chip erase could destroy the factory radio firmware of the
# Apollo510 Lite series.
#

upload_protocol = env.subst("$UPLOAD_PROTOCOL")
upload_actions = [env.VerboseAction("$UPLOADCMD", "Uploading $SOURCE")]

if upload_protocol == "jlink":

    def _jlink_cmd_script(env, source):
        build_dir = env.subst("$BUILD_DIR")
        makedirs(build_dir, exist_ok=True)
        script_path = join(build_dir, "upload.jlink")
        with open(script_path, "w", encoding="utf8") as fp:
            fp.write('h\nloadfile "%s"\nr\ng\nq\n' % source)
        return script_path

    env.Replace(
        __jlink_cmd_script=_jlink_cmd_script,
        UPLOADER="JLink.exe" if sys.platform == "win32" else "JLinkExe",
        UPLOADERFLAGS=[
            "-device", board.get("debug.jlink_device"),
            "-speed", env.GetProjectOption("debug_speed", "4000"),
            "-if", "swd",
            "-autoconnect", "1",
            "-NoGui", "1",
            "-ExitOnError", "1",
        ],
        UPLOADCMD='$UPLOADER $UPLOADERFLAGS -CommanderScript "${__jlink_cmd_script(__env__, SOURCE)}"',
    )

elif upload_protocol == "pyocd":
    env.Replace(
        UPLOADER="pyocd",
        UPLOADERFLAGS=["load", "--target", board.get("debug.pyocd_target"), "--erase", "sector"],
        UPLOADCMD="$UPLOADER $UPLOADERFLAGS $SOURCE",
    )

elif upload_protocol == "rak":
    env.Replace(
        UPLOADER=join(env.PioPlatform().get_dir(), "builder", "rak_upload.py"),
        UPLOADCMD='"$PYTHONEXE" "$UPLOADER" "$UPLOAD_PORT" "$SOURCE"',
    )
    upload_actions.insert(0, env.VerboseAction(env.AutodetectUploadPort, "Looking for upload port..."))

elif upload_protocol != "custom":
    sys.stderr.write("Warning! Unknown upload protocol %s\n" % upload_protocol)
    upload_actions = []

env.AddPlatformTarget("upload", target_bin if upload_protocol == "rak" else target_hex, upload_actions, "Upload")

Default([target_buildprog, target_size])
