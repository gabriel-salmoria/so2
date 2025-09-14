#include "api/shm_layout.hpp"

// --- Type Definitions ---
const DataType ACCELERATION_INFO    = 1;
const DataType SPEED_INFO           = 2;


// --- Brake ---

// Pacote de comando para este atuador
struct BrakeCommandPacket {
    int target_id;
    float target_percentage; // Ex: 0.0 a 100.0
} __attribute__((packed));


// Pacote de dados específico para este sensor
struct SpeedDataPacket {
    int sensor_id;
    float speed_kmh;
} __attribute__((packed));


// --- Accelerator ---

// Pacote de comando para este atuador
struct AcceleratorCommandPacket {
    int target_id;
    float target_percentage; // Ex: 0.0 a 100.0
} __attribute__((packed));


// Pacote de dados específico para este sensor
struct AccelerationDataPacket {

    int sensor_id;
    float Acceleration_ms2;
} __attribute__((packed));
