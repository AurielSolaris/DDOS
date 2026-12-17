#ifndef DDOS_WINSOCK_H
#define DDOS_WINSOCK_H
#include "ddos.h"
#include <edos/net.h>

/* EDOS blocking IPv4 subset. Errors are negative and addresses are host order. */
typedef int SOCKET;
static inline SOCKET WSASocketA(void)
{
    return NtCall(NtWSASocketA, 0, 0, 0, 0, 0, 0);
}
static inline int WSAConnect(SOCKET s, uint32_t ip, unsigned port)
{
    return NtCall(NtWSAConnect, s, ip, port, 0, 0, 0);
}
static inline int DnsQueryA(const char *name, uint32_t *ip)
{
    return NtCall(NtDnsQueryA, (uintptr_t)name, (uintptr_t)ip, 0, 0, 0, 0);
}
static inline int IcmpSendEcho(uint32_t ip)
{
    return NtCall(NtIcmpSendEcho, ip, 0, 0, 0, 0, 0);
}
static inline int WSASend(SOCKET s, const void *data, unsigned count)
{
    return NtCall(NtWriteFile, s, (uintptr_t)data, count, 0, 0, 0);
}
static inline int WSARecv(SOCKET s, void *data, unsigned count)
{
    return NtCall(NtReadFile, s, (uintptr_t)data, count, 0, 0, 0);
}
static inline int closesocket(SOCKET s)
{
    return NtCall(NtCloseHandle, s, 0, 0, 0, 0, 0);
}
#endif
