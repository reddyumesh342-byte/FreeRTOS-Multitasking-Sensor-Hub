# Week 1 Task Architecture

```mermaid
flowchart TB
    A[ESP32 Startup] --> B[Initialize I2C and MPU6050]
    B --> C[Create FreeRTOS Tasks]
    C --> S[Sensor Task<br/>Priority 3<br/>500 ms]
    C --> L[LED Heartbeat Task<br/>Priority 1<br/>250 ms]
    C --> R[Serial Reporting Task<br/>Priority 2<br/>1000 ms]

    S --> D[Read MPU6050]
    D --> E[Update shared sensor data]
    E --> F[Protected by dataMux critical section]

    L --> G[Toggle GPIO 2 LED]
    R --> H[Copy shared data under dataMux]
    H --> I[Print sensor values and timing]
```

## Task summary

| Task | Priority | Period | Responsibility |
|---|---:|---:|---|
| Sensor Task | 3 | 500 ms | Read MPU6050 and update shared sensor values |
| Serial Reporting Task | 2 | 1000 ms | Print sensor data and timing measurements |
| LED Heartbeat Task | 1 | 250 ms | Toggle the status LED |

All three tasks are pinned to ESP32 core 1 in this Week 1 implementation. Shared sensor and timing variables are protected with a critical section.
