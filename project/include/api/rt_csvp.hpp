// In rt_csvp.hpp
#ifndef RT_CSVP_HPP
#define RT_CSVP_HPP

#include "protocol.hpp" // The template you were given
#include "nic.hpp"          // Your concrete NIC implementation

// This is the concrete implementation of the Protocol template
class RT_CSVP : public Protocol<NIC> {
public:
    // The constructor simply calls the base class constructor,
    // which automatically attaches this protocol to the NIC.
    RT_CSVP(NIC* nic) : Protocol<NIC>(nic) {}

    // You will need to implement the static send/receive methods
    // and the crucial update() method from the base class.
};

#endif // RT_CSVP_HPP

// This struct defines the header for your custom protocol
struct RT_CSVP_Header {
    Protocol<NIC>::Port source_port;
    Protocol<NIC>::Port dest_port;
    // You could add other fields here, like a sequence number
};

// In RT_CSVP.cpp
int RT_CSVP::send(Address from, Address to, const void* data, unsigned int size) {
    // 1. Allocate a buffer from the NIC large enough for our header + data.
    unsigned int packet_size = sizeof(RT_CSVP_Header) + size;
    Buffer* buf = _nic->alloc(to.paddr, PROTO, packet_size);
    if (!buf) return -1;

    // 2. Get a pointer to the payload area of the Ethernet frame.
    Ethernet::Frame* frame = reinterpret_cast<Ethernet::Frame*>(buf->data());

    // 3. Construct our protocol header in the payload area.
    RT_CSVP_Header* header = reinterpret_cast<RT_CSVP_Header*>(frame->payload);
    header->source_port = from.port;
    header->dest_port = to.port;

    // 4. Copy the application's data into the space after our header.
    void* payload_data = reinterpret_cast<void*>(header + 1);
    memcpy(payload_data, data, size);

    // 5. Send the complete buffer using the NIC.
    return _nic->send(buf);
}

