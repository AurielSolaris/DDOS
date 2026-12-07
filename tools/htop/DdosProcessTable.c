#include "config.h"

#include "DdosProcessTable.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ddos/DdosMachine.h"
#include "ddos/DdosProcess.h"

ProcessTable* ProcessTable_new(Machine* host, Hashtable* pidMatchList) {
   DdosProcessTable* this = xCalloc(1, sizeof(*this));
   Object_setClass(this, Class(ProcessTable));
   ProcessTable_init(&this->super, Class(DdosProcess), host, pidMatchList);
   return &this->super;
}

void ProcessTable_delete(Object* cast) {
   DdosProcessTable* this = (DdosProcessTable*) cast;
   ProcessTable_done(&this->super);
   free(this);
}

/* Follow the FreeBSD backend's snapshot-to-Process update model. */
void ProcessTable_goThroughEntries(ProcessTable* super) {
   const DdosMachine* host = (const DdosMachine*) super->super.host;
   for (unsigned i = 0; i < host->snapshot.count; ++i) {
      const struct ddos_kinfo_proc* entry = &host->snapshot.processes[i];
      bool existing = false;
      Process* proc = ProcessTable_getProcess(super, entry->pid, &existing, DdosProcess_new);
      DdosProcess* native = (DdosProcess*) proc;
      Process_setPid(proc, entry->pid);
      Process_setParent(proc, entry->ppid);
      Process_setThreadGroup(proc, entry->pid);
      Process_updateComm(proc, entry->command);
      Process_updateCmdline(proc, entry->command, 0, strlen(entry->command));

      proc->state = entry->state == 'R' ? RUNNING : entry->state == 'S' ? SLEEPING : ZOMBIE;
      proc->time = entry->runtime_millis / 10;
      proc->percent_cpu = existing && host->intervalMillis ?
         fmin(100.0, 100.0 * (entry->runtime_millis - native->runtimeMillis) / host->intervalMillis) : 0.0;
      native->runtimeMillis = entry->runtime_millis;
      native->layer = entry->layer;
      proc->m_virt = entry->virtual_bytes / 1024;
      proc->m_resident = entry->rss_bytes / 1024;
      proc->percent_mem = host->snapshot.memory_bytes ?
         100.0 * entry->rss_bytes / host->snapshot.memory_bytes : 0.0;
      proc->processor = 0;
      proc->nlwp = 1;
      Process_updateCPUFieldWidths(proc->percent_cpu);
      proc->super.show = true;
      proc->super.updated = true;
      ++super->totalTasks;
      if (proc->state == RUNNING)
         ++super->runningTasks;
      if (!existing)
         ProcessTable_add(super, proc);
   }
}
