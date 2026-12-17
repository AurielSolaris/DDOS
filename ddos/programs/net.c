#include "winsock.h"

/* The mutually exclusive HTTP and Wi-Fi commands share one data-page buffer
   to leave the native program's single stack page available for calls. */
static char buffer[WLAN_BUFFER];

static int error(const char *s)
{
    write(2, s, strlen(s));
    return 1;
}

static int literal(const char *s, uint32_t *ip)
{
    unsigned v = 0;
    for (unsigned i = 0; i < 4; i++) {
        if (*s < '0' || *s > '9')
            return 0;
        unsigned b = 0;
        while (*s >= '0' && *s <= '9') {
            b = b * 10 + *s++ - '0';
            if (b > 255)
                return 0;
        }
        v = v * 256 + b;
        if (i != 3 && *s++ != '.')
            return 0;
    }
    if (*s)
        return 0;
    *ip = v;
    return 1;
}

static void number(unsigned n)
{
    char buf[10];
    unsigned i = sizeof(buf);
    do {
        buf[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    write(1, buf + i, sizeof(buf) - i);
}

static int ping(uint32_t ip)
{
    int ms = IcmpSendEcho(ip);
    if (ms < 0)
        return error(ms == -19 ? "Network unavailable\n" : "Echo request timed out\n");
    write(1, "Reply from ", 11);
    for (int i = 24; i >= 0; i -= 8) {
        number(ip >> i & 255);
        write(1, i ? "." : " ", 1);
    }
    number(ms);
    write(1, " ms\n", 4);
    return 0;
}

static int get(SOCKET s, const char *authority, const char *path)
{
    const char *parts[] = {"GET ", path, " HTTP/1.0\r\nHost: ", authority,
                           "\r\nConnection: close\r\n\r\n"};
    unsigned size = 0;
    for (unsigned i = 0; i < 5; i++) {
        unsigned len = strlen(parts[i]);
        if (len > sizeof(buffer) - size)
            return error("URL too long\n");
        memcpy(buffer + size, parts[i], len);
        size += len;
    }
    for (unsigned i = 0; i < size;) {
        int n = WSASend(s, buffer + i, size - i);
        if (n <= 0)
            return error("HTTP send failed\n");
        i += n;
    }
    for (;;) {
        int n = WSARecv(s, buffer, sizeof(buffer));
        if (n < 0)
            return error("HTTP receive failed\n");
        if (!n)
            return 0;
        if (write(1, buffer, n) != n)
            return 1;
    }
}

static int matches(const char *s, const char *name)
{
    while (*s && (*s | 32) == *name) {
        ++s;
        ++name;
    }
    return !*s && !*name;
}

static int wifi(int argc, char **argv)
{
    const char *arg = argc == 2 ? argv[1] : "status";
    unsigned op = matches(arg, "status") ? WLAN_STATUS : matches(arg, "list") ? WLAN_LIST :
                  matches(arg, "connect") ? WLAN_CONNECT : 0;
    if (!op || argc > 2)
        return error("Usage: wifi [status|list|connect]\n");
    int n = NtCall(NtWlanControl, op, (uintptr_t)buffer, 0, 0, 0, 0);
    if (n < 1)
        return error("Wi-Fi bridge unavailable. Boot with --wifi on a Linux host.\n");
    write(1, buffer + 1, n - 1);
    return buffer[0] != '+';
}

int main(int argc, char **argv)
{
    const char *cmd = argv[0];
    for (const char *p = cmd; *p; p++)
        if (*p == '/')
            cmd = p + 1;
    if (matches(cmd, "wifi"))
        return wifi(argc, argv);
    int echo = *cmd == 'p' || *cmd == 'P';
    if (argc != 2)
        return error(echo ? "Usage: ping HOST\n" : "Usage: http HOST[:PORT][/PATH]\n");
    const char *url = argv[1];
    if (!echo) {
        const char *prefix = "http://";
        unsigned i = 0;
        while (prefix[i] && prefix[i] == url[i])
            i++;
        if (!prefix[i])
            url += i;
    }
    for (const char *p = url; *p; p++)
        if ((unsigned char)*p <= 32 || *p == 127)
            return error("Invalid address\n");
    char name[254], authority[261];
    unsigned i = 0, port = 80;
    while (url[i] && url[i] != ':' && url[i] != '/') {
        if (i >= sizeof(name) - 1)
            return error("Host too long\n");
        name[i] = url[i];
        i++;
    }
    if (!i || (echo && url[i]))
        return error("Invalid host\n");
    name[i] = 0;
    if (url[i] == ':') {
        unsigned start = ++i;
        port = 0;
        while (url[i] >= '0' && url[i] <= '9') {
            port = 10 * port + url[i++] - '0';
            if (i - start > 5 || port > 65535)
                return error("Invalid port\n");
        }
        if (!port || (url[i] && url[i] != '/'))
            return error("Invalid port\n");
    }
    memcpy(authority, url, i);
    authority[i] = 0;
    uint32_t ip;
    if (!literal(name, &ip) && DnsQueryA(name, &ip) < 0)
        return error("DNS lookup failed\n");
    if (echo)
        return ping(ip);
    SOCKET s = WSASocketA();
    if (s < 0)
        return error("Socket unavailable\n");
    int rc = WSAConnect(s, ip, port) < 0 ? error("TCP connection failed\n")
                                         : get(s, authority, url[i] ? url + i : "/");
    closesocket(s);
    return rc;
}
