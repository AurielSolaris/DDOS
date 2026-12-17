#!/bin/lua
local net = require("edos.net")
local now = net.GetTickCount64
local usage = [[Usage: ping [OPTIONS] HOST
  -4, -6       IPv4 or IPv6 (ping6 defaults to IPv6)
  -c COUNT     Stop after COUNT requests (default continuous)
  -s BYTES     Payload size (default 56, max 1472 IPv4 or 1452 IPv6)
  -i SECONDS   Interval, including fractions (default 1, minimum 0.2)
  -A           Adapt interval to replies (minimum 0.2 seconds)
  -t TTL       TTL or IPv6 hop limit, 1 to 255 (default 64)
  -I SOURCE    eth0, ne2000, lo or a configured source address
  -W SECONDS   Final wait without replies (default 10)
  -w SECONDS   Overall deadline (default unlimited)
  -p HEXBYTE   Repeat one byte throughout the payload
  -n           Numeric addresses (default)
  -q, -v       Summary only or verbose diagnostics
Press Ctrl-C or Esc for statistics.]]

local function fail(message)
    io.stderr:write("ping: ", message, "\n")
    os.exit(1)
end

local flags, options = {}, {}
local host, positional
local index = 1
while index <= #arg do
    local token = arg[index]
    if not positional and (token == "--help" or token == "-h") then
        print(usage)
        return
    elseif not positional and token == "--" then
        positional = true
    elseif not positional and token:sub(1, 1) == "-" and #token > 1 then
        for j = 2, #token do
            local key = token:sub(j, j)
            if key:match("[46nqvA]") then
                flags[key] = true
            elseif key:match("[csitIWwp]") then
                local value = token:sub(j + 1)
                if value == "" then
                    index = index + 1
                    value = arg[index]
                end
                if not value then fail("missing value for -" .. key) end
                options[key] = value
                break
            else
                fail("unknown option -" .. key .. "\n" .. usage)
            end
        end
    elseif host then
        fail("expected one host")
    else
        host = token
    end
    index = index + 1
end

if not host or #host == 0 or #host > 253 or host:find("[%c%s]") then fail(usage) end
if flags.q and flags.v then fail("-q and -v cannot be combined") end
if flags["4"] and flags["6"] then fail("choose either -4 or -6") end

local function integer(key, default, low, high)
    local value = options[key]
    if not value then return default end
    local n = value:match("^%d+$") and tonumber(value)
    if not n or n < low or n > high then
        fail(("-%s must be an integer from %d to %d"):format(key, low, high))
    end
    return n
end

local function duration(key, default)
    local value = options[key]
    if not value then return default end
    local n = value:match("^%d*%.?%d+$") and tonumber(value)
    if not n or n < 0 or n > 2147483 then fail("invalid duration for -" .. key) end
    return math.ceil(n * 1000)
end

local source = options.I
local ipv6 = flags["6"] or (not flags["4"] and
    (arg[0]:match("ping6$") or host:find(":", 1, true) or (source and source:find(":", 1, true))))
local version = ipv6 and 6 or 4
local count = integer("c", 0, 0, 2147483647)
local size = integer("s", 56, 0, ipv6 and 1452 or 1472)
local ttl = integer("t", 64, 1, 255)
local interval = duration("i", 1000)
local deadline = duration("w", 0)
local timeout = duration("W", 10000)
if interval < 200 then fail("-i must be at least 0.2 seconds") end
local hex = (options.p or "00"):gsub("^0[xX]", "")
if not hex:match("^%x%x?$") then fail("-p expects a hexadecimal byte") end
local pattern = tonumber(hex, 16)
local target = host:lower() == "localhost" and (ipv6 and "::1" or "127.0.0.1") or host
local peer, address = net.ResolvePeer(target, version)
if not peer then fail(("cannot resolve %s for IPv%d (error %d)"):format(host, version, address)) end
local loopback = address == "::1" or address:match("^127%.")
local local_ip = ipv6 and "fec0::15" or "10.0.2.15"
local origin = loopback and (ipv6 and "::1" or "127.0.0.1") or local_ip
if source then
    local valid = source == origin or (loopback and source == "lo") or
        (not loopback and (source == "eth0" or source == "ne2000"))
    if not valid then fail("source is unavailable for this destination: " .. source) end
end

local function say(format, ...)
    print(format:format(...))
    io.stdout:flush()
end
say("PING %s (%s): %d data bytes", host, address, size)
if flags.v then
    say("IPv%d from %s, ttl=%d, pattern=0x%02x, interval=%d ms", version, origin, ttl, pattern, interval)
end

local sent, received, duplicates = 0, 0, 0
local minimum, maximum, total = math.huge, 0, 0
local start = now()
local next_send, finish = start, math.huge
local stop = deadline > 0 and start + deadline or math.huge
-- Retain a bounded window of sequence numbers for late and duplicate replies.
local pending = {}
local function handle_reply(seq, hops, bytes, kind, code, from)
    local probe = pending[seq % 1024]
    if not probe or probe.seq ~= seq then return end
    if kind ~= (ipv6 and 129 or 0) then
        if not flags.q then
            local reason = (kind == (ipv6 and 3 or 11)) and "Time exceeded" or
                           (kind == (ipv6 and 1 or 3)) and "Destination unreachable" or "ICMP error"
            say("From %s: seq=%d %s (type=%d code=%d)", from, seq, reason, kind, code)
        end
        return
    end
    if bytes ~= size then
        if flags.v then say("Ignoring seq=%d with %d data bytes", seq, bytes) end
        return
    end
    local tick = now()
    local elapsed = tick - probe.time
    local duplicate = probe.received
    if duplicate then
        duplicates = duplicates + 1
    else
        probe.received = true
        received = received + 1
        if flags.A and next_send < math.huge then
            next_send = math.min(next_send, math.max(tick, probe.time + 200))
        end
    end
    minimum = math.min(minimum, elapsed)
    maximum = math.max(maximum, elapsed)
    total = total + elapsed
    if not flags.q then
        say("%d bytes from %s: seq=%d ttl=%d time=%d ms%s", bytes + 8, from, seq, hops,
            elapsed, duplicate and " (DUP!)" or "")
    end
end

while now() < stop do
    local tick = now()
    if tick >= next_send then
        local seq = sent % 65536
        local ok, err = net.IcmpSend(peer, seq, size, ttl, pattern)
        if not ok then fail("cannot send echo (error " .. err .. ")") end
        pending[seq % 1024] = {seq = seq, time = tick}
        sent = sent + 1
        next_send = tick + interval
        if sent == count then
            next_send = math.huge
            finish = tick + (received == 0 and timeout or math.max(1000, 2 * maximum))
        end
    end
    local seq, hops, bytes, kind, code, from = net.IcmpReceive(peer)
    if seq then
        handle_reply(seq, hops, bytes, kind, code, from)
    elseif hops then
        fail("cannot receive echo (error " .. hops .. ")")
    end
    if count > 0 and received >= count then break end
    tick = now()
    if tick >= finish then break end
    local pause = math.min(next_send, finish, stop) - tick
    if pause > 0 and net.WaitForCancel(math.min(pause, seq and 0 or 5)) then break end
end

say("\n--- %s ping statistics ---", host)
local repeats = duplicates > 0 and ("%d duplicates, "):format(duplicates) or ""
say("%d packets transmitted, %d packets received, %s%d%% packet loss",
    sent, received, repeats, sent > 0 and (sent - received) * 100 // sent or 0)
if received > 0 then
    say("round-trip min/avg/max = %.3f/%.3f/%.3f ms", minimum, total / (received + duplicates), maximum)
end
if received == 0 or (deadline > 0 and received < count) then os.exit(1) end
