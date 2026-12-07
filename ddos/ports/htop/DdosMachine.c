#include "config.h"

#include "DdosMachine.h"

#include <math.h>
#include <stdlib.h>

#include "XUtils.h"

Machine* Machine_new(UsersTable* usersTable, uid_t userId) {
   DdosMachine* this = xCalloc(1, sizeof(*this));
   Machine_init(&this->super, usersTable, userId);
   this->super.existingCPUs = this->super.activeCPUs = 1;
   return &this->super;
}

void Machine_delete(Machine* super) {
   Machine_done(super);
   free(super);
}

bool Machine_isCPUonline(const Machine* host, unsigned int id) {
   return id < host->activeCPUs;
}

void Machine_scan(Machine* super) {
   DdosMachine* this = (DdosMachine*) super;
   uint32_t uptime = this->snapshot.uptime_millis;
   uint32_t busy = this->snapshot.busy_millis;
   if (ddos_bsd_getprocs(&this->snapshot) < 0) {
      this->snapshot.count = 0;
      this->sampled = false;
      this->intervalMillis = 0;
      this->percentBusy = NAN;
      return;
   }
   this->intervalMillis = this->sampled ? this->snapshot.uptime_millis - uptime : 0;
   this->sampled = true;
   this->percentBusy = this->intervalMillis ?
      fmin(100.0, 100.0 * (this->snapshot.busy_millis - busy) / this->intervalMillis) : 0.0;
   super->totalMem = this->snapshot.memory_bytes / 1024;
}

int Machine_getCPUPhysicalCoreID(const Machine* host, unsigned int id) {
   (void) host;
   return (int) id;
}

int Machine_getCPUThreadIndex(const Machine* host, unsigned int id) {
   (void) host;
   (void) id;
   return 0;
}
