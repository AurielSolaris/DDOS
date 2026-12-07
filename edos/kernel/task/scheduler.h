#ifndef EDOS_SCHEDULER_H
#define EDOS_SCHEDULER_H

struct process;

void schedule_session(struct process *initial, const char *desktop_app);

#endif
