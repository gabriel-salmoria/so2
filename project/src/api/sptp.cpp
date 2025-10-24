
#include <arpa/inet.h> // For htons, ntohs
#include <cstring>     // For memcpy
#include <iostream>

#include "api/sptp.hpp"
#include "helpers/traits.hpp"
#include "helpers/packets.hpp"


// The constructor now accepts two NICs and attaches itself as an observer to both.
SPTP::SPTP(NIC* raw_socket_nic)
    : Protocol<NIC, SPTP>(raw_socket_nic, Traits<SPTP>::ETHERNET_PROTOCOL_NUMBER), // Pass raw_socket_nic to base
      _raw_socket_nic(raw_socket_nic)
{
    if (!_raw_socket_nic) {
        // This should not be null, as Communicator checks first.
        throw std::invalid_argument("SPTP: The raw_socket_nic cannot be null.");
    }
}

// Implementation of the send method with routing logic
int SPTP::send(Address& from, Address& to, const void* data, unsigned int size) {

    // 1. Allocate a buffer from the chosen NIC. The NIC's alloc will handle headers.
    unsigned int packet_size = sizeof(Header) + size;
    Buffer buf = _raw_socket_nic->alloc(to.paddr(), Traits<RT_CSVP>::ETHERNET_PROTOCOL_NUMBER, packet_size);
    if (!buf) {
        return -1; // Allocation failed
    }

    // 2. Get a pointer to the Ethernet frame's payload area.
    void* payload_ptr = buf->get_payload_ptr();
    if (!payload_ptr) {
        _raw_socket_nic->free(buf);
        return -1;
    }

    // 3. Construct our protocol header (SPTP) in that payload area.
    Header* proto_header = static_cast<Header*>(payload_ptr);
    proto_header->source_port = htons(from.port());
    proto_header->dest_port = htons(to.port());

    // 4. Copy the application data (the final payload) to the space right after our header.
    void* data_ptr = reinterpret_cast<void*>(proto_header + 1);
    memcpy(data_ptr, data, size);

    buf->set_payload_size(sizeof(Header) + size);

    // 5. Send the complete buffer using the chosen NIC.
    return _raw_socket_nic->send(buf);
}

// Extracting data from received buffer
int SPTP::receive(Buffer buf, Address& from, void* data, unsigned int size) {
    std::cout << "[SPTP] Receive CALLED" << std::endl;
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
void SPTP::free(Buffer buf, Address addr) {
    (void)addr; // Address is no longer needed to decide
    if (buf && _raw_socket_nic) {
        _raw_socket_nic->free(buf);
    }
}

bool SPTP::process_internally(Buffer buf) {
    // Save time of receive as soon as possible
    long long t2_receiver_timestamp = now_us();

    if (!buf) {
        return false;
    }

    // Read incoming timestamp and source MAC
    long long t1_sender_timestamp = buf->get_timestamp();
    Ethernet::Address src_mac = buf->get_source_mac();

    // Calculate offset (only offsets are used in delay calculation)
    long long new_offset = t2_receiver_timestamp - t1_sender_timestamp;
    
    // Gets or creates the SyncData for this source MAC
    SyncData& data = _sync_data[src_mac];

    // Writes new offset into the ring buffer
    data.offsets[data.current_index] = new_offset;
    
    // Advances the index in a circular manner
    data.current_index = (data.current_index + 1) % Traits<SPTP>::SHIFT_REGISTER_SIZE;
    
    // Makes sure we know how many samples we have (up to the size of the register)
    if (data.sample_count < Traits<SPTP>::SHIFT_REGISTER_SIZE) {
        data.sample_count++;
    }

    std::cout << "[SPTP] Timestamp: " << t1_sender_timestamp << ", Source MAC: " << src_mac.to_string() << std::endl;

    // Free the buffer after processing
    if (_raw_socket_nic){
    _raw_socket_nic->free(buf);
    }

    // [TEMP] Call clock synchronization routine now that we have saved data
    if (now_us() - last_sync_time > Traits<SPTP>::SYNC_INTERVAL_US)
        sync_clock(); // Syncing logic may be expensive, so it SHOULD only be called when its needed

    return true; // Packet handled, ignore further processing
}

void SPTP::sync_clock() {
    // Placeholder for clock synchronization logic.
    // Here we will check the last offsets from each peer and adjust the local clock accordingly, or if the 
    // last messages are too old, send a sync request.
    // Updating last_sync_time is this methods responsibility also.
}
