#pragma once


#include "api/protocol.hpp"
#include "api/nic.hpp"

// RT_CSVP is the concrete implementation of the Protocol template.
// It inherits from Protocol<NIC>, specifying that it will use our NIC class.
class RT_CSVP : public Protocol<NIC, RT_CSVP> {
public:
    RT_CSVP(NIC* shm_nic, NIC* raw_socket_nic = nullptr);

    // --- Implementation of Pure Virtual Methods from Protocol Class ---

    // Builds and sends a protocol packet, routing it to the correct NIC.
    int send(Address& from, Address& to, const void* data, unsigned int size) override;

    // Extracts data from a received buffer.
    int receive(Buffer buf, Address& from, void* data, unsigned int size) override;

    // Frees a buffer using the appropriate NIC.
    void free(Buffer buf, Address to);

    bool process_internally(Buffer buf) {
        std::cout << "[RT_CSVP] process_internally called, but no internal processing defined." << std::endl;
        (void)buf;    // Unused
        return false; // "Packet not handled, pass it up."
    }

private:
    // Pointers to the interfaces this protocol will manage.
    NIC* _shm_nic;
    NIC* _raw_socket_nic;
};

