"""Adapt htop's platform scaffolding to the DDOS snapshot ABI."""
from pathlib import Path
import re
import shutil
import sys

source = Path(sys.argv[1])
port = Path(__file__).resolve().parent
backend = source / "ddos"
backend.mkdir(exist_ok=True)

for name in ("Platform.h", "Platform.c", "ProcessField.h", "UnsupportedProcess.c",
             "UnsupportedProcess.h", "UnsupportedProcessTable.h"):
    original = (source / "unsupported" / name).read_text()
    (backend / name.replace("Unsupported", "Ddos")).write_text(
        original.replace("unsupported/", "ddos/").replace("Unsupported", "Ddos")
    )

for name in ("DdosMachine.c", "DdosMachine.h", "DdosProcessTable.c"):
    shutil.copyfile(port / name, backend / name)

path = backend / "DdosProcess.h"
path.write_text(path.read_text().replace("   /* Add platform specific fields */",
                                        "   uint32_t runtimeMillis;\n   unsigned layer;"))
path = backend / "ProcessField.h"
path.write_text(path.read_text().replace("   // End of list", "   DDOS_LAYER, \\\n   // End of list"))
path = backend / "DdosProcess.c"
text = path.read_text().replace('   [0] = { .name = "",', '''   [DDOS_LAYER] = { .name = "LAYER", .title = "LAYER ", .description = "DDOS execution layer" },
   [0] = { .name = "",''')
a = text.index("   const DdosProcess* up")
b = text.index("static int DdosProcess_compareByKey", a)
text = text[:a] + '''   const DdosProcess* proc = (const DdosProcess*) super;
   if (field == DDOS_LAYER) {
      char layer[] = { ' ', ' ', ' ', ' ', '0' + proc->layer, ' ', 0 };
      RichString_appendWide(str, CRT_colors[DEFAULT_COLOR], layer);
   } else {
      Process_writeField(&proc->super, str, field);
   }
}

''' + text[b:]
a = text.index("   (void) p1;")
b = text.index("\n}\n", a)
text = text[:a] + '''   if (key == DDOS_LAYER)
      return (p1->layer > p2->layer) - (p1->layer < p2->layer);
   return Process_compareByKey_Base(v1, v2, key);''' + text[b:]
path.write_text(text)

path = backend / "Platform.c"
text = path.read_text().replace('#include "ddos/Platform.h"',
                                '#include "ddos/Platform.h"\n#include "ddos/DdosMachine.h"')
text = text.replace("#include <math.h>", "#include <math.h>\n#include <stdlib.h>")
text = text.replace("PID USER PRIORITY NICE M_VIRT M_RESIDENT STATE", "PID LAYER M_VIRT M_RESIDENT STATE")
text = text.replace("Platform_unsupported[] = \"unsupported\"", "Platform_ddos[] = \"DDOS\"")
text = text.replace("Platform_unsupported", "Platform_ddos")
text = text.replace("   /* no platform-specific setup needed */\n   return true;",
                    '''   if (setenv("TERM", "ddos-cfdisk", 1) < 0 ||
       setenv("HTOPRC", "D:/htoprc", 0) < 0)
      return false;
   return true;''', 1)
text = text.replace("int Platform_getUptime(void) {\n   return 0;",
                    "int Platform_getUptime(void) {\n   struct ddos_kinfo_snapshot snapshot;\n"
                    "   return ddos_bsd_getprocs(&snapshot) == 0 ? (int)(snapshot.uptime_millis / 1000) : 0;")
text = text.replace("   *one = 0;\n   *five = 0;\n   *fifteen = 0;", "   *one = *five = *fifteen = NAN;")
text = text.replace("   this->curItems = 1;\n\n   return 0.0;", """   const DdosMachine* host = (const DdosMachine*) this->host;
   v[CPU_METER_NORMAL] = host->percentBusy;
   this->curItems = CPU_METER_NORMAL + 1;
   return host->percentBusy;""")
text = text.replace("""   double* v = this->values;
   v[MEMORY_CLASS_USED] = NAN;
   v[MEMORY_CLASS_CACHED] = NAN;""", """   const DdosMachine* host = (const DdosMachine*) this->host;
   this->total = host->super.totalMem;
   this->values[MEMORY_CLASS_USED] = host->snapshot.used_bytes / 1024;
   this->values[MEMORY_CLASS_CACHED] = 0;""")
text = text.replace("   *used = 1337;\n   *max = 4711;", "   *used = *max = NAN;")
path.write_text(text)

path = source / "configure.ac"
text = path.read_text()
text = text.replace('case "$host_os" in\nlinux*|gnu*)', '''AC_ARG_ENABLE([ddos], [AS_HELP_STRING([--enable-ddos], [build the DDOS backend])])
if test "$enable_ddos" = yes; then
   my_htop_platform=ddos
   AC_DEFINE([HTOP_DDOS], [], [Building for DDOS.])
else
case "$host_os" in
linux*|gnu*)''', 1)
text = text.replace("esac\n\n# Enable extensions", "esac\nfi\n\n# Enable extensions", 1)
text = text.replace("AM_CONDITIONAL([HTOP_UNSUPPORTED]", "AM_CONDITIONAL([HTOP_DDOS], [test \"$my_htop_platform\" = ddos])\nAM_CONDITIONAL([HTOP_UNSUPPORTED]", 1)
path.write_text(text)

path = source / "Makefile.am"
text = path.read_text()
match = re.search(r"unsupported_platform_headers = .*?\nendif\n", text, re.S)
ddos = match.group(0).replace("unsupported", "ddos").replace("Unsupported", "Ddos").replace("HTOP_UNSUPPORTED", "HTOP_DDOS")
ddos = ddos.replace("\tddos/Platform.c \\", "\tddos/Platform.c \\\n\tddos/process_status.c \\\n\tddos/bsd_process.c \\")
path.write_text(text[:match.end()] + "\n" + ddos + text[match.end():])

# DDOS reports its task arena and CPU time. Swap and load averages are unavailable.
path = source / "Settings.c"
text = path.read_text().replace("size_t sizes[] = { 3, 3 };", "size_t sizes[] = { 2, 2 };", 1)
text = text.replace('   this->hColumns[0].names[2] = xStrdup("Swap");\n   this->hColumns[0].modes[2] = BAR_METERMODE;\n', "", 1)
text = text.replace('   this->hColumns[1].names[r] = xStrdup("LoadAverage");\n   this->hColumns[1].modes[r++] = TEXT_METERMODE;\n', "", 1)
path.write_text(text)
