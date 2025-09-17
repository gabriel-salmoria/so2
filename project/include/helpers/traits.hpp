// In Traits.hpp
#ifndef TRAITS_HPP
#define TRAITS_HPP

#include "ethernet.hpp"

// Forward declare the NIC class
class NIC;

class RT_CSVP;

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

};


#endif // TRAITS_HPP
