# Graph Report - x07.Electrical  (2026-12-16)

## Corpus Check
- Corpus is ~18,307 words - fits in a single context window. You may not need a graph.

## Summary
- 322 nodes · 454 edges · 30 communities (18 shown, 12 thin omitted)
- Extraction: 95% EXTRACTED · 5% INFERRED · 0% AMBIGUOUS · INFERRED: 24 edges (avg confidence: 0.86)
- Token cost: 0 input · 0 output

## Community Hubs (Navigation)
- MQTT Service & Client
- Meter Storage Codec & LittleFS
- ESP8266 C++ Blueprint & Patterns
- Uptime Counter & Unit Tests
- Main Loop, Config & ISRs
- Pulse Meter Core Logic
- Status Formatter & JSON
- Command Router & Parsing
- ArduinoOTA Service
- Status LED Controller
- Door Debouncer
- Architecture Docs & Specs
- Hardware & Pinout Safety
- Wi-Fi Service
- Legacy Lua Prototype (test2)
- Legacy Lua Prototype (test)
- Legacy Lua Main Loop
- MQTT Protocol & Retain Clear
- Config & Secrets Isolation
- PCB Conditioning & LED Spec
- Metering Approach & Rationale

## God Nodes (most connected - your core abstractions)
1. `MqttService` - 46 edges
2. `PulseMeter` - 21 edges
3. `DeviceStatus` - 15 edges
4. `StatusLedController` - 11 edges
5. `DoorDebouncer` - 9 edges
6. `MeterPersistData` - 9 edges
7. `OtaService` - 8 edges
8. `CommandAction` - 7 edges
9. `MeterStorageCodec` - 7 edges
10. `StorageService` - 7 edges

## Surprising Connections (you probably didn't know these)
- `onMqttCommand()` --references--> `CommandResult`  [EXTRACTED]
  src/main.cpp → lib/electrical_core/src/CommandRouter.h
- `MqttService` --references--> `CommandRouter`  [EXTRACTED]
  src/MqttService.h → lib/electrical_core/src/CommandRouter.h
- `test_status_formatter_64bit_milli_kwh_and_json_truncation()` --calls--> `formatUint64()`  [INFERRED]
  test/test_electrical_core/test_main.cpp → lib/electrical_core/src/StatusFormatter.cpp
- `test_status_formatter_64bit_milli_kwh_and_json_truncation()` --calls--> `formatMilliKwh()`  [INFERRED]
  test/test_electrical_core/test_main.cpp → lib/electrical_core/src/StatusFormatter.cpp
- `test_status_formatter_64bit_milli_kwh_and_json_truncation()` --calls--> `formatStatusJson()`  [INFERRED]
  test/test_electrical_core/test_main.cpp → lib/electrical_core/src/StatusFormatter.cpp

## Import Cycles
- None detected.

## Communities (30 total, 12 thin omitted)

### Community 0 - "MQTT Service & Client"
Cohesion: 0.06
Nodes (28): MqttService::buildTopics(), MqttService, backoffMs_, client_, clientId_, instance_, nextAttemptMs_, onCommand_ (+20 more)

### Community 1 - "Meter Storage Codec & LittleFS"
Cohesion: 0.12
Nodes (16): MeterPersistData, flat7Ticks, flat8Ticks, saveSeq, MeterStorageCodec, MAGIC, RECORD_SIZE, VERSION (+8 more)

### Community 2 - "ESP8266 C++ Blueprint & Patterns"
Cohesion: 0.08
Nodes (23): CIE 1931 12-bit PWM Pattern (Template Reference), CommandRouter Length-Safe MQTT Parsing Contract, Handoff & Blueprint: NodeMCU Lua to C++, Standard <base>/... MQTT Convention, MqttService Blueprint (LWT & Exponential Backoff), OtaService Blueprint, StatusFormatter Contract, Target Firmware Blueprint Architecture (+15 more)

### Community 3 - "Uptime Counter & Unit Tests"
Cohesion: 0.08
Nodes (3): UptimeCounter, initialized_, lastMs_

### Community 4 - "Main Loop, Config & ISRs"
Cohesion: 0.16
Nodes (20): attachPulseInterrupts(), buildStatus(), detachPulseInterrupts(), drainIsrPulses(), isrFlat7(), isrFlat8(), IsrPulseChannel, blankingArmed (+12 more)

### Community 5 - "Pulse Meter Core Logic"
Cohesion: 0.11
Nodes (12): PulseMeter, forcePublish_, hasAnchor_, impulsesPerKwh_, lastPublishMs_, lastTickMs_, maxPublishMs_, minPublishMs_ (+4 more)

### Community 6 - "Status Formatter & JSON"
Cohesion: 0.12
Nodes (16): DeviceStatus, doorOpen, flat7MilliKwh, flat7PowerW, flat7Ticks, flat8MilliKwh, flat8PowerW, flat8Ticks (+8 more)

### Community 7 - "Command Router & Parsing"
Cohesion: 0.14
Nodes (12): CommandAction, Invalid, None, Restart, SetFlat7Energy, SetFlat8Energy, CommandResult, action (+4 more)

### Community 8 - "ArduinoOTA Service"
Cohesion: 0.17
Nodes (4): OtaService, onError_, onStart_, started_

### Community 9 - "Status LED Controller"
Cohesion: 0.16
Nodes (8): StatusLedController, offlineAnchorMs_, offlineOnMs_, offlinePeriodMs_, pulseActive_, pulseFlashMs_, pulseStartMs_, wasOnline_

### Community 10 - "Door Debouncer"
Cohesion: 0.20
Nodes (5): DoorDebouncer, debounceMs_, lastChangeMs_, rawState_, stableState_

### Community 11 - "Architecture Docs & Specs"
Cohesion: 0.24
Nodes (10): Core/Platform Architecture Split (lib/electrical_core vs src), AGENTS.md (Engineering Documentation), Strict Engineering Rules, x07.Electrical Firmware Implementation Plan, Plan Global Constraints, x07.Electrical Firmware Design Spec, README.md (Project Overview), Home Assistant Integration (total_increasing) (+2 more)

### Community 12 - "Hardware & Pinout Safety"
Cohesion: 0.29
Nodes (5): Door Hall Sensor (GPIO5 / D1), Taipit Neva 103 1SO Electricity Meter (3200 imp/kWh), SN74LVC2G14 Schmitt Trigger Inverter, Wemos D1 mini (ESP8266), DoorDebouncer (50 ms Hall Debounce)

### Community 14 - "Legacy Lua Prototype (test2)"
Cohesion: 0.53
Nodes (4): pub_avg(), start7(), start8(), tick()

### Community 15 - "Legacy Lua Prototype (test)"
Cohesion: 0.70
Nodes (4): pub_avg(), start7(), start8(), tick()

### Community 17 - "MQTT Protocol & Retain Clear"
Cohesion: 0.67
Nodes (3): MQTT Protocol (home/hall/electric), Retained Command Auto-Clear, MQTT Topic Map & sys/status JSON

### Community 19 - "Config & Secrets Isolation"
Cohesion: 0.67
Nodes (3): include/Config.h Constants, src/main.cpp Non-blocking Loop & ISR Wiring, Secrets.h Isolation & __has_include Guard

### Community 20 - "PCB Conditioning & LED Spec"
Cohesion: 0.67
Nodes (3): PCB Input Conditioning (RC Filter + SN74LVC2G14DBVR), Verified Wemos D1 mini Pinout Mapping, StatusLedController (30 ms Flash / Offline Blink)

## Knowledge Gaps
- **99 isolated node(s):** `None`, `SetFlat7Energy`, `SetFlat8Energy`, `Restart`, `Invalid` (+94 more)
  These have ≤1 connection - possible missing edges or undocumented components. (Counts symbols only; 158 node(s) total have ≤1 connection when file, concept and rationale nodes are included.)
- **12 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `MqttService` connect `MQTT Service & Client` to `Command Router & Parsing`?**
  _High betweenness centrality (0.147) - this node is a cross-community bridge._
- **What connects `None`, `SetFlat7Energy`, `SetFlat8Energy` to the rest of the system?**
  _99 weakly-connected nodes found - possible documentation gaps or missing edges._
- **Should `MQTT Service & Client` be split into smaller, more focused modules?**
  _Cohesion score 0.058823529411764705 - nodes in this community are weakly interconnected._
- **Why does `PulseMeter` connect `Pulse Meter Core Logic` to `Main Loop, Config & ISRs`?**
  _High betweenness centrality (0.076) - this node is a cross-community bridge._
- **Should `Meter Storage Codec & LittleFS` be split into smaller, more focused modules?**
  _Cohesion score 0.12315270935960591 - nodes in this community are weakly interconnected._
- **Why does `DeviceStatus` connect `Status Formatter & JSON` to `MQTT Service & Client`, `Main Loop, Config & ISRs`?**
  _High betweenness centrality (0.054) - this node is a cross-community bridge._
- **Should `ESP8266 C++ Blueprint & Patterns` be split into smaller, more focused modules?**
  _Cohesion score 0.08307692307692308 - nodes in this community are weakly interconnected._