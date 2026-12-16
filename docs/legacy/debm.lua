-- Генерим новые таблицы
local function setnew()
    return {}
end
-- Таблица для экспорта
local M = {}
-- Одна функция в таблице
-- принимает номер ноги и callback для исполнения
M.set = function(pin, short)
-- Устанавливаем ногу на прием
gpio.mode(pin, gpio.INPUT, gpio.PULLUP)
-- Добываем пустую таблицу для этой ноги
local o = setnew ()
-- Нога еще будет нужна для опроса
o.buttonPin = pin
-- Счетчик результато опроса ноги
o.cicle = 0
-- Словили нажатие или нет
o.gotpress = false
-- Склад callback(ов)
o.doshort = short
-- Состояние ноги для отлова
o.catch = 0
-- Функция работы с ногой
o.startpin = function(self)
    -- Установка события - прерывание на обвал ноги в ноль
    -- Очищаем прерывание
    gpio.trig(self.buttonPin)
    -- Устанавливаем заново
    gpio.trig(self.buttonPin, "down",function (level)
        -- Первый ноль - отключаем дальнейшую реакцию на прерывания
        if self.gotpress == false then
            self.gotpress = true
            -- Функция, которая выполнится в результате срабатывания геркона
            local function exitnow(buf)
                -- Таймер опроса остановлен, снят с регистрации и уничтожен
                buf:stop()
                buf:unregister()
                buf = nil
                -- Выполняем callback
                self.doshort()
                -- Устанавливаем в исходное таблицу
                self.cicle, self.gotpress = 0, false
            end
            -- На первое прерывание устанавливаем таймер на 50 мс
            tmr.create():alarm(10, 1, function(buf)
                -- Который читает ногу и считает результаты считывания
                -- в зависимости от состояния o.catch, сначала ловит ноль,
                -- а потом единицу - то есть геркон размкнулся
                if gpio.read(self.buttonPin) == o.catch then
                    self.cicle = self.cicle + 1
                end
                -- Если 5 х 50 = 250 мс
                if self.cicle >=1 then
                    -- если геркон еще разомкнут
                    if o.catch == 0 then
                        -- устанавливаем счетчик в минус 15 чтобы
                        -- сработка произошла через 20х50 = 2500 (2,5 секунды)
                        -- после азмыкания геркона
                        self.cicle = -15
                        -- меняем результат считывания на единицу
                        o.catch = 1
                    -- если геркон замкнулся
                    else
                        -- счетчик в ноль
                        self.cicle = 0
                        -- данные для отлова в ноль
                        o.catch = 0
                        -- выполняем callback
                        exitnow(buf)
                    end
                end
            end)
        end
    end)
end
-- Поехали:
return o:startpin()
end
return M
