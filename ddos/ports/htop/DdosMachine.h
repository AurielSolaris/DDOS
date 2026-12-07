#ifndef HEADER_DdosMachine
#define HEADER_DdosMachine

#include "Machine.h"
#include <ddos/bsd_process.h>

typedef struct DdosMachine_ {
   Machine super;
   struct ddos_kinfo_snapshot snapshot;
   uint32_t intervalMillis;
   double percentBusy;
   bool sampled;
} DdosMachine;

#endif
