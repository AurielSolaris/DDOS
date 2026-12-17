-- Deterministic Lua tests for replies that cannot reliably be induced on a LAN.
local script = assert(loadfile("ddos/programs/ping.lua", "t"))
local function run(arguments, responses)
    local tick, requests, output = 0, {}, {}
    package.loaded["edos.net"] = {
        ResolvePeer = function(host, version)
            assert(host == "10.0.2.2" and version == 4)
            return "peer", host
        end,
        GetTickCount64 = function() return tick end,
        WaitForCancel = function(ms) tick = tick + ms end,
        IcmpSend = function(_, seq, size, ttl, pattern)
            requests[#requests + 1] = {tick, seq, size, ttl, pattern}
            return true
        end,
        IcmpReceive = function()
            if responses[1] and responses[1][1] <= tick then
                local r = table.remove(responses, 1)
                return r[2], 54, r[3] or 56, r[4] or 0, 0, "10.0.2.2"
            end
        end,
    }
    arg = arguments
    arg[0] = "ping"
    arg[#arg + 1] = "10.0.2.2"
    local old_print, old_exit = print, os.exit
    print = function(s) output[#output + 1] = s end
    os.exit = function(code) error(code, 0) end
    local ok, result = pcall(script)
    print, os.exit = old_print, old_exit
    if not ok and type(result) ~= "number" then error(result) end
    return result or 0, table.concat(output, "\n"), requests, tick
end

local rc, log, packets = run({"-c2", "-i0.3", "-pA5", "-t33", "-s7"},
    {{10, 0, 7}, {15, 0, 7}, {325, 1, 7}})
assert(rc == 0 and log:find("1 duplicates") and log:find("DUP!"))
assert(log:find("10.000/16.667/25.000", 1, true))
assert(table.concat(packets[2], ",") == "300,1,7,33,165")

local _, late = run({"-c2", "-A"}, {{1200, 1}, {1210, 0}})
assert(late:find("2 packets received"))
local _, _, adaptive = run({"-c2", "-A"}, {{5, 0}, {210, 1}})
assert(adaptive[2][1] == 200)
local status, loss, _, elapsed = run({"-c1", "-W2"}, {{50, 0, 56, 11}})
assert(status == 1 and elapsed == 2000 and loss:find("100%% packet loss") and loss:find("Time exceeded"))
local partial, summary = run({"-c3", "-w1.5"}, {{10, 0}})
assert(partial == 1 and summary:find("50%% packet loss"))
print("Lua ping timing, duplicates, errors and loss passed")
