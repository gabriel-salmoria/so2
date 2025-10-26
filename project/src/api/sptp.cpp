
#include <arpa/inet.h> // For htons, ntohs
#include <chrono>
#include <cstring>     // For memcpy
#include <iostream>
#include <cmath>       // For std::abs
#include <limits>      // For std::numeric_limits
#include <ratio>
#include <thread>

#include "api/sptp.hpp"
#include "helpers/traits.hpp"

// [TEMP] Remember to send sync requests to peers if network is silent for too long! THIS LOGIC IS NOT YET IMPLEMENTED!

// This constructor is only attached to the raw socket NIC.
SPTP::SPTP(NIC* raw_socket_nic)
    : Protocol<NIC, SPTP>(raw_socket_nic, Traits<SPTP>::ETHERNET_PROTOCOL_NUMBER), // Pass raw_socket_nic to base
      _raw_socket_nic(raw_socket_nic)
{
    if (!_raw_socket_nic) {
        // This should not be null, as Communicator checks first.
        throw std::invalid_argument("SPTP: The raw_socket_nic cannot be null.");
    }
    // Start the periodic sync thread
    periodic_sync_thread = std::thread([this]() { this->periodic_sync(); });
    periodic_sync_thread.detach();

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
    long long t2_receiver_timestamp_cB = now_us(); // This is c_B(t')
    last_msg_timestamp = t2_receiver_timestamp_cB;

    if (!buf) {
        return false;
    }

    // Read incoming timestamp and source MAC
    long long t1_sender_timestamp_cA = buf->get_timestamp(); // This is c_A(t)
    Ethernet::Address src_mac = buf->get_source_mac();

    // Calculate offset (only offsets are used in delay calculation)
    long long new_sample_value = t1_sender_timestamp_cA - t2_receiver_timestamp_cB;

    // Gets or creates the SyncData for this source MAC
    SyncData& data = _sync_data[src_mac];

    // Writes new sample pair into the ring buffer
    data.samples[data.current_index].sample_value = new_sample_value;
    data.samples[data.current_index].sender_time_cA = t1_sender_timestamp_cA;

    // Advances the index in a circular manner
    data.current_index = (data.current_index + 1) % Traits<SPTP>::SHIFT_REGISTER_SIZE;

    // Makes sure we know how many samples we have (up to the size of the register)
    if (data.sample_count < Traits<SPTP>::SHIFT_REGISTER_SIZE) {
        data.sample_count++;
    }

    // We log the new (c_A - c_B) sample value
    //std::cout << "[SPTP] Sample (t1-t2): " << new_sample_value
    //          << ", Sender Time (t1): " << t1_sender_timestamp_cA
    //          << ", Source MAC: " << src_mac.to_string() << std::endl;

    // Free the buffer after processing
    if (_raw_socket_nic){
    _raw_socket_nic->free(buf);
    }

    sync_clock(src_mac); // Sync with this peer

    return true; // Packet handled, ignore further processing
}

void SPTP::sync_clock(Ethernet::Address peer_mac) {
    // This function implements the drift calculation from your article's Equation (2):
    // Drift f_e = [term(t2) - term(t1)] / [c_A(t_2) - c_A(t_1)]
    // where term(t) = c_A(t) - c_B(t')

    const int reg_size = Traits<SPTP>::SHIFT_REGISTER_SIZE;

    // Load synchronization data for the peer
    SyncData& data = _sync_data[peer_mac];

    // Need at least 2 samples to calculate drift
    if (data.sample_count < 2) {
        std::cout << "[SPTP] Not enough samples to calculate drift for " << peer_mac.to_string() << std::endl;
        return;
    }

    // Get the two most recent samples (Using the article's t1 and t2 notation)
    int idx_t2 = (data.current_index - 1 + reg_size) % reg_size; // Most recent (t2)
    int idx_t1 = (data.current_index - 2 + reg_size) % reg_size; // Previous (t1)

    SyncSample sample_t1 = data.samples[idx_t1];
    SyncSample sample_t2 = data.samples[idx_t2];

    // Calculate numerator and denominator from our formula
    double numerator = sample_t2.sample_value - sample_t1.sample_value;
    double denominator = static_cast<double>(sample_t2.sender_time_cA - sample_t1.sender_time_cA);

    // Avoid division by zero, though sender times should be different.
    // [TEMP] We should test without this condition too, to see if it is really necessary.
    //if (std::abs(denominator) < 1.0) { // < 1 microsecond
    //    return;
    //}

    // Now we finally calculate the drift
    double peer_drift = numerator / denominator;
    double ppm_drift = peer_drift * 1'000'000; // Convert to parts-per-million

    // ----------------------------------------------------------------------------------------
    // [TEMP] TESTING: Apply a simple low-pass filter to smooth the drift value
    const double filter_weight = 0.001;
    data.filtered_drift = (filter_weight * peer_drift) + ((1.0 - filter_weight) * data.filtered_drift);
    // Only print and apply the new filtered drift
    std::cout << "[SPTP] === Clock Sync (" << peer_mac.to_string() << ") === Filtered Drift: "
              << data.filtered_drift * 1'000'000 << " ppm." << std::endl;

    if (have_synced){
        // [TEMP] Here we would apply the drift correction to our local clock.
    }
}

void SPTP::periodic_sync() {
    long long check_time_us = Traits<SPTP>::SYNC_CHECK_INTERVAL_US;
    long long max_no_sync_time_us = Traits<SPTP>::MAX_NO_SYNC_TIME_US;

    MessagePacket packet;

    for (int i = 0; i < 6; i++) {
        packet.sender_mac[i] = 0;
        packet.receiver_mac[i] = 0;
    }

    packet.sender_port = 0;
    packet.receiver_port = 0;

    packet.data_type = TIME_SYNC_REQUEST;
    packet.new_flag = 0;

    unsigned int packet_size = sizeof(MessagePacket);


    while (true){
        std::this_thread::sleep_for(std::chrono::microseconds(check_time_us));
        long long now = now_us();
        if (last_msg_timestamp + max_no_sync_time_us <= now){
            have_synced = true;
            std::cout << "[SPTP] No sync messages received for " << max_no_sync_time_us << " us. Sending sync request broadcast." << std::endl;
            Buffer buf = _raw_socket_nic->alloc(Ethernet::BROADCAST, Traits<SPTP>::ETHERNET_PROTOCOL_NUMBER, packet_size);
            _raw_socket_nic->send(buf);
            _raw_socket_nic->free(buf);
        }
    }
}
