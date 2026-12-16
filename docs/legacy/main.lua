
local loaddata = function()
    if file.exists("data.lua") then dofile("data.lua") end
end
local status, err = pcall(loaddata);
if status ~= true then
    print("[Runtime error: "..(err or "#err#").."]")
    if file.exists("data.lua") then file.remove("data.lua") end
end

function pub_avg(t)
    local t_count = #t
    local sum = 0
    while #t > 0 do
        local _t = table.remove(t)
        sum = sum + _t
    end
    return tonumber(string.format("%.3f", sum/t_count))
end

function tick(flat)
    flat.tick_count = flat.tick_count + 1
    if (flat.tick_count >= 320) then   -- 0.1 kwt
        flat.tick_count = 0
        table.insert(topub, {'com/kwt'..flat.flat, '+', 0})
    end

    local _sec, _usec = rtctime.get()
    flat.tick_curr = _sec*1000000+_usec -- current tick time in mks
    flat.kwth = tonumber(string.format("%.3f", 1/(3200*(1/(3600000000/(flat.tick_curr-flat.tick_prev))))))
    print(flat.flat..": diff "..math.floor((flat.tick_curr-flat.tick_prev)/1000)..', kwth '..flat.kwth..', tick '..flat.tick_count..', #t '..#flat.t)
    flat.tick_prev = flat.tick_curr
    table.insert(flat.t,flat.kwth)
    -- если массив уже содержит 50 записей, то публикуем данные немедля и очищаем массив
    if #flat.t >= 50  then
        flat.last_pub_sec = math.floor(flat.tick_curr/1000000) -- время последней публикации (сек)
        local kwth = pub_avg(flat.t)
        print('flat'..flat.flat..': '..kwth)
        table.insert(topub, {'kwth'..flat.flat, kwth})
    end
end

tmr.create():alarm(1000, tmr.ALARM_AUTO,  function() 
    dat.count = dat.count + 1
    if dat.count % 10 == 0 then
        uptime = rtctime.get()
        if( uptime - flat7.last_pub_sec >= 60) then
            flat7.last_pub_sec = uptime -- время последней публикации
            table.insert(topub, {'kwth7', pub_avg(flat7.t)})
        end
        if( uptime - flat8.last_pub_sec >= 60) then
            flat8.last_pub_sec = uptime -- время последней публикации
            table.insert(topub, {'kwth8', pub_avg(flat8.t)})
        end
    end
    if dat.count % 60 == 0 then
        table.insert(topub, {dat.clntid..'/heap', node.heap()})
        table.insert(topub, {dat.clntid..'/uptime', uptime})
    end
    if (topub and #topub ~= 0) then dofile 'mqttpub.lua' end
end)

--deb.set(pinFlat7, function() tick(flat7) end) 
--deb.set(pinFlat8, function() tick(flat8) end) 

gpio.trig(pinFlat7, "up", function() tick(flat7) end)
gpio.trig(pinFlat8, "up", function() tick(flat8) end)

local trig = gpio.trig
local function pin1cb(level)
    if level == 0 then
        table.insert(topub, {'door', "CLOSE"})
    else
        table.insert(topub, {'door', "OPEN"})
    end
    trig(pinHallSensor, level == gpio.HIGH  and "down" or "up")
end
trig(pinHallSensor, "both", pin1cb)
