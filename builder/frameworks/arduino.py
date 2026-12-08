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

# build.mcu -> SoC backend in cores/ambiq/soc, FPU, defines for the Ambiq HAL
MCUS = {
    "apollo3": ("apollo3", "fpv4-sp-d16", ["AM_PART_APOLLO3", "AM_PACKAGE_BGA"]),
    "apollo510": ("apollo5", "auto", ["AM_PART_APOLLO510"]),
    "apollo510L": ("apollo5", "auto", ["AM_PART_APOLLO510L"]),
}

mcu = board.get("build.mcu")
family, fpu, hal_defines = MCUS[mcu]

CORE_DIR = join(FRAMEWORK_DIR, "cores", "ambiq")
SOC_DIR = join(CORE_DIR, "soc", family)
VARIANT_DIR = join(FRAMEWORK_DIR, "variants", board.get("build.variant"))
HAL_DIR = join(FRAMEWORK_DIR, "system", "hal_ambiq")

if not isdir(join(HAL_DIR, "mcu")):
    env.Exit("Error: %s is empty. Run 'git submodule update --init' in %s" % (HAL_DIR, FRAMEWORK_DIR))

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
    ],
    LINKFLAGS=machine_flags + [
        "-Os",
        "-flto",
        "-nostartfiles",
        "-Wl,--gc-sections",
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

hal_env = env.Clone()
hal_env.Append(
    CCFLAGS=["-w"],
    CPPPATH=[join(HAL_DIR, "mcu", mcu, "hal"), join(HAL_DIR, "utils")],
)
hal = hal_env.BuildLibrary(
    join("$BUILD_DIR", "AmbiqHAL"), join(HAL_DIR, "mcu", mcu, "hal"), hal_filter
)

core = env.BuildLibrary(
    join("$BUILD_DIR", "FrameworkArduino"),
    CORE_DIR,
    ["+<*>", "-<soc/>", "+<soc/*.c>", "+<soc/%s/>" % family],
)

env.Prepend(LIBS=[core, hal])
