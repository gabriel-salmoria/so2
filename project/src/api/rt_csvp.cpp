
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

    const MessagePacket* msg = reinterpret_cast<const MessagePacket*>(data);
    if (msg->receiver_mac[0] != 0 && _raw_socket_nic) target_nic = _raw_socket_nic;
    else target_nic = _shm_nic;

    MessagePacket* packet = target_nic->alloc(to.paddr(), Ethernet::RT_CSVP, size);
    if (!packet) {
        return -1;
    }
    // take the contents of the packet
    memcpy(packet, data, size);

    packet->protocol = Ethernet::RT_CSVP;

    // 5. Send the complete buffer using the chosen NIC.
    return target_nic->send(packet);
}

// Extracting data from received buffer
int RT_CSVP::receive(MessagePacket* packet, Address& from, void* data, unsigned int size) {
    if (!packet) {
        return -1;
    }

    if (packet->sender_mac[0] or packet->receiver_mac[0]){
        std::cout << "[RT_CSVP] Received packet." << std::endl;
        return -1;
    }

    memcpy(data, packet, sizeof(MessagePacket));
    return sizeof(MessagePacket);
}



// [TEMP] For freeing, we assume for now that only the SHM NIC needs explicit freeing.
// This might need refinement if RawSocketEngine also requires it.
void RT_CSVP::free(MessagePacket* buf, Address addr) {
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
