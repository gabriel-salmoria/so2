#pragma once
#include "helpers/shm_layout.hpp"

#include <chrono>
//
// --- Type Definitions ---
inline constexpr DataType ACCELERATION_INFO        = 1;
inline constexpr DataType SPEED_INFO               = 2;
inline constexpr DataType RTT_INFO                 = 3;
inline constexpr DataType ACCELERATION_INTEREST    = 4;
inline constexpr DataType SPEED_INTEREST           = 5;

inline constexpr DataType TIME_SYNC_REQUEST        = 10;
inline constexpr DataType TIME_SYNC_MASTER         = 11;
inline constexpr DataType TIME_SYNC_DELAY_REQ      = 12;
inline constexpr DataType TIME_SYNC_DELAY_RESP     = 13;

const long long PERIOD_VMS_US = 90'000;
const long long PERIOD_SHM_US = 9'000;

// union to make the data be flexible. if needed, we can change later.
// this is the best way to define a variable number of types in C/C++
union Data {
    float f;
    int i;
    uint8_t bytes[4];
};


struct MessagePacket {
    uint8_t receiver_mac[6];
    uint8_t sender_mac[6];
    uint16_t protocol;


    Port sender_port;
    uint8_t receiver_port;

    bool new_flag;
    DataType data_type;
    Data data;

    long long timestamp;
} __attribute__((packed));


// helper function to get current time in microseconds
inline long long now_us() {
    using namespace std;
    using namespace chrono;

    auto tp = system_clock::now();
    auto us = duration_cast<microseconds>(tp.time_since_epoch());
    return us.count();
}

// struture to represent data interes
struct DataInterest {
    Port requester_port;
    uint8_t requester_mac[6];
    int period;
    long long last_msg_time = 0;

    // Construtor padrão
    DataInterest() : requester_port(0), period(0), last_msg_time(0) {
        std::memset(requester_mac, 0, 6);
    }

    // copy constructor (necessary for std::vector)
    DataInterest(const DataInterest& other) = default;

    // operator of copy attribution
    DataInterest& operator=(const DataInterest& other) = default;

    bool operator==(const DataInterest& other) const {
        if (requester_port != other.requester_port)
            return false;
        // compara MAC apenas se não for 00 (SHM)
        if (requester_mac[0] != 0 || requester_mac[1] != 0) {
            return std::memcmp(requester_mac, other.requester_mac, 6) == 0;
        }
        return true; // ce ambos são SHM (MAC 00) e porta igual
    }
};



template<typename T>
struct ReceivedData {
    T value;
    uint8_t sender_mac[6];
    Port sender_port;
    long long timestamp_us;
};
