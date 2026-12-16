# Спецификация прошивки x07.Electrical (Wemos D1 mini / ESP8266)

> **Дата:** 2026-12-16  
> **Устройство:** контроллер учёта электроэнергии двух квартир (`flat7`, `flat8`) и датчика открытия двери электрощита (`door`)  
> **Платформа:** Wemos D1 mini (`ESP8266`, PlatformIO `board = d1_mini`, Arduino C++14)  
> **Архитектурная база:** [handoff-lua-to-cpp-firmware-template-2026-12-16.md](../../handoff-lua-to-cpp-firmware-template-2026-12-16.md)

---

## 1. Цель и мотивация

Переписать устаревшую NodeMCU Lua-прошивку (`docs/legacy/`) на современный, тестируемый C++ под PlatformIO с `ArduinoOTA`, единым чистым MQTT-протоколом и надёжным подсчётом импульсов для дальнейшей интеграции одновременно в **Home Assistant** (Energy Dashboard + графики мощности) и **Zabbix** (через Node-RED / MySQL / `sys/status`).

Старая Lua-прошивка отправляла событийные `+` каждые 320 импульсов (`0.1 кВт·ч`), теряла импульсы при обрывах Wi-Fi/MQTT, выдавала `NaN`/пустую строку при нулевой нагрузке за 60 с, искажала мощность на первом импульсе после старта и не имела антидребезга на датчике Холла.

---

## 2. Цели, не-цели и анти-цели

### Цели
- **Безошибочный подсчёт импульсов без потерь** по двум счётчикам **Нева 103 1SO** (`3200 imp/kW·h`) через аппаратные прерывания (`IRAM_ATTR`) с защитой от помех.
- **Монотонные 64-битные счётчики** (`ticks`, `energy` в кВт·ч) + **точная средняя мощность `ΔE / Δt`** в целых ваттах (`power`), корректно отрабатывающая нулевую нагрузку (`0 Вт`) и старт устройства.
- **Сохранность показаний при ребутах и OTA без износа flash** (LittleFS + атомарная запись + CRC32) и возможность синхронизации показаний с механическим циферблатом счётчика по MQTT (`flat7/energy/set`, `flat8/energy/set`).
- **Надёжный датчик открытия двери** (датчик Холла с программным антидребезгом и публикацией исходного состояния при подключении к MQTT).
- **Чистая архитектура:** платформонезависимое ядро `lib/electrical_core/` (C++14, без `<Arduino.h>`, 100% покрытие unit-тестами `pio test -e native -v`) + тонкий ESP8266-слой `src/` с `0` предупреждений при `-Wall -Wextra`.
- **Поддержка живой документации** (`AGENTS.md`, `README.md`) и графа проекта (`graphify`).

### Не-цели
- Изменение файлов в `docs/legacy/`, `Altium/`, `box.STL`, `box.SLDPRT`, `Electric.crv3d`, `kwt.xlsx` (строго read-only).
- Обратная совместимость со старыми подтопиками Lua (`com/kwt7`, `kwth7`, `<chipid>/...`) — сохраняется только базовый топик `home/hall/electric`.
- Home Assistant MQTT Discovery (сущности настраиваются вручную на сервере отдельно).
- Настройка сервера (Home Assistant / Node-RED / MySQL / Zabbix / роутер) в рамках этой задачи.

### Анти-цели (недопустимо)
- Запись во flash на каждом импульсе счётчика (быстрый износ flash).
- Использование `delay()` или динамических `String` в `loop()`.
- Использование `%llu` / `PRIu64` в `snprintf` на ESP8266 (`newlib-nano`).
- Разбор MQTT payload через `strcmp` без учёта `length`.
- Перевод входных пинов `GPIO13`, `GPIO12`, `GPIO5` в режим `OUTPUT` (на плате присутствуют подтяжки/уровни `+5V`).
- Перенос паролей из `docs/legacy/` или коммит `include/Secrets.h` / `.pio/`.

---

## 3. Рассмотренные подходы и принятое решение

| Подход | Суть | Компромиссы | Статус |
|---|---|---|---|
| **1. Монотонные счётчики + `ΔE/Δt` мощность + LittleFS (CRC32)** | 64-битный монотонный счётчик `totalTicks` в RAM, атомарное сохранение в LittleFS раз в 15 мин (только при изменении) + мгновенно при OTA/restart/калибровке; публикация `ticks`, `energy` (кВт·ч), `power` (Вт) + `sys/status` JSON. | Небольшой дополнительный модуль сериализации с CRC32 и обёртка LittleFS. Нулевые потери при обрывах Wi-Fi/MQTT и OTA, совпадение с циферблатом, нативная совместимость с HA `total_increasing` и Zabbix `Simple change`. | **Выбран пользователем** |
| **2. Монотонные счётчики только в RAM** | Те же `ticks`/`energy`/`power`, но без сохранения во flash; сброс в `0` при каждом рестарте/OTA. | Проще код, но теряются тики между публикацией и ребутом, нет синхронизации с циферблатом, сложнее обработка сбросов в Zabbix. | Отклонён |
| **3. Событийные дельты за минуту** | Раз в 60 с отправляется число тиков за минуту и обнуляется. | Теряет данные при любом обрыве Wi-Fi/MQTT, плохо сочетается с HA Energy Dashboard. | Отклонён |

---

## 4. Аппаратная часть и распиновка

Проверено по схеме [Altium/Sheet1.SchDoc](../../../Altium/Sheet1.SchDoc), плате [Altium/PCB1.PcbDoc](../../../Altium/PCB1.PcbDoc) и рабочей Lua-прошивке ([docs/legacy/setglobals.lua](../../legacy/setglobals.lua), [docs/legacy/main.lua](../../legacy/main.lua)).

- **Плата:** Wemos D1 mini (ESP8266), питание 5В через USB.
- **Входная обвязка счётчиков на PCB:** оба импульсных канала имеют внешние подтяжки `10 kΩ` (`R1`, `R2`) к `+5V`, RC-фильтры (`R4`/`R5 = 1 kΩ`, `C3`/`C4 = 0.1 µF`) и сдвоенный инвертор с триггером Шмитта **`SN74LVC2G14DBVR` (`D2`)**. Замыкание оптрона счётчика на `GND` формирует **передний фронт (`RISING`)** на пине ESP8266.
- **Привязка каналов (истина — рабочая Lua-прошивка):**

| Логический канал | Пин D1 mini | ESP8266 GPIO | Режим пина | Фронт / полярность | Примечание по Altium PCB |
|---|---|---|---|---|---|
| `flat7` (счётчик кв. 7) | **`D7`** | **`GPIO13`** | `INPUT` | `RISING` (прерывание `IRAM_ATTR`) | На PCB разъём подписан `Flat8`, цепь `Red7` → `D2 (1A/1Y)` → `D7`. Привязка сохранена как в рабочей Lua (`pinFlat7 = 7`). |
| `flat8` (счётчик кв. 8) | **`D6`** | **`GPIO12`** | `INPUT` | `RISING` (прерывание `IRAM_ATTR`) | На PCB разъём подписан `Flat7`, цепь `Red8` → `D2 (2A/2Y)` → `D6`. Привязка сохранена как в рабочей Lua (`pinFlat8 = 6`). |
| `door` (датчик Холла) | **`D1`** | **`GPIO5`** | `INPUT` | `LOW` = `"CLOSE"`, `HIGH` = `"OPEN"` | На PCB разъём `Hall` (PLS-3) с внешней подтяжкой `R3 = 10 kΩ` к `+5V`. Без RC-фильтра → программный антидребезг `50 мс`. |
| `status_led` (встроенный LED) | **`D4`** | **`GPIO2`** (`LED_BUILTIN`) | `OUTPUT` | Active-LOW (`LOW` = ON, `HIGH` = OFF) | На PCB не разведён (`NO_NET`). В `setup()` сразу `HIGH` (OFF). Короткая вспышка `30 мс` при импульсе счётчика; редкое мигание (`100 мс` ON / `900 мс` OFF) при отсутствии Wi-Fi/MQTT; погашен в норме. |

> **Ограничение безопасности железа:** на плате `D2` и `R1..R3` запитаны от `+5V`. Все три входных пина (`GPIO13`, `GPIO12`, `GPIO5`) должны оставаться строго в режиме `INPUT` (без `INPUT_PULLUP` и никогда не переводиться в `OUTPUT`). Встроенный светодиод `GPIO2` (boot-strapping HIGH) безопасно используется только после старта в `OUTPUT` с исходным `HIGH`.

---

## 5. Математика подсчёта энергии и мощности

Параметры счётчика **Нева 103 1SO** (подтверждено по фото и `kwt.xlsx`):
- `IMPULSES_PER_KWH = 3200` imp/kW·h.
- Энергия 1 импульса: `1 / 3200 кВт·ч = 0.3125 Вт·ч = 1125 Дж`.

### 5.1. Захват импульсов и защита от помех
- В `IRAM_ATTR` ISR на `RISING` для `GPIO13` и `GPIO12`:
  - Проверяется защитное окно от наводок **`PULSE_MIN_INTERVAL_US = 20000` (20 мс)** по `micros()` (для `micros()`-wrap: если канал не видел импульсов > 1 с, флаг `armed` сбрасывается из `loop()`, поэтому переполнение `micros()` раз в 71.6 мин никогда не отбросит реальный импульс).
  - При паспортном максимуме счётчика `60 А × 230 В = 13.8 кВт` интервал между импульсами составляет `~81.5 мс`, а `20 мс` соответствует `56.25 кВт`, так что реальные импульсы не отбрасываются.
  - ISR атомарно инкрементирует `volatile uint32_t pendingPulses` и запоминает `volatile uint32_t lastPulseMs` (или `loop()` забирает `pendingPulses` под `noInterrupts()/interrupts()` каждый проход цикла — при неблокирующем `loop()` задержка `< 1 мс`).

### 5.2. Подсчёт энергии (без дрейфа float)
- Хранится точный 64-битный счётчик импульсов `uint64_t totalTicks_`.
- Энергия в тысячных долях кВт·ч (`milliKwh` = `Вт·ч`, округление к ближайшему `0.001 кВт·ч`):
  ```cpp
  uint64_t milliKwh = (totalTicks * 1000ULL + 1600ULL) / 3200ULL;
  ```
- Форматирование `energy` в строку: `"<milliKwh / 1000>.<03u(milliKwh % 1000)>"` через `formatUint64()` (пример: `33737.900`).
- При установке показаний с циферблата командой `energy/set` (`milliKwh` → `totalTicks`):
  ```cpp
  uint64_t ticks = (milliKwh * 3200ULL + 500ULL) / 1000ULL;
  ```
  (Обратное преобразование даёт точное совпадение до `0.001 кВт·ч`.)

### 5.3. Подсчёт средней мощности (`powerW`, целые ватты)
Используется 64-битное монотонное время `uint64_t nowMs` из `UptimeCounter::totalMs()` (устойчиво к rollover `millis()` и `micros()`):
- Первый импульс после старта (или после `energy/set`) фиксирует опорную метку `windowStartTickMs_ = nowMs`, `lastTickMs_ = nowMs`, `hasAnchor_ = true`, `windowTicks_ = 0` — **мощность по нему не вычисляется** (исключается ложный выброс от времени загрузки).
- Каждый последующий пакет импульсов (`count > 0`) увеличивает `totalTicks_ += count`, `windowTicks_ += count`, `lastTickMs_ = nowMs`.
- Пересчёт и публикация канала происходят по гибридному правилу с **плавным затуханием верхней оценки мощности**:
  1. **Есть новые импульсы (`windowTicks_ > 0`) и прошло `>= 10 с` (`MIN_CHANNEL_PUBLISH_MS = 10000`) с прошлой публикации канала:**
     - `dtMs = lastTickMs_ - windowStartTickMs_` (гарантированно `> 0`, при `dtMs == 0` шаг пропускается до следующего тика).
     - `powerW = static_cast<uint32_t>((windowTicks_ * 1125000ULL + dtMs / 2ULL) / dtMs)`.
     - Опорная точка сдвигается: `windowStartTickMs_ = lastTickMs_`, `windowTicks_ = 0`, `lastPublishMs_ = nowMs`.
     - Флаг `publishReady = true`.
  2. **Нет новых импульсов (`windowTicks_ == 0`) и прошло `>= 10 с` с прошлой публикации канала:**
     - Если `hasAnchor_` и прошло `elapsedSinceLastTick = nowMs - lastTickMs_`:
       - При `elapsedSinceLastTick >= 120000` (`ZERO_POWER_TIMEOUT_MS = 120 с`, что соответствует `< 9.4 Вт`): `powerW` сбрасывается в `0` (если был `> 0`, выставляется `publishReady = true` и обновляется `lastPublishMs_ = nowMs`).
       - Иначе вычисляется физический верхний предел мощности `upperBoundW = static_cast<uint32_t>(1125000ULL / elapsedSinceLastTick)`. Если `powerW > upperBoundW`, то `powerW = upperBoundW`, выставляется `publishReady = true` и обновляется `lastPublishMs_ = nowMs` (при выключении нагрузки `2000 Вт` график уже через `10 с` опускается до `~112 Вт`, через `20 с` до `~56 Вт` и т.д., не «зависая» на минутной полке; при этом слабая ночная нагрузка `10–18 Вт` не обнуляется каждую минуту).
     - Если прошло `>= 60 с` (`MAX_CHANNEL_PUBLISH_MS = 60000`) с прошлой публикации канала — выставляется `publishReady = true` для планового обновления (`lastPublishMs_ = nowMs`), при этом `powerW` уже отражает актуальную верхнюю оценку (или `0` после `120 с`).
- При выполнении `setEnergyMilliKwh()`:
  - Обновляется `totalTicks_`, окно мощности сбрасывается (`hasAnchor_ = false`, `windowTicks_ = 0`, `powerW_ = 0`), выставляется флаг немедленной публикации канала и немедленного сохранения в LittleFS.

---

## 6. Сохранение состояния (LittleFS + CRC32)

### 6.1. Бинарный формат (`MeterStorageCodec`, 32 байта, little-endian)
| Смещение | Размер | Поле | Описание |
|---|---|---|---|
| `0` | 4 | `magic` | `0x454C4331` (`"ELC1"`) |
| `4` | 2 | `version` | `1` |
| `6` | 2 | `reserved` | `0` |
| `8` | 8 | `flat7Ticks` | `uint64_t` счётчик кв. 7 |
| `16` | 8 | `flat8Ticks` | `uint64_t` счётчик кв. 8 |
| `24` | 4 | `saveSeq` | `uint32_t` монотонный номер сохранения |
| `28` | 4 | `crc32` | IEEE 802.3 CRC32 по байтам `0..27` |

### 6.2. Атомарность и защита ресурса flash
- Запись в `StorageService`: запись 32 байт во временный файл `/meters.tmp` → `flush()` + `close()` → `LittleFS.rename("/meters.tmp", "/meters.bin")`.
- Чтение при старте: пробуется `/meters.bin` (проверка размера = 32, `magic`, `version`, `crc32`); при повреждении/отсутствии пробуется `/meters.tmp`; если оба невалидны — старт с `0` и запись предупреждения в Serial.
- **Когда сохраняем:**
  1. **Периодически:** раз в **15 минут (`900000 мс`)** — **строго только если** `flat7Ticks` или `flat8Ticks` изменились с момента последнего сохранения (dirty-флаг).
  2. **Немедленно:** при получении `flat7/energy/set` или `flat8/energy/set`.
  3. **Немедленно:** при получении `sys/restart/set` (до рестарта).
  4. **Немедленно:** в `OtaService::onStart()` (после отключения прерываний счётчиков, до начала записи прошивки).

---

## 7. Протокол MQTT

Базовый топик: `home/hall/electric` (задаётся в `include/Config.h`).

| Топик | Напр. | Payload | Retain | Описание и частота публикации |
|---|---|---|---|---|
| `home/hall/electric/flat7/ticks` | Pub | `uint64` (напр. `107961280`) | `true` | Монотонные импульсы кв. 7 (при коннекте, при изменении не чаще раз в `10 с`, раз в `60 с`) |
| `home/hall/electric/flat7/energy` | Pub | `кВт·ч` (напр. `33737.900`) | `true` | Суммарная энергия кв. 7 (вместе с `ticks`) |
| `home/hall/electric/flat7/power` | Pub | целые `Вт` (напр. `1607`) | `true` | Средняя мощность кв. 7 за окно `10..60 с` (`0` при отсутствии импульсов `60 с`) |
| `home/hall/electric/flat7/energy/set` | Sub | число `кВт·ч` (напр. `33737.9`) | — | Установка показаний кв. 7 (синхронизация с циферблатом, немедленное сохранение в LittleFS и публикация) |
| `home/hall/electric/flat8/ticks` | Pub | `uint64` | `true` | Монотонные импульсы кв. 8 |
| `home/hall/electric/flat8/energy` | Pub | `кВт·ч` (3 знака) | `true` | Суммарная энергия кв. 8 |
| `home/hall/electric/flat8/power` | Pub | целые `Вт` | `true` | Средняя мощность кв. 8 |
| `home/hall/electric/flat8/energy/set` | Sub | число `кВт·ч` | — | Установка показаний кв. 8 |
| `home/hall/electric/door/state` | Pub | `OPEN` / `CLOSE` | `true` | Состояние двери (мгновенно после антидребезга `50 мс` + при каждом подключении к MQTT) |
| `home/hall/electric/availability` | Pub / LWT | `online` / `offline` | `true` | LWT (QoS 0, retain), `online` при коннекте, `offline` при OTA/restart |
| `home/hall/electric/sys/ip` | Pub | IPv4 | `true` | IP при подключении к MQTT и раз в `60 с` |
| `home/hall/electric/sys/heap` | Pub | байты | `true` | Свободная память (коннект + раз в `60 с`) |
| `home/hall/electric/sys/uptime` | Pub | секунды (`uint64`) | `true` | Uptime (коннект + раз в `60 с`) |
| `home/hall/electric/sys/rssi` | Pub | dBm | `true` | RSSI Wi-Fi (коннект + раз в `60 с`) |
| `home/hall/electric/sys/status` | Pub | JSON | **`false`** | Единый снапшот раз в `60 с` (для Node-RED → MySQL / Zabbix) |
| `home/hall/electric/sys/restart/set` | Sub | любой непустой | — | Сохранение счётчиков + `offline` + отложенный `ESP.restart()` через `200 мс` |

### Формат JSON в `home/hall/electric/sys/status`
```json
{"flat7_ticks":107961280,"flat7_energy":33737.900,"flat7_power":1607,"flat8_ticks":0,"flat8_energy":0.000,"flat8_power":0,"door":"CLOSE","uptime":3600,"heap":41232,"rssi":-58,"ip":"10.10.10.42"}
```
Буфер `PubSubClient` устанавливается в `512` байт (`setBufferSize(512)`), локальный буфер JSON — `384` байта с проверкой обрезки `snprintf`.

### Правила разбора команд и защита от залипшего `retain = true`
- Разбор `flat7/energy/set`, `flat8/energy/set` и `sys/restart/set` выполняется строго по `length` (без `String` и без опоры на NUL-терминатор). Пустой payload (`length == 0`) всегда игнорируется (`None`).
- **Очистка случайно залипшего `retain = true` на брокере:** сразу после приёма валидной команды по `flat7/energy/set`, `flat8/energy/set` или `sys/restart/set` контроллер сам публикует пустой payload `""` с `retain = true` в этот же командный топик, удаляя возможное retained-сообщение на брокере (полученное эхо с `length == 0` безопасно игнорируется).
- Для `flat7/energy/set` и `flat8/energy/set` допускаются неотрицательные десятичные числа формата `D+` или `D+.D+` (отрицательные значения, пустая строка, нецифровые символы, лишние точки, значения `> 999999999.999` кВт·ч отклоняются как `Invalid`).
- Дробная часть с точностью до `3` знаков (если передано `1` или `2` знака, дополняются нулями справа: `"33737.9"` → `33737900` мкВт·ч; если `> 3` знаков — округляется по 4-му знаку).

---

## 8. Архитектура кода и структура репозитория

```text
x07.Electrical/
├── Altium/                          # READ-ONLY
├── docs/
│   ├── legacy/                      # READ-ONLY
│   ├── handoff-lua-to-cpp-firmware-template-2026-12-16.md
│   └── superpowers/
│       ├── specs/2026-12-16-electrical-firmware-design.md
│       └── plans/
├── include/
│   ├── Config.h                     # Пины, константы счётчиков, тайминги, базовый топик
│   ├── Secrets.h                    # В .gitignore (создаётся пользователем)
│   └── Secrets.h.example            # Шаблон секретов (коммитится)
├── lib/
│   └── electrical_core/
│       └── src/                     # Чистый C++14 БЕЗ <Arduino.h>
│           ├── UptimeCounter.{h,cpp}
│           ├── PulseMeter.{h,cpp}
│           ├── DoorDebouncer.{h,cpp}
│           ├── MeterStorageCodec.{h,cpp}
│           ├── CommandRouter.{h,cpp}
│           ├── StatusFormatter.{h,cpp}
│           └── StatusLedController.{h,cpp}
├── src/
│   ├── main.cpp                     # Инициализация, ISR, склейка модулей, неблокирующий loop()
│   ├── StorageService.{h,cpp}       # LittleFS + атомарное чтение/запись через MeterStorageCodec
│   ├── WifiService.{h,cpp}          # Wi-Fi STA, авто-реконнект, formatIp() без String
│   ├── MqttService.{h,cpp}          # PubSubClient, LWT, backoff 2..30 с, публикации и подписки
│   └── OtaService.{h,cpp}           # ArduinoOTA + detachInterrupt + сохранение + availability + LED OFF
├── test/
│   └── test_electrical_core/
│       └── test_main.cpp            # Unit-тесты всех 7 модулей ядра на Unity
├── platformio.ini                   # Окружения: d1_mini (littlefs), d1_mini_ota, native
├── .gitignore
├── AGENTS.md
└── README.md
```

### Поведение при старте, OTA и рестарте
1. **`setup()`:**
   - Настройка `Serial` (`115200`), перевод `LED_BUILTIN` (`GPIO2`) в `OUTPUT` + `HIGH` (OFF), настройка `GPIO13`, `GPIO12`, `GPIO5` строго как `INPUT`.
   - Инициализация `UptimeCounter`, чтение начального состояния `door` → `DoorDebouncer::reset(...)` (без ложного события).
   - Монтирование `LittleFS` (`board_build.filesystem = littlefs`), загрузка сохранённых `flat7Ticks` / `flat8Ticks` в оба `PulseMeter`.
   - Подключение прерываний `RISING` на `GPIO13` и `GPIO12`.
   - Запуск `WifiService`, `OtaService`, `MqttService`.
2. **`OtaService::onStart()`:**
   - Отключает прерывания счётчиков (`detachInterrupt`), гасит `LED_BUILTIN` (`HIGH`), забирает накопленные `pendingPulses`, немедленно сохраняет счётчики в `LittleFS`, публикует `availability = offline`.
   - В `OtaService::onError()` — возвращает прерывания, публикует `availability = online` и актуальные состояния.
3. **`sys/restart/set`:**
   - Очищает retained-команду в `sys/restart/set`, забирает `pendingPulses`, немедленно сохраняет счётчики в `LittleFS`, публикует `availability = offline`, взводит таймер `200 мс` → `ESP.restart()` в неблокирующем `loop()`.
4. **Неблокирующая индикация `LED_BUILTIN` (`GPIO2`, active-LOW, `StatusLedController`):**
   - При получении нового импульса любого счётчика в `loop()` включается короткая вспышка `30 мс`.
   - Пока нет подключения к Wi-Fi или MQTT — редкое мигание (`100 мс` ON / `900 мс` OFF); при наличии связи и отсутствии импульсов светодиод погашен.

---

## 9. Что оставляется на усмотрение реализатора (в рамках инвариантов)

- Точный формат отладочных логов `Serial.printf` (при условии отсутствия `String` и блокировок).
- Внутренняя реализация таблицы/цикла IEEE 802.3 CRC32 в `MeterStorageCodec`.
- Детали разбиения unit-тестов внутри `test/test_electrical_core/test_main.cpp` (обязательно покрыть все 7 модулей ядра, граничные случаи rollover, плавное затухание и обнуление мощности за 120 с, первый импульс, обрезку буферов, битый CRC, валидный/невалидный парсинг `energy/set` и `restart/set`, вспышки/мигание `StatusLedController`).
- Конфигурация `graphify` для построения и обновления графа проекта после каждой логической итерации.
