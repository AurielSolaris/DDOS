#include "ddos.h"
#include <edos/doas.h>

static int error(const char *text)
{
    write(2, text, strlen(text));
    return 1;
}

static int matches(const char *argument, const char *command)
{
    while (*command) {
        char ch = *argument++;
        if (ch >= 'A' && ch <= 'Z')
            ch += 'a' - 'A';
        if (ch != *command++)
            return 0;
    }
    return !*argument;
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return error("Usage: DOAS {CFDISK|AUTO-PART} DEVICE or DOAS DOS PROGRAM DEVICE\n");
    int dos = matches(argv[1], "dos");
    const char *command = dos ? "dos" : matches(argv[1], "cfdisk") ? "cfdisk" :
                          matches(argv[1], "auto-part") ? "auto-part" : 0;
    if (!command)
        return error("doas: command is outside the disk administration policy\n");
    if (argc != (dos ? 4 : 3))
        return error("Usage: DOAS {CFDISK|AUTO-PART} DEVICE or DOAS DOS PROGRAM DEVICE\n");
    const char *device = argv[dos ? 3 : 2];
    long result = NtCall(NtExecuteAuthorizedDiskTool, (uintptr_t)command, (uintptr_t)device,
                               dos ? (uintptr_t)argv[2] : 0, 0, 0, 0);
    if (result == -13)
        return error("doas: authorization denied or disk is protected\n");
    if (result == -2)
        return error("doas: disk tool is not installed\n");
    if (result == -19)
        return error("doas: select an attached physical disk\n");
    return error("doas: could not launch disk tool\n");
}
