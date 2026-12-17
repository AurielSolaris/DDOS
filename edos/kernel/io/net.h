#ifndef EDOS_NET_H
#define EDOS_NET_H
#include "kernel/io/files.h"
int WlanControl(struct process *, unsigned operation, unsigned address);
int WSASocketA(struct process *, unsigned flags);
int WSAConnect(struct file *, uint32_t ip, unsigned port);
int WSASend(struct file *, const uint8_t *, unsigned);
int WSARecv(struct file *, uint8_t *, unsigned);
void NetClose(struct file *);
int IcmpEcho(struct process *, unsigned operation, unsigned address);
int IcmpSendEcho(uint32_t ip);
int DnsQuery(struct process *, unsigned name, unsigned result, bool ipv6);
#endif
