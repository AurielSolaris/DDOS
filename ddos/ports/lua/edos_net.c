/* Small typed bridge to the same native services as the DDOS Winsock SDK. */
#include "lua.h"
#include "lauxlib.h"
#include <edos/net.h>
#include <arpa/inet.h>
#include <poll.h>
#include <time.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

static int failure(lua_State *L)
{
    int code = errno;
    lua_pushnil(L);
    lua_pushinteger(L, code);
    return 2;
}

static int dns_query(lua_State *L)
{
    size_t length;
    const char *name = luaL_checklstring(L, 1, &length);
    luaL_argcheck(L, length && length <= 253 && !memchr(name, 0, length), 1, "invalid DNS name");
    uint32_t address;
    if (syscall(NtDnsQueryA, name, &address) < 0)
        return failure(L);
    lua_pushinteger(L, address);
    return 1;
}

static int send_echo(lua_State *L)
{
    lua_Integer ip = luaL_checkinteger(L, 1);
    luaL_argcheck(L, ip >= 0 && ip <= UINT32_MAX, 1, "expected a 32-bit IPv4 address");
    long ms = syscall(NtIcmpSendEcho, (uint32_t)ip);
    if (ms < 0)
        return failure(L);
    lua_pushinteger(L, ms);
    return 1;
}

static int resolve_peer(lua_State *L)
{
    size_t length;
    const char *host = luaL_checklstring(L, 1, &length);
    lua_Integer version = luaL_checkinteger(L, 2);
    luaL_argcheck(L, length && length <= 253 && !memchr(host, 0, length), 1, "invalid host");
    luaL_argcheck(L, version == 4 || version == 6, 2, "invalid IP version");
    uint8_t peer[16];
    int family = version == 6 ? AF_INET6 : AF_INET;
    if (!inet_pton(family, host, peer)) {
        if (strchr(host, ':') || strspn(host, "0123456789.") == length) {
            errno = EINVAL;
            return failure(L);
        }
        if (version == 6) {
            if (syscall(NtDnsQueryAAAA, host, peer) < 0)
                return failure(L);
        } else {
            uint32_t address;
            if (syscall(NtDnsQueryA, host, &address) < 0)
                return failure(L);
            address = htonl(address);
            memcpy(peer, &address, 4);
        }
    }
    char text[INET6_ADDRSTRLEN];
    lua_pushlstring(L, (char *)peer, version == 6 ? 16 : 4);
    lua_pushstring(L, inet_ntop(family, peer, text, sizeof(text)));
    return 2;
}

static void echo_peer(lua_State *L, struct edos_echo *e)
{
    size_t length;
    const char *peer = luaL_checklstring(L, 1, &length);
    luaL_argcheck(L, length == 4 || length == 16, 1, "expected a packed IP address");
    e->version = length == 4 ? 4 : 6;
    memcpy(e->peer, peer, length);
}

static unsigned field(lua_State *L, int index, unsigned max)
{
    lua_Integer n = luaL_checkinteger(L, index);
    luaL_argcheck(L, n >= 0 && n <= max, index, "option out of range");
    return n;
}

static int start_echo(lua_State *L)
{
    struct edos_echo e = {0};
    echo_peer(L, &e);
    e.sequence = field(L, 2, UINT16_MAX);
    e.size = field(L, 3, e.version == 6 ? 1452 : 1472);
    e.ttl = field(L, 4, 255);
    e.pattern = field(L, 5, 255);
    if (syscall(NtIcmpEcho, ICMP_SEND, &e) < 0)
        return failure(L);
    lua_pushboolean(L, 1);
    return 1;
}

static int receive_echo(lua_State *L)
{
    struct edos_echo e = {0};
    echo_peer(L, &e);
    int rc = syscall(NtIcmpEcho, ICMP_RECEIVE, &e);
    if (rc < 0)
        return failure(L);
    if (!rc)
        return 0;
    char text[INET6_ADDRSTRLEN];
    lua_pushinteger(L, e.sequence);
    lua_pushinteger(L, e.ttl);
    lua_pushinteger(L, e.size);
    lua_pushinteger(L, e.type);
    lua_pushinteger(L, e.code);
    lua_pushstring(L, inet_ntop(e.version == 6 ? AF_INET6 : AF_INET, e.peer, text, sizeof(text)));
    return 6;
}

static int ticks(lua_State *L)
{
    uint32_t time[2];
    if (syscall(NtQueryClock32, CLOCK_MONOTONIC, time) < 0)
        return luaL_error(L, "monotonic clock unavailable");
    lua_pushinteger(L, (lua_Integer)time[0] * 1000 + time[1] / 1000000);
    return 1;
}

static int wait_key(lua_State *L)
{
    unsigned ms = field(L, 1, 1000);
    struct pollfd descriptor = {STDIN_FILENO, POLLIN, 0};
    unsigned char key = 0;
    int console = isatty(STDIN_FILENO);
    int rc = syscall(NtPollHandles, &descriptor, console ? 1 : 0, ms);
    if (rc < 0 && errno != EINTR)
        return luaL_error(L, "console wait failed");
    if (rc > 0 && descriptor.revents & POLLIN)
        read(STDIN_FILENO, &key, 1);
    lua_pushboolean(L, rc < 0 || key == 3 || key == 27);
    return 1;
}

int luaopen_edos_net(lua_State *L)
{
    static const luaL_Reg functions[] = {
        {"DnsQueryA", dns_query}, {"IcmpSendEcho", send_echo},
        {"ResolvePeer", resolve_peer}, {"IcmpSend", start_echo}, {"IcmpReceive", receive_echo},
        {"GetTickCount64", ticks}, {"WaitForCancel", wait_key}, {NULL, NULL}
    };
    luaL_newlib(L, functions);
    return 1;
}
