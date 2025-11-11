
#include <arpa/inet.h> // For htons, ntohs
#include <cstring>     // For memcpy
#include <iostream>

#include "api/rt_csvp.hpp"
#include "helpers/traits.hpp"


// The constructor now accepts two NICs and attaches itself as an observer to both.
RT_CSVP::RT_CSVP(NIC* shm_nic, NIC* raw_socket_nic)
    : Protocol<NIC, RT_CSVP>(shm_nic, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER), // Call base constructor with primary NIC
      _shm_nic(shm_nic),
      _raw_socket_nic(raw_socket_nic)
{
    if (!_shm_nic) {
        throw std::invalid_argument("RT_CSVP: The shared memory NIC cannot be null.");
    }

    _shm_nic->attach(this, Ethernet::RT_CSVP);

    // The base class constructor already attached us to the shm_nic.
    // If the raw_socket_nic exists, we must also attach to it.
    if (_raw_socket_nic) {
        _raw_socket_nic->attach(this, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER);
    }
}

// Implementation of the send method with routing logic
int RT_CSVP::send(Address& from, Address& to, const void* data, unsigned int size) {


    // Decides which NIC to use based on MAC (if MAC=0, uses shm)
    NIC* target_nic = nullptr;

    MessagePacket* msg = reinterpret_cast<MessagePacket*>(const_cast<void*>(data));
    if (msg->receiver_mac[0] != 0 && _raw_socket_nic) target_nic = _raw_socket_nic;
    else target_nic = _shm_nic;

    Buffer buf = target_nic->alloc(to.paddr(), Ethernet::RT_CSVP, size);
    if (!buf) {
        return -1;
    }

    // 2. Get a pointer to the Ethernet frame's payload area.
    void* payload_ptr = buf->get_payload_ptr();

    if (!payload_ptr) {
        target_nic->free(buf);
        return -1;
    }

    // take the contents of the packet
    memcpy(payload_ptr, data, size);

    // 5. Send the complete buffer using the chosen NIC.
    return target_nic->send(buf);
}

// Extracting data from received buffer
int RT_CSVP::receive(Buffer buf, Address& from, void* data, unsigned int size) {
    if (!buf or !buf->get_payload_ptr()) {
        return -1;
    }

    MessagePacket* msg = static_cast<MessagePacket*>(buf->get_payload_ptr());
    int copy_size = buf->get_payload_size();

    if (copy_size > 0) {
        memcpy(data, msg, copy_size);
    }

    return copy_size;
}



// [TEMP] For freeing, we assume for now that only the SHM NIC needs explicit freeing.
// This might need refinement if RawSocketEngine also requires it.
void RT_CSVP::free(Buffer buf, Address addr) {
    if (!buf) {
        return;
    }

    // Decide which NIC to use for freeing based on the address.
    NIC* target_nic = nullptr;
    if (addr.paddr() != Ethernet::Address() && _raw_socket_nic) {
        target_nic = _raw_socket_nic;
    } else {
        target_nic = _shm_nic;
    }

    if (target_nic) {
        target_nic->free(buf);
    }
}
