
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

    sem_init(&sleep_sem, 0, 5);
    // _timer_thread = std::thread(&RT_CSVP::timer_sleep, this);

    _shm_nic->attach(this, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER);
    // The base class constructor already attached us to the shm_nic.
    // If the raw_socket_nic exists, we must also attach to it.
    if (_raw_socket_nic) {
        _raw_socket_nic->attach(this, Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER);
    }
}

// Implementation of the send method with routing logic
int RT_CSVP::send(Address& from, Address& to, const void* data, unsigned int size) {

    sem_wait(&sleep_sem);

    // Decides which NIC to use based on MAC (if MAC=0, uses shm)
    NIC* target_nic = nullptr;

    MessagePacket* msg = reinterpret_cast<MessagePacket*>(const_cast<void*>(data));
    if (msg->receiver_mac[0] != 0 && _raw_socket_nic) target_nic = _raw_socket_nic;
    else target_nic = _shm_nic;




    // 1. Allocate a buffer from the chosen NIC. The NIC's alloc will handle headers.
    unsigned int packet_size = sizeof(Header) + size;
    Buffer buf = target_nic->alloc(to.paddr(), Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER, packet_size);
    if (!buf) {
        return -1; // Allocation failed
    }

    // 2. Get a pointer to the Ethernet frame's payload area.
    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        target_nic->free(buf);
        return -1;
    }

    // 3. Construct our protocol header (RT_CSVP) in that payload area.
    Header* proto_header = static_cast<Header*>(payload_ptr);
    proto_header->source_port = htons(from.port());
    proto_header->dest_port = htons(to.port());

    // 4. Copy the application data (the final payload) to the space right after our header.
    void* data_ptr = reinterpret_cast<void*>(proto_header + 1);
    memcpy(data_ptr, data, size);

    buf->set_payload_size(sizeof(Header) + size);


    sem_post(&sleep_sem);

    // 5. Send the complete buffer using the chosen NIC.
    return target_nic->send(buf);
}

// Extracting data from received buffer
int RT_CSVP::receive(Buffer buf, Address& from, void* data, unsigned int size) {
    if (!buf) {
        return -1;
    }

    // 1. Get the payload from the buffer via the interface.
    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        return -1;
    }

    // 2. Get our protocol's header.
    Header* proto_header = static_cast<Header*>(payload_ptr);

    // 3. Construct the full source address (MAC from the link layer + Port from our layer).
    from = Address(buf->get_source_mac(), ntohs(proto_header->source_port));
    MessagePacket* msg = reinterpret_cast<MessagePacket*>(proto_header + 1);

    Ethernet::Address addr;
    for (int i = 0; i < 6; i++) {
        addr.bytes[i] = reinterpret_cast<uint8_t>(msg->sender_mac[i]);
    }

    from = Address(addr, ntohs(proto_header->source_port));

    // 4. Calculate the size of the application payload.
    unsigned int total_header_size = sizeof(Header);
    int app_payload_size = buf->get_payload_size() - total_header_size;
    if (app_payload_size < 0) {
        app_payload_size = 0;
    }

    // 5. Copy the application data to the user's buffer.
    unsigned int copy_size = (static_cast<unsigned int>(app_payload_size) > size) ? size : app_payload_size;
    if (copy_size > 0) {
        void* data_ptr = reinterpret_cast<void*>(proto_header + 1);
        memcpy(data, data_ptr, copy_size);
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

void RT_CSVP::timer_sleep() {
    // we are not interested in stopping the internal communication.
    if (!_raw_socket_nic) return;

    std::this_thread::sleep_for(std::chrono::microseconds(Traits<RT_CSVP>::WHEN_TO_SLEEP_US));
    for (int i = 0; i < 5; i++){
        sem_wait(&sleep_sem);
    }
    std::this_thread::sleep_for(std::chrono::microseconds(Traits<RT_CSVP>::TIME_TO_SLEEP_US));
    for (int i = 0; i < 5; i++){
        sem_post(&sleep_sem);
    }
}
 