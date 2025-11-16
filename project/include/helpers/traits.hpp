// In Traits.hpp
#pragma once


#include <chrono>
#include "ethernet.hpp"

using Port = uint8_t;
using DataType = uint8_t;
using commandType = uint32_t;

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

// DataTypes para o Group Membership Protocol (GMP)
inline constexpr DataType GROUP_JOIN_REQUEST       = 20;
inline constexpr DataType GROUP_JOIN_ACK           = 21;
inline constexpr DataType GROUP_LEAVE_NOTICE       = 22;
inline constexpr DataType GROUP_MEMBER_LEAVE_NOTICE = 23; 
inline constexpr DataType GROUP_MEMBER_HEARTBEAT    = 24;

const long long PERIOD_VMS_US = 90'000;
const long long PERIOD_SHM_US = 9'000;

#define COMMAND_SUBSCRIBE   0
#define COMMAND_UNSUBSCRIBE 1

// Forward declare 
class NIC;
class PTP;
class RT_CSVP;
class RawSocketEngine;
class SharedMemoryEngine; 
template<typename T>
class Communicator;

// Default traits for all components
template<typename T>
struct Traits {};

// Specialization for our NIC class
template<>
struct Traits<NIC> {
    static const unsigned int SEND_BUFFERS = 64; // Example: 16 buffers for sending
    static const unsigned int RECEIVE_BUFFERS = 64; // Example: 16 buffers for receiving
};

template<>
struct Traits<RT_CSVP> {
    // Define o número de protocolo Ethernet que a NIC deve escutar
    static const unsigned short ETHERNET_PROTOCOL_NUMBER = Ethernet::RT_CSVP;
    static const unsigned int MTU = 1500;
    static const long long TIME_TO_SLEEP_US = 5'000'000; // seconds
    static const long long WHEN_TO_SLEEP_US = 5'000'000; // seconds
};

template<>
struct Traits<PTP> {
    static const unsigned short ETHERNET_PROTOCOL_NUMBER = Ethernet::PTP;
    static const int SHIFT_REGISTER_SIZE = 20'000;
    static const long long MAX_NO_SYNC_TIME_US = 2'000'000;
    static const long long SYNC_CHECK_INTERVAL_US = 1'000'000;
    static constexpr size_t HISTORY_SIZE = 10; 
    static const long long MASTER_SYNC_PERIOD_US = 200'000;
};

// Specialization for Communicator
template<typename T> // <-- Add template specialization for Communicator
struct Traits<Communicator<T>> {
    static constexpr std::chrono::milliseconds RECEIVE_TIMEOUT{200}; // 200ms
};

template<>
struct Traits<SharedMemoryEngine> {
    static const int MAX_COMPONENTS = 32;
    static const int SHM_BUFFER_POOL_SIZE = 32000;
    static const int MAILBOX_CAPACITY = 64;
    static const int MAX_DATA_TYPES = 32;
    static const key_t SHARED_MEMORY_KEY = 0x1234;
};

