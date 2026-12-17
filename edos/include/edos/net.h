#ifndef EDOS_NET_API_H
#define EDOS_NET_API_H
#include <edos/services.h>
#include <stdint.h>
/* Addresses and port numbers are host-order integers. */
enum {
    EDOS_WSA_SOCKET = NtWSASocketA, EDOS_WSA_CONNECT = NtWSAConnect,
    EDOS_ICMP_SEND_ECHO = NtIcmpSendEcho, EDOS_DNS_QUERY_A = NtDnsQueryA,
    EDOS_WLAN_CONTROL = NtWlanControl,
    EDOS_ICMP_ECHO = NtIcmpEcho, EDOS_DNS_QUERY_AAAA = NtDnsQueryAAAA,
};
enum { WLAN_STATUS = 'S', WLAN_LIST = 'L', WLAN_CONNECT = 'C', WLAN_BUFFER = 2048 };
/* Network-order peer. Send one echo or retrieve one matching reply. */
enum { ICMP_SEND = 1, ICMP_RECEIVE = 2 };
struct edos_echo {
    uint8_t peer[16];
    uint16_t sequence, size;
    uint8_t version, ttl, pattern, type, code;
};
#endif
