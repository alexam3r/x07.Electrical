# AGENTS.md — x07.Electrical

Живая инженерная документация проекта **x07.Electrical** — контроллера учёта электроэнергии двух квартир (`flat7`, `flat8`) и датчика открытия двери электрощита (`door`) на базе **Wemos D1 mini (ESP8266)**.

## 1. Архитектура и структура репозитория

Принцип: **максимум логики в платформонезависимом C++14 (`lib/electrical_core/`) с unit-тестами Unity (`env:native`), минимум — в тонком неблокирующем ESP8266-слое (`src/`).**

```text
x07.Electrical/
├── Altium/                          # Схема и PCB (STRICTLY READ-ONLY!)
├── docs/
│   ├── legacy/                      # Архив старой NodeMCU Lua-прошивки (STRICTLY READ-ONLY!)
│   ├── handoff-lua-to-cpp-firmware-template-2026-12-16.md
│   └── superpowers/
│       ├── specs/2026-12-16-electrical-firmware-design.md
│       └── plans/2026-12-16-electrical-firmware.md
├── include/
│   ├── Config.h                     # Пины, константы счётчиков, тайминги, MQTT_BASE_TOPIC
│   ├── Secrets.h                    # Реальные креды Wi-Fi/MQTT/OTA (в .gitignore!)
│   └── Secrets.h.example            # Шаблон секретов
├── lib/electrical_core/src/         # Чистый C++14 БЕЗ <Arduino.h>
│   ├── UptimeCounter.{h,cpp}        # 64-битный uptime (устойчив к rollover millis())
│   ├── PulseMeter.{h,cpp}           # Счётчик тиков, целые кВт·ч, ΔE/Δt мощность (Вт) с затуханием
│   ├── DoorDebouncer.{h,cpp}        # Антидребезг датчика Холла (50 мс)
│   ├── StatusLedController.{h,cpp}  # Неблокирующая индикация LED (вспышка 30 мс, мигание офлайн)
│   ├── MeterStorageCodec.{h,cpp}    # Бинарный кодек 32 Б (little-endian + IEEE 802.3 CRC32)
│   ├── CommandRouter.{h,cpp}        # Разбор MQTT-команд строго по length
│   └── StatusFormatter.{h,cpp}      # formatUint64() без %llu + JSON sys/status
├── src/
│   ├── StorageService.{h,cpp}       # LittleFS + атомарный /meters.tmp -> /meters.bin
│   ├── WifiService.{h,cpp}          # Wi-Fi STA, авто-реконнект, formatIp() без String
│   ├── MqttService.{h,cpp}          # PubSubClient (512 Б), LWT, backoff 2..30 с, очистка retain
│   ├── OtaService.{h,cpp}           # ArduinoOTA + detachInterrupt + сохранение + offline
│   └── main.cpp                     # Настройка GPIO, IRAM_ATTR ISR, неблокирующий loop()
├── test/test_electrical_core/
│   └── test_main.cpp                # Unit-тесты всех 7 модулей ядра на Unity
├── graphify-out/                    # Граф знаний проекта (обновлять после логических итераций!)
├── platformio.ini                   # Окружения: d1_mini (littlefs), d1_mini_ota, native
├── AGENTS.md
└── README.md
```

## 2. Аппаратная часть и распиновка (Wemos D1 mini / ESP8266)

Сверена по [Altium/Sheet1.SchDoc](Altium/Sheet1.SchDoc), [Altium/PCB1.PcbDoc](Altium/PCB1.PcbDoc) и рабочей Lua-прошивке ([docs/legacy/setglobals.lua](docs/legacy/setglobals.lua)).
Счётчики: **2× Тайпит Нева 103 1SO** (`3200 imp/kW·h`, `1 тик = 0.3125 Вт·ч = 1125 Дж`).

| Канал | Пин D1 mini | GPIO | Режим | Фронт / Логика | Цепь на плате Altium |
|---|---|---|---|---|---|
| `flat7` | `D7` | `GPIO13` | **строго `INPUT`** | `RISING` (`IRAM_ATTR`, фильтр `20 мс`) | Разъём `Flat8` → цепь `Red7` → `R1=10k` (+5V), `R4=1k`, `C3=0.1µF` → `SN74LVC2G14` (`1A→1Y`) → `D7` |
| `flat8` | `D6` | `GPIO12` | **строго `INPUT`** | `RISING` (`IRAM_ATTR`, фильтр `20 мс`) | Разъём `Flat7` → цепь `Red8` → `R2=10k` (+5V), `R5=1k`, `C4=0.1µF` → `SN74LVC2G14` (`2A→2Y`) → `D6` |
| `door` | `D1` | `GPIO5` | **строго `INPUT`** | `LOW = CLOSE`, `HIGH = OPEN` (дебаунс `50 мс`) | Разъём `Hall` (PLS-3) → внешняя подтяжка `R3=10k` (+5V) → `D1` |
| `status_led` | `D4` | `GPIO2` | `OUTPUT` (`HIGH` при старте) | Active-LOW (`LOW = ON`, `HIGH = OFF`) | Встроенный LED D1 mini (`NO_NET` на PCB) |

> **Критическое правило безопасности железа:** на PCB микросхема `SN74LVC2G14` и подтяжки `R1..R3` запитаны от `+5V`. Никогда не переводить `GPIO13`, `GPIO12`, `GPIO5` в `OUTPUT` и не включать `INPUT_PULLUP`.

## 3. MQTT-протокол (`home/hall/electric`)

| Топик | Напр. | Payload | Retain | Описание |
|---|---|---|---|---|
| `home/hall/electric/flat7/ticks` | Pub | `uint64` | `true` | Монотонные импульсы кв. 7 (`10..60 с` + коннект) |
| `home/hall/electric/flat7/energy` | Pub | `кВт·ч` (3 знака, напр. `33737.900`) | `true` | Энергия кв. 7 (целочисленный пересчёт из `ticks`) |
| `home/hall/electric/flat7/power` | Pub | целые `Вт` (напр. `1607`) | `true` | Средняя мощность `ΔE/Δt`, плавное затухание, `0` через `120 с` простоя |
| `home/hall/electric/flat7/energy/set` | Sub | десятичные `кВт·ч` (напр. `33737.9`) | — | Синхронизация с циферблатом + немедленное сохранение в LittleFS |
| `home/hall/electric/flat8/{ticks,energy,power}` | Pub | аналогично `flat7` | `true` | Показания кв. 8 |
| `home/hall/electric/flat8/energy/set` | Sub | десятичные `кВт·ч` | — | Синхронизация кв. 8 с циферблатом |
| `home/hall/electric/door/state` | Pub | `OPEN` / `CLOSE` | `true` | Статус двери (антидребезг `50 мс` + при коннекте) |
| `home/hall/electric/availability` | Pub / LWT | `online` / `offline` | `true` | Доступность узла (LWT, `offline` при OTA/рестарте) |
| `home/hall/electric/sys/{ip,heap,uptime,rssi}` | Pub | значения | `true` | Системная телеметрия (коннект + раз в `60 с`) |
| `home/hall/electric/sys/status` | Pub | JSON | **`false`** | Снапшот всех счётчиков, двери и телеметрии раз в `60 с` (Node-RED / Zabbix) |
| `home/hall/electric/sys/restart/set` | Sub | любой непустой | — | Сохранение счётчиков + `offline` + рестарт через `200 мс` |

После обработки валидной команды на `flat7/energy/set`, `flat8/energy/set` или `sys/restart/set` контроллер публикует пустой payload `""` с `retain=true` в тот же топик для очистки случайно залипших retained-команд на брокере.

## 4. Команды сборки, тестов и прошивки (Ubuntu)

Если `pio` не в `PATH`, используйте `~/.platformio/penv/bin/pio`.

```bash
# Unit-тесты ядра на хосте (должны проходить с 0 предупреждений)
~/.platformio/penv/bin/pio test -e native -v

# Создать локальный файл секретов (НЕ коммитить!)
cp include/Secrets.h.example include/Secrets.h

# Сборка прошивки под Wemos D1 mini
~/.platformio/penv/bin/pio run -e d1_mini

# Первичная прошивка по USB + монитор порта
~/.platformio/penv/bin/pio run -e d1_mini -t upload
~/.platformio/penv/bin/pio device monitor -b 115200

# Обновление по воздуху (ArduinoOTA)
PLATFORMIO_UPLOAD_FLAGS="--auth=<OTA_PASSWORD>" ~/.platformio/penv/bin/pio run -e d1_mini_ota -t upload --upload-port <DEVICE_IP>
```

> **Примечания по Ubuntu:** для доступа к `/dev/ttyUSB0` пользователь должен быть в группе `dialout` (`sudo usermod -aG dialout $USER`). Если CH340 пропадает сразу после подключения, проверьте службу `brltty`.

## 5. Жёсткие инженерные правила

1. **Никаких `delay()` и `String`** в `loop()` и сервисах `src/`.
2. **0 предупреждений** при `-Wall -Wextra` в `src/` и `lib/electrical_core/`.
3. **Никаких `%llu`/`PRIu64` в `snprintf`** — только `electrical::formatUint64()`.
4. **Разбор MQTT payload строго по `length`** (без `strcmp`).
5. **Сохранение в LittleFS** — только раз в `15 мин` при dirty-флаге + немедленно при `energy/set`, `sys/restart/set` и `OtaService::onStart()`.
6. **Не изменять** `docs/legacy/`, `Altium/`, `box.STL`, `box.SLDPRT`, `Electric.crv3d`, `kwt.xlsx`.
7. **Секреты:** никогда не коммитить `include/Secrets.h` и `.pio/`, не переносить пароли из `docs/legacy/`.
8. **Git:** развёрнутые сообщения коммитов **на русском языке**.
9. **Сервер / роутер:** любые действия только по отдельной явной команде пользователя (иначе строго read-only).
10. **Граф проекта (`graphify`):** обновлять `graphify-out/` после завершения каждой логической итерации.
