━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
The SDKs source code and compiled libraries cannot be stored in this repository, but must be downloaded by the user from the Bosch website by accepting the licence agreement.

BMV080 SDK r.11.2.0
BME690 BSEC r.3.2.1

Each project that uses the Bosch SDKs will contain a README file with instructions for copying needed files from the Bosch file tree into the project source tree.
The proprietary files are all pre-compiled static libraries (.a files) and headers, and are gitignored.

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
 BSEC3 (BME690) — r.3.2.1
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
  (gitignored, not in any commit)

   ┌──────────────────────────────────┬──────────────────────┐
   │           Destination            │     Architecture     │
   ├──────────────────────────────────┼──────────────────────┤
   │ esp32s3/libalgobsec.a            │       ESP32-S3       │
   ├──────────────────────────────────┼──────────────────────┤
   │ esp32s3/libalgobsec.a.Size.log   │       ESP32-S3       │
   └──────────────────────────────────┴──────────────────────┘


ESP32 compiled lib
source:
  bsec_v3-2-1-0/algo/bsec_IAQ/bin/esp/esp32_s3/

dest:
  lib/bsec3/src/esp32s3/libalgobsec.a
  lib/bsec3/src/esp32s3/libalgobsec.a.Size.log
  
Public headers
source:
  bsec_v3-2-1-0/algo/bsec_IAQ/inc/
  
dest:
  lib/bsec3/src/inc/bsec_datatypes.h
  lib/bsec3/src/inc/bsec_interface.h


CONFIG profiles
source:
  bsec_v3-2-1-0/algo/bsec_IAQ/config

dest:
  lib/bsec3/src/config/bme690
    bme690_iaq_18v_300s_28d/{bsec_iaq.c, bsec_iaq.config, bsec_iaq.csv, bsec_iaq.h}
    bme690_iaq_18v_300s_4d/ {same 4 files}
    bme690_iaq_18v_3s_28d/  {same 4 files}
    bme690_iaq_18v_3s_4d/   {same 4 files}
    bme690_iaq_33v_300s_28d/{same 4 files}
    bme690_iaq_33v_300s_4d/ {same 4 files}
    bme690_iaq_33v_3s_28d/  {same 4 files}
    bme690_iaq_33v_3s_4d/   {same 4 files}

── Copy guide ──────────────────────────────────────────────────────────────────

1. Compiled library (ESP32-S3)

   SOURCE:  bsec_v3-2-1-0/algo/bsec_IAQ/bin/esp/esp32_s3/
   DEST:    lib/bsec3/src/esp32s3/

    copy bsec_v3-2-1-0/algo/bsec_IAQ/bin/esp/esp32_s3/libalgobsec.a        in    lib/bsec3/src/esp32s3/    folder
    copy bsec_v3-2-1-0/algo/bsec_IAQ/bin/esp/esp32_s3/libalgobsec.a.Size.log   in   lib/bsec3/src/esp32s3/   folder

2. Public headers
   SOURCE  bsec_v3-2-1-0/algo/bsec_IAQ/inc/
   DEST    firmware/polverine-sender/lib/bsec3/src/inc/

    copy  bsec_datatypes.h
    copy  bsec_interface.h 
    
3. Config profiles (bme690)

   SOURCE:  bsec_v3-2-1-0/algo/bsec_IAQ/config/bme690
   DEST:    lib/bsec3/src/config/bme690

   copy
     bme690_iaq_18v_300s_28d
     bme690_iaq_18v_300s_4d 
     bme690_iaq_18v_3s_28d
     bme690_iaq_18v_3s_4d
     bme690_iaq_33v_300s_28d
     bme690_iaq_33v_300s_4d 
     bme690_iaq_33v_3s_28d
     bme690_iaq_33v_3s_4d 

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
 BMV080 SDK — r.11.2.0  
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
    (gitignored, not in any commit)
   
   ┌─────────────────────────────┬──────────────────────┐
   │            File             │     Architecture     │
   ├─────────────────────────────┼──────────────────────┤
   │ esp32s3/lib_bmv080.a        │ ESP32-S3  ← copied   │
   ├─────────────────────────────┼──────────────────────┤
   │ esp32s3/lib_postProcessor.a │ ESP32-S3  ← copied   │
   └─────────────────────────────┴──────────────────────┘


Files to copy :

ESP32 compiled lib
source:
  bmv080-sdk-v11-2-0/api/lib/xtensa_esp32s3/xtensa_esp32s3_elf_gcc/release/

dest:
  .pio/libdeps/polverine/SparkFun BMV080 Arduino Library/src/esp32s3/
    lib_bmv080.a
    lib_postProcessor.a

Lib headers
source:
  bmv080-sdk-v11-2-0/api/inc/
dest:
  .pio/libdeps/polverine/SparkFun BMV080 Arduino Library/src/sfTk/
    bmv080.h
    bmv080_defs.h

── Copy guide ──────────────────────────────────────────────────────────────────

1. Compiled libraries (ESP32-S3)

   SOURCE:  bmv080-sdk-v11-2-0/api/lib/xtensa_esp32s3/xtensa_esp32s3_elf_gcc/release/
   DEST:    .pio/libdeps/polverine/SparkFun BMV080 Arduino Library/src/esp32s3/

   BMV_LIB="bmv080-sdk-v11-2-0/api/lib/xtensa_esp32s3/xtensa_esp32s3_elf_gcc/release"
   BMV_DST=".pio/libdeps/polverine/SparkFun BMV080 Arduino Library/src/esp32s3"

   copy   "$BMV_LIB/lib_bmv080.a"          to    "$BMV_DST/"
   copy   "$BMV_LIB/lib_postProcessor.a"   to    "$BMV_DST/"

2. Public headers

   SOURCE:  bmv080-sdk-v11-2-0/api/inc/
   DEST:    .pio/libdeps/polverine/SparkFun BMV080 Arduino Library/src/sfTk/

   BMV_INC="bmv080-sdk-v11-2-0/api/inc"
   BMV_SFTK=".pio/libdeps/polverine/SparkFun BMV080 Arduino Library/src/sfTk"

   copy  "$BMV_INC/bmv080.h"        to   "$BMV_SFTK/"
   copy  "$BMV_INC/bmv080_defs.h"   to   "$BMV_SFTK/"
