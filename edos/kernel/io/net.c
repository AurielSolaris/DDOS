#include "kernel/io/net.h"
#include "bytes.h"
#include "kernel/io/checksum.h"
#include "kernel/memory_ops.h"
#include "kernel/mm/user_memory.h"
#include "native.h"
#include "ne2000.h"
#include <edos/net.h>

/* QEMU user networking. One polled interface, one blocking TCP connection. */
enum { LOCAL = 0x0a00020f, ROUTER = 0x0a000202, ICMP = 1, TCP = 6, UDP = 17, TIMEOUT = 2500 };
static const uint8_t mac[] = {0x52, 0x54, 0, 0x12, 0x34, 0x56};
static uint8_t gateway[6], tx[FRAME_SIZE] __attribute__((aligned(2))),
    rx[FRAME_SIZE] __attribute__((aligned(2)));
static uint16_t serial;
static bool ready;
static unsigned word(const uint8_t *p) { return p[0] * 256u + p[1]; }
static uint32_t value(const uint8_t *p) { return word(p) << 16 | word(p + 2); }
static void put(uint8_t *p, unsigned x)
{
    p[0] = x >> 8;
    p[1] = x;
}

static void store(uint8_t *p, unsigned x)
{
    put(p, x >> 16);
    put(p + 2, x);
}

static unsigned checksum(uint8_t *p, unsigned n) { return in_cksum((uint16_t *)p, n); }
static unsigned receive(void)
{
    unsigned n = NeReceive(rx);
    if (n < 42 || word(rx + 12) != 0x806 || value(rx + 14) != 0x10800 || word(rx + 18) != 0x604 ||
        value(rx + 38) != LOCAL)
        return n;
    if (word(rx + 20) == 1) {
        uint8_t reply[42];
        copy(reply, rx, 42);
        copy(reply, rx + 22, 6);
        copy(reply + 6, mac, 6);
        put(reply + 20, 2);
        copy(reply + 32, rx + 22, 10);
        copy(reply + 22, mac, 6);
        store(reply + 28, LOCAL);
        NeTransmit(reply, 42);
    }
    return n;
}

static bool initialize(void)
{
    if (ready)
        return true;
    if (!NeInitialize())
        return false;
    zero(tx, 42);
    for (int i = 0; i < 6; i++)
        tx[i] = 255;
    copy(tx + 6, mac, 6);
    put(tx + 12, 0x806);
    store(tx + 14, 0x10800);
    put(tx + 18, 0x604);
    put(tx + 20, 1);
    copy(tx + 22, mac, 6);
    store(tx + 28, LOCAL);
    store(tx + 38, ROUTER);
    NeTransmit(tx, 42);
    unsigned start = native_millis();
    while (native_millis() - start < 500) {
        if (receive() >= 42 && word(rx + 12) == 0x806 && word(rx + 20) == 2 &&
            value(rx + 28) == ROUTER && value(rx + 38) == LOCAL) {
            copy(gateway, rx + 22, 6);
            ready = true;
            return true;
        }
    }
    return false;
}
/* Temporarily use the last 12 IP header bytes for the pseudo-header. */
static unsigned transport(uint8_t *frame, unsigned length)
{
    frame[22] = 0;
    put(frame + 24, length);
    return checksum(frame + 22, length + 12);
}

static void send_ip(unsigned peer, unsigned protocol, unsigned length, unsigned ttl)
{
    copy(tx, gateway, 6);
    copy(tx + 6, mac, 6);
    put(tx + 12, 0x800);
    zero(tx + 14, 20);
    tx[14] = 0x45;
    put(tx + 16, length + 20);
    put(tx + 18, ++serial);
    tx[23] = protocol;
    store(tx + 26, LOCAL);
    store(tx + 30, peer);
    if (protocol != ICMP) {
        unsigned sum = transport(tx, length);
        write16(tx + 34 + (protocol == TCP ? 16 : 6), sum ? sum : 0xffff);
    }
    tx[22] = ttl;
    put(tx + 24, 0);
    write16(tx + 24, checksum(tx + 14, 20));
    NeTransmit(tx, length + 34);
}

static unsigned packet(unsigned peer, unsigned protocol)
{
    unsigned n = receive();
    if (n < 42 || word(rx + 12) != 0x800 || rx[14] != 0x45 || rx[23] != protocol ||
        (peer && value(rx + 26) != peer) || value(rx + 30) != LOCAL || (word(rx + 20) & 0x3fff) ||
        checksum(rx + 14, 20))
        return 0;
    unsigned len = word(rx + 16) - 20;
    if (len < 8 || len > n - 34)
        return 0;
    if (protocol == ICMP ? checksum(rx + 34, len)
                         : ((protocol == TCP || word(rx + 40)) && transport(rx, len)))
        return 0;
    return len;
}

/* QEMU user networking's IPv6 prefix and default router. The interface
   uses a static address, like the existing IPv4 configuration. */
static const uint8_t local6[16] = {0xfe, 0xc0, [15] = 0x15};
static const uint8_t router6[16] = {0xfe, 0xc0, [15] = 2};
static const uint8_t loop6[16] = {[15] = 1};
static uint8_t gateway6[6];
static bool ready6;

static bool equal_bytes(const uint8_t *a, const uint8_t *b, unsigned n)
{
    while (n--)
        if (*a++ != *b++)
            return false;
    return true;
}

/* The first eight IPv6 header bytes have the same size as the length and
   next-header fields of the pseudo-header. Checksum addition commutes. */
static unsigned checksum6(uint8_t *frame, unsigned length)
{
    uint8_t saved[8];
    copy(saved, frame + 14, 8);
    store(frame + 14, length);
    store(frame + 18, 58);
    unsigned sum = checksum(frame + 14, length + 40);
    copy(frame + 14, saved, 8);
    return sum;
}

static void send6(const uint8_t *dest, const uint8_t *ether, unsigned length, unsigned hops)
{
    copy(tx, ether, 6);
    copy(tx + 6, mac, 6);
    put(tx + 12, 0x86dd);
    store(tx + 14, 0x60000000);
    put(tx + 18, length);
    tx[20] = 58;
    tx[21] = hops;
    copy(tx + 22, local6, 16);
    copy(tx + 38, dest, 16);
    write16(tx + 56, checksum6(tx, length));
    NeTransmit(tx, 54 + length);
}

static void neighbor(unsigned type, const uint8_t *target, const uint8_t *dest,
                     const uint8_t *ether)
{
    zero(tx + 54, 32);
    tx[54] = type;
    tx[58] = type == 136 ? 0x60 : 0;
    copy(tx + 62, target, 16);
    tx[78] = type == 136 ? 2 : 1;
    tx[79] = 1;
    copy(tx + 80, mac, 6);
    send6(dest, ether, 32, 255);
}

static unsigned packet6(void)
{
    unsigned n = receive();
    if (n < 62 || word(rx + 12) != 0x86dd || rx[14] >> 4 != 6 || rx[20] != 58)
        return 0;
    unsigned length = word(rx + 18);
    if (length < 8 || length > n - 54 || checksum6(rx, length))
        return 0;
    if (rx[54] == 135 && !rx[55] && rx[21] == 255 && length >= 24 &&
        equal_bytes(rx + 62, local6, 16)) {
        neighbor(136, local6, rx + 22, rx + 6);
        return 0;
    }
    return equal_bytes(rx + 38, local6, 16) ? length : 0;
}

static bool initialize6(void)
{
    if (ready6)
        return true;
    static const uint8_t group[16] = {0xff, 2, [11] = 1, 0xff, 0, 0, 2};
    static const uint8_t ether[6] = {0x33, 0x33, 0xff, 0, 0, 2};
    neighbor(135, router6, group, ether);
    unsigned start = native_millis();
    while (native_millis() - start < 500) {
        if (packet6() >= 24 && word(rx + 54) == 0x8800 && rx[21] == 255 &&
            equal_bytes(rx + 62, router6, 16)) {
            copy(gateway6, rx + 6, 6);
            ready6 = true;
            return true;
        }
    }
    return false;
}

static void echo_request(uint8_t *body, const struct edos_echo *e, unsigned id)
{
    zero(body, 8);
    body[0] = e->version == 6 ? 128 : 8;
    put(body + 4, id);
    put(body + 6, e->sequence);
    for (unsigned i = 0; i < e->size; ++i)
        body[8 + i] = e->pattern;
}

/* Loopback echoes stay on the guest and never touch the host network. */
static struct edos_echo loop_reply;
static unsigned loop_owner;

static int transmit_echo(struct edos_echo *e, unsigned id)
{
    bool v6 = e->version == 6;
    if (!e->ttl || e->size > (v6 ? 1452 : 1472))
        return -EINVAL;
    if ((v6 && equal_bytes(e->peer, loop6, 16)) || (!v6 && e->peer[0] == 127) ||
        (v6 && equal_bytes(e->peer, local6, 16)) || (!v6 && value(e->peer) == LOCAL)) {
        copy((uint8_t *)&loop_reply, (uint8_t *)e, sizeof(*e));
        loop_reply.ttl = 64;
        loop_reply.type = v6 ? 129 : 0;
        loop_reply.code = 0;
        loop_owner = id;
        return 0;
    }
    if (!initialize() || (v6 && !initialize6()))
        return -ENODEV;
    unsigned length = 8 + e->size;
    if (v6) {
        echo_request(tx + 54, e, id);
        send6(e->peer, gateway6, length, e->ttl);
    } else {
        echo_request(tx + 34, e, id);
        write16(tx + 36, checksum(tx + 34, length));
        send_ip(value(e->peer), ICMP, length, e->ttl);
    }
    return 0;
}

static int receive_echo(struct edos_echo *e, unsigned id)
{
    bool v6 = e->version == 6;
    if (loop_owner == id && loop_reply.version == e->version &&
        equal_bytes(e->peer, loop_reply.peer, v6 ? 16 : 4)) {
        copy((uint8_t *)e, (uint8_t *)&loop_reply, sizeof(*e));
        loop_owner = 0;
        return 1;
    }
    if (!ready)
        return 0;
    unsigned length = v6 ? packet6() : packet(0, ICMP);
    if (!length)
        return 0;
    uint8_t *body = rx + (v6 ? 54 : 34);
    const uint8_t *src = rx + (v6 ? 22 : 26);
    uint8_t *echo = body;
    if (body[0] == (v6 ? 129 : 0)) {
        if (body[1] || !equal_bytes(src, e->peer, v6 ? 16 : 4))
            return 0;
    } else {
        /* Match an ICMP error to the quoted original IP and echo headers. */
        uint8_t *ip = body + 8;
        if (v6) {
            if (body[0] < 1 || body[0] > 4 || length < 56 || ip[0] >> 4 != 6 ||
                ip[6] != 58 || !equal_bytes(ip + 24, e->peer, 16))
                return 0;
            echo = ip + 40;
        } else {
            if ((body[0] != 3 && body[0] != 11 && body[0] != 12) || length < 36 ||
                ip[0] != 0x45 || ip[9] != ICMP || value(ip + 16) != value(e->peer))
                return 0;
            echo = ip + 20;
        }
        if (echo[0] != (v6 ? 128 : 8))
            return 0;
    }
    if (word(echo + 4) != id)
        return 0;
    e->type = body[0];
    e->code = body[1];
    e->sequence = word(echo + 6);
    e->ttl = rx[v6 ? 21 : 22];
    e->size = length - 8;
    copy(e->peer, src, v6 ? 16 : 4);
    return 1;
}

int IcmpEcho(struct process *p, unsigned operation, unsigned address)
{
    struct edos_echo e;
    uint8_t *data = task_user_span(p, address, sizeof(e), true);
    if (!data)
        return -EFAULT;
    copy((uint8_t *)&e, data, sizeof(e));
    if (e.version != 4 && e.version != 6)
        return -EINVAL;
    unsigned id = (p->pid & 0x7fff) | 0x8000;
    if (operation == ICMP_SEND)
        return transmit_echo(&e, id);
    if (operation != ICMP_RECEIVE)
        return -EINVAL;
    int rc = receive_echo(&e, id);
    if (rc > 0)
        copy(data, (uint8_t *)&e, sizeof(e));
    return rc;
}

int IcmpSendEcho(uint32_t ip)
{
    if (!initialize())
        return -ENODEV;
    uint8_t *p = tx + 34;
    zero(p, 32);
    p[0] = 8;
    put(p + 4, 0x4544);
    put(p + 6, ++serial);
    write16(p + 2, checksum(p, 32));
    send_ip(ip, ICMP, 32, 64);
    unsigned start = native_millis();
    while (native_millis() - start < TIMEOUT) {
        if (packet(ip, ICMP) == 32 && !word(rx + 34) && value(rx + 38) == value(p + 4))
            return native_millis() - start;
    }
    return -ETIMEDOUT;
}

static int lookup(unsigned server, const char *name, uint8_t *out, unsigned *ttl, bool ipv6)
{
    uint8_t *udp = tx + 34, *q = udp + 8;
    zero(udp, 20);
    unsigned port = 49152 + (++serial & 16383);
    put(udp, port);
    put(udp + 2, 53);
    put(q, serial);
    put(q + 2, 256);
    put(q + 4, 1);
    unsigned pos = 12;
    while (*name) {
        unsigned label = pos++;
        while (*name && *name != '.')
            q[pos++] = *name++;
        if (pos - label < 2 || pos - label > 64 || pos > 266)
            return -EINVAL;
        q[label] = pos - label - 1;
        if (*name)
            name++;
    }
    q[pos++] = 0;
    unsigned question = ipv6 ? 0x1c0001 : 0x10001;
    store(q + pos, question);
    pos += 4;
    put(udp + 4, pos + 8);
    send_ip(server, UDP, pos + 8, 64);
    unsigned start = native_millis();
    while (native_millis() - start < TIMEOUT) {
        unsigned n = packet(server, UDP);
        uint8_t *a = rx + 42;
        if (n < pos + 8 || word(rx + 34) != 53 || word(rx + 36) != port || word(rx + 38) != n ||
            word(a) != word(q) || (word(a + 2) & 0xfa00) != 0x8000 || word(a + 4) != 1)
            continue;
        n -= 8;
        unsigned i = 12;
        while (i < pos && a[i] == q[i])
            i++;
        if (i != pos)
            continue;
        if (a[3] & 15)
            return -ENOENT;
        *ttl = 300;
        for (unsigned count = word(a + 6); count; count--) {
            while (i < n && a[i] && a[i] <= 63)
                i += 1 + a[i];
            if (i >= n || (a[i] && a[i] < 192))
                return -EINVAL;
            i += a[i] ? 2 : 1;
            if (i + 10 > n)
                return -EINVAL;
            unsigned size = word(a + i + 8);
            if (i + 10 + size > n)
                return -EINVAL;
            unsigned lifetime = value(a + i + 4);
            if (lifetime < *ttl)
                *ttl = lifetime;
            if (value(a + i) == question && size == (ipv6 ? 16u : 4u)) {
                if (ipv6)
                    copy(out, a + i + 10, 16);
                else
                    write32(out, value(a + i + 10));
                return 0;
            }
            i += 10 + size;
        }
        return -ENOENT;
    }
    return -ETIMEDOUT;
}

int DnsQuery(struct process *p, unsigned address, unsigned result, bool ipv6)
{
    char name[256];
    uint8_t *out = task_user_span(p, result, ipv6 ? 16 : 4, true);
    if (!out)
        return -EFAULT;
    int rc = copy_path(p, address, name);
    if (rc)
        return rc;
    static struct {
        char name[256];
        uint8_t ip[16];
        bool ipv6;
        unsigned expires;
    } cache[8];
    static unsigned next;
    unsigned length = 0;
    for (; name[length]; length++)
        if (name[length] >= 'A' && name[length] <= 'Z')
            name[length] += 'a' - 'A';
    unsigned now = native_epoch() + native_millis() / 1000;
    for (unsigned i = 0; i < 8; i++) {
        if (cache[i].ipv6 == ipv6 && cache[i].expires > now &&
            cache[i].expires - now <= 300 && same(cache[i].name, name)) {
            copy(out, cache[i].ip, ipv6 ? 16 : 4);
            return 0;
        }
    }
    if (!initialize())
        return -ENODEV;
    unsigned ttl;
    rc = lookup(0x01010101, name, out, &ttl, ipv6);
    if (rc == -ETIMEDOUT)
        rc = lookup(0x01010001, name, out, &ttl, ipv6);
    if (!rc && ttl && native_epoch()) {
        unsigned i = next++ % 8;
        copy((uint8_t *)cache[i].name, (const uint8_t *)name, length + 1);
        copy(cache[i].ip, out, ipv6 ? 16 : 4);
        cache[i].ipv6 = ipv6;
        cache[i].expires = now + ttl;
    }
    return rc;
}

enum { FIN = 1, SYN = 2, RST = 4, PSH = 8, ACK = 16 };
static struct file *owner;
static unsigned host, remote, local, seq, ack, offset, available;
static uint8_t pending[1460];
static bool eof;
static void segment(unsigned flags, const uint8_t *data, unsigned length)
{
    uint8_t *s = tx + 34;
    zero(s, 20);
    put(s, local);
    put(s + 2, remote);
    store(s + 4, seq);
    store(s + 8, ack);
    s[12] = 0x50;
    s[13] = flags;
    put(s + 14, sizeof(pending) - available);
    if (length)
        copy(s + 20, data, length);
    send_ip(host, TCP, 20 + length, 64);
}

static int wait_segment(bool opening, bool reading)
{
    unsigned start = native_millis();
    while (native_millis() - start < TIMEOUT) {
        unsigned n = packet(host, TCP);
        uint8_t *s = rx + 34;
        if (n < 20 || word(s) != remote || word(s + 2) != local)
            continue;
        unsigned header = (s[12] >> 4) * 4, flags = s[13];
        if (header < 20 || header > n || !(flags & ACK) || value(s + 8) != seq)
            continue;
        if (flags & RST)
            return -ECONNRESET;
        if (opening) {
            if (!(flags & SYN))
                continue;
            ack = value(s + 4) + 1;
            segment(ACK, 0, 0);
            return 0;
        }
        if (value(s + 4) != ack || (flags & SYN)) {
            segment(ACK, 0, 0);
            continue;
        }
        unsigned len = n - header;
        if (len || flags & FIN) {
            if (len <= sizeof(pending) - available) {
                if (offset && available)
                    copy(pending, pending + offset, available);
                offset = 0;
                copy(pending + available, s + header, len);
                available += len;
                eof = flags & FIN;
                ack += len + eof;
            }
            segment(ACK, 0, 0);
        }
        if (!reading || available || eof)
            return 0;
    }
    return -ETIMEDOUT;
}

int WSASocketA(struct process *p, unsigned flags)
{
    unsigned number = available_fd(p, 0), slot = available_file();
    if (number == FD_COUNT || slot == FILE_COUNT)
        return -EMFILE;
    *file_at(slot) = (struct file){0, 0, 2, VFS_TCP, 1};
    p->files[number] = slot + 1;
    if (flags & O_CLOEXEC)
        p->cloexec |= 1u << number;
    return number;
}

int WSAConnect(struct file *file, unsigned ip, unsigned port)
{
    if (!file || file->volume != VFS_TCP || !port || port > 65535)
        return -EINVAL;
    if (owner && owner->refs)
        return -EBUSY;
    if (!initialize())
        return -ENODEV;
    host = ip;
    remote = port;
    local = 49152 + (++serial & 16383);
    seq = native_millis() * 65537u + serial;
    ack = available = offset = 0;
    eof = false;
    segment(SYN, 0, 0);
    seq++;
    int rc = wait_segment(true, false);
    if (!rc)
        owner = file;
    return rc;
}

int WSASend(struct file *file, const uint8_t *data, unsigned size)
{
    if (owner != file || eof)
        return -ENOTCONN;
    if (!size)
        return 0;
    if (size > 536)
        size = 536;
    segment(ACK | PSH, data, size);
    seq += size;
    int rc = wait_segment(false, false);
    if (rc)
        owner = 0;
    return rc ? rc : (int)size;
}

int WSARecv(struct file *file, uint8_t *data, unsigned size)
{
    if (owner != file)
        return -ENOTCONN;
    if (!available && !eof) {
        int rc = wait_segment(false, true);
        if (rc) {
            owner = 0;
            return rc;
        }
    }
    if (size > available)
        size = available;
    copy(data, pending + offset, size);
    offset += size;
    available -= size;
    if (size)
        segment(ACK, 0, 0);
    return size;
}

void NetClose(struct file *file)
{
    if (owner == file) {
        segment(ACK | FIN, 0, 0);
        owner = 0;
    }
}
