-- https://habr.com/ru/post/234679/
rtctime.set(0, 0)


_flat = {}
function _flat:new(flat_num)
    local _sec, _usec = rtctime.get()
    local newObj = {flat = flat_num,    -- текст, имя объекта "номер квартиры"
                    last_pub_sec = _sec,-- время последней публикации данных и обнуления массива подсчета (сек)
                    sec = _sec,         -- время сработки текущего тригера (сек)
                    usec = _usec,       -- время сработки текущего тригера (мкс)
                    tick_count = 0,     -- количество сработок тригера в рамках 0.1 квт, максимум 320
                    tick_prev = 0,      -- время сработки предыдущего тригера (сек + мкс)
                    tick_curr = 0,      -- время сработки текущего тригера (сек + мкс)
                    kwt = 0,            -- киловатты
                    kwth = 0}           -- текущая мощность киловатт/ч
    newObj.t = {}
    newObj.timer = tmr.create()
    self.__index = self
    _sec, _usec = nil, nil
    return setmetatable(newObj, self)
end
 
flat7 = _flat:new('flat7')
flat8 = _flat:new('flat8')
_flat = nil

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
    if (flat.tick_count >= 320) then   -- 0.1 kwth
        flat.tick_count = 0
        flat.kwt = flat.kwt + 0.1
        print(flat.flat..' kwt: '..flat.kwt)
    end

    flat.tick_prev = flat.sec*1000000+flat.usec -- previous tick time in mks
    flat.sec, flat.usec = rtctime.get()
    flat.tick_curr = flat.sec*1000000+flat.usec -- current tick time in mks
    flat.kwth = tonumber(string.format("%.3f", 1/(3200*(1/(3600000000/math.floor(flat.tick_curr-flat.tick_prev))))))
    table.insert(flat.t,flat.kwth)
    if #flat.t >= 50 then
        flat.last_pub_sec = flat.sec -- время последней публикации
        print('Current power '..flat.flat..': '..pub_avg(flat.t))
    end
    
--    print(kwth)
end

tmr.create():alarm(1000, tmr.ALARM_AUTO,  function() 
    local _sec = rtctime.get()
--    print('Current flat7: ',#flat7.t, _sec - flat7.last_pub_sec, flat7.kwth)
    if( flat7.sec - flat7.last_pub_sec >= 60) then
        flat7.last_pub_sec = flat7.sec -- время последней публикации
        print('Current power '..flat7.flat..': '..pub_avg(flat7.t))
    end
--    print('Current flat8: ',#flat8.t, _sec - flat8.last_pub_sec, flat8.kwth)
    if( flat8.sec - flat8.last_pub_sec >= 60) then
        flat8.last_pub_sec = flat8.sec -- время последней публикации
        print('Current power '..flat8.flat..': '..pub_avg(flat8.t))
    end
end)

function start7(_delay)
    flat7.timer:stop()
    flat7.timer:register(_delay, tmr.ALARM_AUTO, function() tick(flat7) end)
    flat7.timer:start()
end
function start8(_delay)
    flat8.timer:stop()
    flat8.timer:register(_delay, tmr.ALARM_AUTO, function() tick(flat8) end)
    flat8.timer:start()
end

start7(100)
--start8(1000)

