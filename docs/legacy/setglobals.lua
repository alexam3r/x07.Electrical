
topub = {}
dat = { count = 0 }
dat.clntid = node.chipid()
print('Client: ',dat.clntid)
dat.topic = 'home/hall/electric'
print('Topic: ',dat.topic)
dat.nodetopic = dat.topic..'/'..dat.clntid
dat.brok = '10.0.0.1'
dat.user = 'ioex'
dat.pass = 'q36oGdGCVGMKQCrjTBF5CXDRg'
dat.mqtt_fails = 0


pinHallSensor = 1
pinFlat7 = 7
pinFlat8 = 6

gpio.mode(pinHallSensor, gpio.INT) 
gpio.mode(pinFlat7, gpio.INT, gpio.PULLUP) 
gpio.mode(pinFlat8, gpio.INT, gpio.PULLUP) 
--deb = require("debm")


_flat = {}
function _flat:new(flat_num)
    local newObj = {flat = flat_num,    -- имя объекта "номер квартиры"
                    last_pub_sec = 0,   -- время последней публикации данных и обнуления массива подсчета (сек)
                    tick_count = 0,     -- количество сработок тригера в рамках 0.1 квт, максимум 320
                    tick_prev = 0,      -- время сработки предыдущего тригера (сек + мкс)
                    tick_curr = 0,      -- время сработки текущего тригера (сек + мкс)
                    kwth = 0,           -- текущая мощность киловатт/ч
                    kwth_prev = 0}      -- мощность в предыдущем тике
    newObj.t = {}
    newObj.timer = tmr.create()
    self.__index = self
    _sec, _usec = nil, nil
    return setmetatable(newObj, self)
end
 
flat7 = _flat:new(7)
flat8 = _flat:new(8)
_flat = nil


dofile('mqttset.lua')
dofile('main.lua')
rtctime.set(0, 0)
