#pragma once
#include "helpers/shm_layout.hpp"

#include <iostream>
#include <iomanip>
#include <chrono>
//
// --- Type Definitions ---
inline constexpr DataType ACCELERATION_INFO         = 1;
inline constexpr DataType SPEED_INFO                = 2;
inline constexpr DataType RTT_INFO                  = 3;
inline constexpr DataType ACCELERATION_INTEREST     = 4;
inline constexpr DataType SPEED_INTEREST            = 5;

inline constexpr DataType TIME_SYNC_REQUEST         = 10;
inline constexpr DataType TIME_SYNC_MASTER          = 11;
inline constexpr DataType TIME_SYNC_DELAY_REQ       = 12;
inline constexpr DataType TIME_SYNC_DELAY_RESP      = 13;

// DataTypes para o Group Membership Protocol (GMP)
inline constexpr DataType GROUP_JOIN_REQUEST        = 20;
inline constexpr DataType GROUP_JOIN_ACK            = 21;
inline constexpr DataType GROUP_LEAVE_NOTICE        = 22;
inline constexpr DataType GROUP_MEMBER_LEAVE_NOTICE = 23; 
inline constexpr DataType GROUP_MEMBER_HEARTBEAT    = 24;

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
    uint8_t group_id; // ID do grupo para filtragem no RawSocketEngine


    Port sender_port;
    uint8_t receiver_port;

    bool new_flag;
    DataType data_type;
    Data data;

    long long timestamp;
    uint32_t mac; // MAC (Message Authentication Code) for data integrity
} __attribute__((packed));


// helper function to get current time in microseconds
inline long long now_us() {
    using namespace std;
    using namespace chrono;

    auto tp = system_clock::now();
    auto us = duration_cast<microseconds>(tp.time_since_epoch());
    return us.count();
}

static void print_packet(MessagePacket* packet){
    if (!packet) {
        std::cout << "Packet: nullptr" << std::endl;
        return;
    }

    std::cout << "MessagePacket {" << std::endl;
    std::cout << "  new_flag: " << (packet->new_flag ? "true" : "false") << std::endl;

    std::cout << "  sender_mac: ";
    for (int i = 0; i < 6; ++i) {
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<int>(packet->sender_mac[i]);
        if (i < 5) std::cout << ":";
    }
    std::cout << std::dec << std::endl;

    std::cout << "  sender_port: " << static_cast<int>(packet->sender_port) << std::endl;

    std::cout << "  receiver_mac: ";
    for (int i = 0; i < 6; ++i) {
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<int>(packet->receiver_mac[i]);
        if (i < 5) std::cout << ":";
    }
    std::cout << std::dec << std::endl;

    std::cout << "  receiver_port: " << static_cast<int>(packet->receiver_port) << std::endl;
    
    std::cout << "  group_id: " << static_cast<int>(packet->group_id) << std::endl; // Linha adicionada para debug

    std::cout << "  data_type: " << static_cast<int>(packet->data_type) << std::endl;

    // Print Data union (try to print both float and int representations)
    std::cout << "  data: { f: " << packet->data.f << ", i: " << packet->data.i << ", bytes: ";
    for (int i = 0; i < 4; ++i) {
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<int>(packet->data.bytes[i]);
        if (i < 3) std::cout << " ";
    }
    std::cout << std::dec << " }" << std::endl;

    std::cout << "  timestamp: " << packet->timestamp << std::endl;
    std::cout << "  protocol: 0x" << std::hex << std::setw(4) << packet->protocol << std::endl;

    std::cout << "}" << std::endl;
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