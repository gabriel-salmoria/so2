// In Traits.hpp
#ifndef TRAITS_HPP
#define TRAITS_HPP

// Forward declare the NIC class
class NIC;

// Default traits for all components
template<typename T>
struct Traits {};

// Specialization for our NIC class
template<>
struct Traits<NIC> {
    static const unsigned int SEND_BUFFERS = 16; // Example: 16 buffers for sending
    static const unsigned int RECEIVE_BUFFERS = 16; // Example: 16 buffers for receiving
};

#endif // TRAITS_HPP