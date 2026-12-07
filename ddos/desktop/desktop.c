#include <edos/desktop_status.h>

#include <stdio.h>
#include <unistd.h>

int main(void)
{
    puts("Starting NanoWM. Press Esc to return to the console.");
    fflush(stdout);
    if (syscall(DDOS_DESKTOP_START) < 0) {
        perror("desktop");
        return 1;
    }
    return 0;
}
