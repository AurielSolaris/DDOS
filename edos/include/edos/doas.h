#ifndef DDOS_DOAS_H
#define DDOS_DOAS_H

#include <edos/services.h>

/* Consume the local console's one-shot authorization and replace the caller. */
enum { DDOS_DOAS_EXEC = NtExecuteAuthorizedDiskTool };

#endif
