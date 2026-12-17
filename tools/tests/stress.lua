-- Run inside DDOS. All echo requests stay on QEMU's local gateway.
local net = require("edos.net")
assert(not pcall(net.IcmpSendEcho, -1))
assert(not pcall(net.IcmpSendEcho, 0x100000000))
assert(not pcall(net.DnsQueryA, "bad\0name"))
assert(not pcall(net.DnsQueryA, ("x"):rep(254)))

local function fib(n)
    if n < 2 then return n end
    return fib(n - 1) + fib(n - 2)
end
assert(fib(28) == 317811)
print("Lua recursion OK")

local function churn(round)
    local records = {}
    for i = 1, 1000 do
        records[i] = {key = ("item-%d-%d"):format(round, i), value = 1001 - i}
    end
    table.sort(records, function(a, b) return a.value < b.value end)
    for i, record in ipairs(records) do
        assert(record.value == i and record.key == ("item-%d-%d"):format(round, 1001 - i))
    end
end

collectgarbage("collect")
local baseline = collectgarbage("count")
for round = 1, 100 do
    churn(round)
    if round % 10 == 0 then collectgarbage("collect") end
end
collectgarbage("collect")
local growth = collectgarbage("count") - baseline
print(("Lua 100000 records OK, retained delta %.1f KiB"):format(growth))
assert(growth < 128, "unexpected heap growth")

local worker = coroutine.wrap(function()
    for i = 1, 1000 do
        local ms, err = net.IcmpSendEcho(0x0a000202)
        assert(ms and ms >= 0, "gateway echo failed at " .. i .. " error " .. tostring(err))
        coroutine.yield(i)
    end
end)
for i = 1, 1000 do assert(worker() == i) end
print("Lua 1000 gateway echoes OK")
print("LUA STRESS PASS")
