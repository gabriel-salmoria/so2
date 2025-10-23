#pragma once


#include "api/protocol.hpp"
#include "api/nic.hpp"

// SPTP is the concrete implementation of the Protocol template.
// It inherits from Protocol<NIC>, specifying that it will use our NIC class.
class SPTP : public Protocol<NIC, SPTP> {
public:
    SPTP(NIC* raw_socket_nic);

    // --- Implementation of Pure Virtual Methods from Protocol Class ---

    // Builds and sends a protocol packet, routing it to the correct NIC.
    int send(Address& from, Address& to, const void* data, unsigned int size) override;

    // Extracts data from a received buffer.
    int receive(Buffer buf, Address& from, void* data, unsigned int size) override;

    // Frees a buffer using the appropriate NIC.
    void free(Buffer buf, Address to);

    bool process_internally(Buffer buf);

    void sync_clock();

private:
    // Pointers to the interfaces this protocol will manage.
    NIC* _raw_socket_nic;
};

