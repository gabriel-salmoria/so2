// In Traits.hpp
#pragma once


#include <chrono>
#include "ethernet.hpp"

using commandType = uint32_t;

#define COMMAND_SUBSCRIBE   0
#define COMMAND_UNSUBSCRIBE 1

// Forward declare the NIC class
class NIC;
class RT_CSVP;
class PTP;
template<typename T> // <-- Add forward declaration for Communicator template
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
    static const long long MAX_NO_SYNC_TIME_US = 1'000'000; // [TEMP] 5 seconds for now -> HAS TO BE ADJUSTED BASED ON TESTS
    static const long long SYNC_CHECK_INTERVAL_US = 50'000; // 50 milisseconds
};

// Specialization for Communicator
template<typename T> // <-- Add template specialization for Communicator
struct Traits<Communicator<T>> {
    static constexpr std::chrono::milliseconds RECEIVE_TIMEOUT{200}; // 200ms
};
