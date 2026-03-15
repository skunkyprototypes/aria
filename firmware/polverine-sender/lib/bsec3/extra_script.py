# extra_script.py — PlatformIO SCons extra script for BSEC3 library selection
#
# This script is automatically executed by the PlatformIO build system during
# the pre-build phase. Its purpose is to locate and link the correct pre-compiled
# binary of the BSEC3 algorithm library (libalgobsec) for the target MCU.
#
# Logic overview:
#   1. Reads the target CPU from the BOARD_MCU environment variable.
#   2. Normalises all RISC-V ESP32 variants (e.g. esp32c3, esp32h2, esp32c6)
#      to the common identifier "esp32c3", which maps to the correct binary.
#   3. For ARM-based targets, inspects the LINKFLAGS to extract the exact
#      CPU core (-mcpu=), FPU type (-mfpu=), and float ABI (-mfloat-abi=),
#      since BOARD_MCU only reports the chip name (e.g. rp2040), not the core.
#   4. Resolves the path to the pre-compiled library:
#        - cortex-m4 / cortex-m33 with hard-float ABI → src/<cpu>/<fpu>-<floatabi>/
#        - all other targets                           → src/<cpu>/
#   5. If the resolved path exists, appends it to LIBPATH and links libalgobsec.
#      Otherwise, the build is aborted with an unsupported-target error.

Import('env')
from os.path import join, exists

# We need the equivalent of build.mcu in Arduino board definitions. 
# For ESP this is BOARD_MCU
cpu = env.get("BOARD_MCU")
fpu = ""
floatabi = ""

# For ESP32, all variants except original ESP32 and "S" series are riscv
# The 'esp32c3' target can be used on all riscv ESP32 variants.
if cpu.startswith("esp32") and not (cpu.startswith("esp32s") or cpu == "esp32"):
    cpu = "esp32c3"
    print(f"your CPU is "+cpu)

# For ARM cores, BOARD_MCU is the chip (e.g. rp2040), not the cpu (e.g. cortex-m0plus).
# To find the correct binary, we check the linkflags.
linkflags = env.get("LINKFLAGS", [])
for flag in linkflags:
    if flag.startswith("-mcpu="):
        prefix, divider, cpu = flag.partition("=")
        continue
    elif flag.startswith("-mfpu="):
        prefix, divider, fpu = flag.partition("=")
        continue
    elif flag.startswith("-mfloat-abi="):
        prefix, divider, floatabi = flag.partition("=")
        continue

# For M4 / M33 -- use hardfloat binaries when appropriate
# Use SCons Dir('.') instead of __file__ — the latter is not available when
# the script is executed via exec() in newer SCons / Python 3.11+.
lib_dir = Dir('.').abspath
if cpu in ['cortex-m4', 'cortex-m33'] and floatabi == "hard":
    path = join(lib_dir, "src", cpu, f"{fpu}-{floatabi}")
else:
    path = join(lib_dir, "src", cpu)

if exists(path):
    env.Append(
        LIBPATH=[path],
        LIBS=["algobsec"]
    )
else:
    print(f"BSEC3 is not supported for CPU '{cpu} {floatabi}', path '{path}' doesn't exist")
    exit(1)
