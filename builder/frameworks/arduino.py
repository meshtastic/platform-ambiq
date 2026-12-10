# Copyright 2014-present PlatformIO <contact@platformio.org>
# Modified for platform-ambiq
# SPDX-License-Identifier: Apache-2.0
#
# Arduino core for Ambiq Apollo (framework-arduinoambiq)

from os.path import isdir, join

from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
platform = env.PioPlatform()
board = env.BoardConfig()

FRAMEWORK_DIR = platform.get_package_dir("framework-arduinoambiq")
CMSIS_DIR = platform.get_package_dir("framework-cmsis")
assert isdir(FRAMEWORK_DIR)
assert isdir(CMSIS_DIR)

# build.mcu -> SoC backend in cores/ambiq/soc, FPU, FreeRTOS port, defines for the Ambiq HAL
CM55_PORT = join("ARM_CM55_NTZ", "non_secure")
MCUS = {
    "apollo3": ("apollo3", "fpv4-sp-d16", "ARM_CM4F", ["AM_PART_APOLLO3", "AM_PACKAGE_BGA"]),
    "apollo510": ("apollo5", "auto", CM55_PORT, ["AM_PART_APOLLO510"]),
    "apollo510L": ("apollo5", "auto", CM55_PORT, ["AM_PART_APOLLO510L"]),
}

mcu = board.get("build.mcu")
family, fpu, freertos_port, hal_defines = MCUS[mcu]

CORE_DIR = join(FRAMEWORK_DIR, "cores", "ambiq")
SOC_DIR = join(CORE_DIR, "soc", family)
# A project can bring its own variants (board_build.variants_dir, relative to the project), as Meshtastic does
VARIANTS_DIR = board.get("build.variants_dir", "")
VARIANT_DIR = join(env.subst("$PROJECT_DIR"), VARIANTS_DIR) if VARIANTS_DIR else join(FRAMEWORK_DIR, "variants")
VARIANT_DIR = join(VARIANT_DIR, board.get("build.variant"))
HAL_DIR = join(FRAMEWORK_DIR, "system", "hal_ambiq")
FREERTOS_DIR = join(FRAMEWORK_DIR, "system", "FreeRTOS-Kernel")
LITTLEFS_DIR = join(FRAMEWORK_DIR, "system", "littlefs")

if not isdir(join(HAL_DIR, "mcu")):
    env.Exit(
        "Error: %s is empty. Run 'git submodule update --init' in %s, or install the core from its .git URL"
        % (HAL_DIR, FRAMEWORK_DIR)
    )

machine_flags = [
    "-mthumb",
    "-mcpu=%s" % board.get("build.cpu"),
    "-mfpu=%s" % fpu,
    "-mfloat-abi=hard",
]

env.Append(
    ASFLAGS=machine_flags,
    ASPPFLAGS=["-x", "assembler-with-cpp"],
    CFLAGS=["-std=gnu11"],
    CCFLAGS=machine_flags + [
        "-Os",
        "-flto",
        "--specs=nano.specs",  # struct _reent must match the library
        "-ffunction-sections",
        "-fdata-sections",
        "-Wall",
    ],
    CXXFLAGS=[
        "-std=gnu++17",
        "-fno-rtti",
        "-fno-exceptions",
    ],
    CPPDEFINES=[
        ("F_CPU", "$BOARD_F_CPU"),
        ("ARDUINO", 10813),
        "ARDUINO_ARCH_AMBIQ",
        "gcc",  # selects the section macros in am_hal_global.h
    ] + hal_defines,
    CPPPATH=[
        CORE_DIR,
        SOC_DIR,  # before the HAL: the apollo5 backend replaces am_mcu_apollo.h
        VARIANT_DIR,
        join(HAL_DIR, "mcu", mcu),
        join(HAL_DIR, "mcu"),
        join(HAL_DIR, "CMSIS", "AmbiqMicro", "Include"),
        join(CMSIS_DIR, "CMSIS", "Core", "Include"),
        join(FREERTOS_DIR, "include"),
        join(FREERTOS_DIR, "portable", "GCC", freertos_port),
        LITTLEFS_DIR,
    ],
    LINKFLAGS=machine_flags + [
        "-Os",
        "-flto",
        "-flto-partition=one",  # several need make, which Windows does not have
        "-nostartfiles",
        "-Wl,--gc-sections",
        "-Wl,-u,_printf_float",
        "-Wl,--wrap=__retarget_lock_acquire,--wrap=__retarget_lock_release",  # see main.cpp of the core
        "--specs=nano.specs",
        "--specs=nosys.specs",
    ],
    LIBPATH=[join(CORE_DIR, "soc")],
    LIBSOURCE_DIRS=[join(FRAMEWORK_DIR, "libraries")],
)

if not board.get("build.ldscript", ""):
    env.Replace(LDSCRIPT_PATH=join(SOC_DIR, "%s.ld" % mcu))

hal_filter = [
    "+<*.c>",
    "+<mcu/*.c>",
    # No license, see LICENSES.md in the framework
    "-<mcu/am_hal_cc312*.c>",
    "-<mcu/am_hal_i3c.c>",
    # Needs NemaGFX
    "-<mcu/am_hal_dsi.c>",
]
if mcu == "apollo510":
    # Written for CMSIS 5, the rest of the HAL needs CMSIS 6
    hal_filter.append("-<mcu/am_hal_tpiu.c>")

# am_hal_global.c of the Apollo5 parts has weak stubs for libc that return an error code for everything, even for a
# pointer. Rename them, so that they cannot replace the real ones.
LIBC_STUBS = "_exit _kill _write _getpid _close _lseek _read _sbrk _fstat _isatty".split()

hal_env = env.Clone()
hal_env.Append(
    CCFLAGS=["-w"],
    CPPDEFINES=[(name, "am_hal_unused" + name) for name in LIBC_STUBS],
    CPPPATH=[join(HAL_DIR, "mcu", mcu, "hal"), join(HAL_DIR, "utils")],
)
hal = hal_env.BuildLibrary(
    join("$BUILD_DIR", "AmbiqHAL"), join(HAL_DIR, "mcu", mcu, "hal"), hal_filter
)

freertos_env = env.Clone()
freertos_env.Append(CCFLAGS=["-fno-lto"])  # the assembly of the Cortex-M55 port fails with it
freertos = freertos_env.BuildLibrary(
    join("$BUILD_DIR", "FreeRTOS"),
    FREERTOS_DIR,
    ["+<*.c>", "+<portable/MemMang/heap_3.c>", "+<portable/GCC/%s/*.c>" % freertos_port.replace("\\", "/")],
)

littlefs_env = env.Clone()
littlefs_env.Append(CPPDEFINES=["LFS_NO_DEBUG", "LFS_NO_WARN", "LFS_NO_ERROR"])
littlefs = littlefs_env.BuildLibrary(
    join("$BUILD_DIR", "littlefs"), LITTLEFS_DIR, ["+<lfs.c>", "+<lfs_util.c>"]
)

# The core is linked as objects, not as a library. From a library the linker would silently skip files that only
# replace something, such as interrupt handlers, _sbrk() or the tick timer setup, and keep the weak or libc version.
env.BuildSources(
    join("$BUILD_DIR", "FrameworkArduino"),
    CORE_DIR,
    ["+<*>", "-<soc/>", "+<soc/*.c>", "+<soc/%s/>" % family],
)

env.Prepend(LIBS=[littlefs, freertos, hal])
