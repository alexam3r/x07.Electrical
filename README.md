# x07.Electrical

Прошивка контроллера учёта электроэнергии двух квартир (`flat7`, `flat8`) и датчика открытия двери электрощита (`door`) на базе **Wemos D1 mini (ESP8266)**, написанная на современном **C++14 (PlatformIO)** с unit-тестами на Unity, **MQTT**, сохранением показаний в **LittleFS (CRC32)** и обновлением по воздуху **ArduinoOTA**.

## Возможности

- **Точный подсчёт импульсов без потерь:** два счётчика **Тайпит Нева 103 1SO** (`3200 imp/kW·h`, `1 импульс = 0.3125 Вт·ч = 1125 Дж`) подключены через аппаратные RC-фильтры и триггер Шмитта `SN74LVC2G14DBVR` к прерываниям `IRAM_ATTR` (`RISING`, защитное окно `20 мс`).
- **Монотонные 64-битные счётчики (`ticks` и `energy` в кВт·ч):** идеальная совместимость с Home Assistant (`state_class: total_increasing`) и Zabbix (`Simple change`) — отсутствие потерь при обрывах Wi-Fi/MQTT.
- **Точная средняя мощность (`power`, целые Вт):** расчёт `ΔE / Δt` за окно `10..60 с`, плавное затухание верхней оценки мощности при выключении нагрузки и обнуление через `120 с` без импульсов.
- **Сохранность показаний без износа flash:** атомарная запись в LittleFS (`/meters.tmp` → `/meters.bin`, 32 байта с `IEEE 802.3 CRC32`) раз в `15 мин` только при изменениях + немедленно при калибровке, перезагрузке и старте OTA.
- **Синхронизация с механическим циферблатом:** MQTT-команды `flat7/energy/set` и `flat8/energy/set` с автоматической очисткой случайно залипших retained-команд.
- **Датчик открытия двери:** датчик Холла (`LOW = CLOSE`, `HIGH = OPEN`) с программным антидребезгом `50 мс` и публикацией актуального состояния при каждом подключении к MQTT.
- **Индикация и OTA:** неблокирующие вспышки `LED_BUILTIN` на импульсы (`30 мс`) и мигание при отсутствии связи; безопасный `ArduinoOTA` с отключением ISR и сохранением счётчиков перед прошивкой.

## Железо и распиновка

Плата: **Wemos D1 mini (ESP8266)**, питание 5 В через USB. Исходники схемы и печатной платы находятся в `Altium/`, 3D-модель корпуса — в `box.STL` / `box.SLDPRT`.

| Назначение | Пин D1 mini | GPIO | Режим | Примечание |
|---|---|---|---|---|
| Счётчик кв. 7 (`flat7`) | `D7` | `GPIO13` | `INPUT` | `RISING` после инвертора `SN74LVC2G14` |
| Счётчик кв. 8 (`flat8`) | `D6` | `GPIO12` | `INPUT` | `RISING` после инвертора `SN74LVC2G14` |
| Датчик Холла двери (`door`) | `D1` | `GPIO5` | `INPUT` | Внешняя подтяжка `10 кОм`, `LOW = CLOSE`, `HIGH = OPEN` |
| Индикатор (`LED_BUILTIN`) | `D4` | `GPIO2` | `OUTPUT` | Active-LOW (`HIGH = OFF`) |

## Быстрый старт (Ubuntu / Linux)

1. Скопируйте шаблон секретов и заполните свои параметры Wi-Fi, MQTT и пароль OTA:
   ```bash
   cp include/Secrets.h.example include/Secrets.h
   ```
2. Прогоните unit-тесты платформонезависимого ядра:
   ```bash
   ~/.platformio/penv/bin/pio test -e native -v
   ```
3. Соберите и прошейте плату по USB:
   ```bash
   ~/.platformio/penv/bin/pio run -e d1_mini -t upload
   ~/.platformio/penv/bin/pio device monitor -b 115200
   ```
4. Дальнейшие обновления по воздуху (`ArduinoOTA`):
   ```bash
   PLATFORMIO_UPLOAD_FLAGS="--auth=<OTA_PASSWORD>" ~/.platformio/penv/bin/pio run -e d1_mini_ota -t upload --upload-port <DEVICE_IP>
   ```

## MQTT-топики (`home/hall/electric`)

| Топик | Напр. | Формат | Retain | Назначение |
|---|---|---|---|---|
| `home/hall/electric/flat7/ticks` | Pub | `uint64` | `true` | Накопленные импульсы кв. 7 |
| `home/hall/electric/flat7/energy` | Pub | `33737.900` (кВт·ч) | `true` | Суммарная энергия кв. 7 |
| `home/hall/electric/flat7/power` | Pub | `1607` (Вт) | `true` | Текущая средняя мощность кв. 7 |
| `home/hall/electric/flat7/energy/set` | Sub | `33737.9` (кВт·ч) | — | Выставить показания с табло счётчика кв. 7 |
| `home/hall/electric/flat8/{ticks,energy,power}` | Pub | аналогично `flat7` | `true` | Показания кв. 8 |
| `home/hall/electric/flat8/energy/set` | Sub | `кВт·ч` | — | Выставить показания с табло счётчика кв. 8 |
| `home/hall/electric/door/state` | Pub | `OPEN` / `CLOSE` | `true` | Состояние двери электрощита |
| `home/hall/electric/availability` | Pub / LWT | `online` / `offline` | `true` | Статус доступности контроллера |
| `home/hall/electric/sys/{ip,heap,uptime,rssi}` | Pub | значения | `true` | Системная диагностика |
| `home/hall/electric/sys/status` | Pub | JSON | `false` | Единый снапшот раз в `60 с` (Node-RED / MySQL / Zabbix) |
| `home/hall/electric/sys/restart/set` | Sub | любой непустой | — | Сохранить показания и перезагрузить контроллер |

Пример JSON в `home/hall/electric/sys/status`:
```json
{"flat7_ticks":107961280,"flat7_energy":33737.900,"flat7_power":1607,"flat8_ticks":0,"flat8_energy":0.000,"flat8_power":0,"door":"CLOSE","uptime":3600,"heap":41232,"rssi":-58,"ip":"10.10.10.42"}
```

## Документация

- [Спецификация архитектуры](docs/superpowers/specs/2026-12-16-electrical-firmware-design.md)
- [План реализации](docs/superpowers/plans/2026-12-16-electrical-firmware.md)
- [Руководство разработчика и агента (`AGENTS.md`)](AGENTS.md)
- `docs/legacy/` — архив исходной NodeMCU Lua-прошивки (read-only)
