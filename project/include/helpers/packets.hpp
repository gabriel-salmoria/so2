#include "helpers/shm_layout.hpp"

#include <chrono>

// --- Type Definitions ---
const DataType ACCELERATION_INFO    = 1;
const DataType SPEED_INFO           = 2;


struct AppPacket {
    uint8_t sender_mac[6];
    uint8_t new_flag; // 1 se novo, 0 se já lido
    int value;
} __attribute__((packed));


// --- Brake ---

// Pacote de comando para este atuador
struct BrakeCommandPacket {
    int target_id;
    float target_percentage; // Ex: 0.0 a 100.0
    int timestamp;
} __attribute__((packed));


// Pacote de dados específico para este sensor
struct SpeedDataPacket {
    int sensor_id;
    float speed_kmh;
    int timestamp;
} __attribute__((packed));


// --- Accelerator ---

// Pacote de comando para este atuador
struct AcceleratorCommandPacket {
    int target_id;
    float target_percentage; // Ex: 0.0 a 100.0
    int timestamp;
} __attribute__((packed));


// Pacote de dados específico para este sensor
struct AccelerationDataPacket {
    int sensor_id;
    float Acceleration_ms2;
    int timestamp;
} __attribute__((packed));




// helper function to get current time in milliseconds
inline long long now_ms() {
    using namespace std;
    using namespace chrono;

    auto tp = system_clock::now();
    auto ms = duration_cast<milliseconds>(tp.time_since_epoch());
    return ms.count();
}
