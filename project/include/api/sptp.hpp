#pragma once

#include <map>
#include <array>
#include <mutex>
#include <limits>

#include "helpers/traits.hpp"
#include "helpers/ethernet.hpp"
#include "api/protocol.hpp"
#include "api/nic.hpp"

struct SyncSample {
    long long sample_value;  // (c_A - c_B) for a time t_i
    long long sender_time_cA; // The t1 timestamp from the sender (c_A(t))
    
    SyncSample() : sample_value(0), sender_time_cA(0) {}
};

// Struct to hold synchronization data for each peer
struct SyncData {
    // A ring buffer to hold recent offset samples
    std::array<SyncSample, Traits<SPTP>::SHIFT_REGISTER_SIZE> samples;

    int sample_count;
    int current_index;

    double filtered_drift;

    SyncData() : sample_count(0), current_index(0) {} 
};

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

    void sync_clock(Ethernet::Address peer_address);

private:
    // Pointers to the interfaces this protocol will manage.
    NIC* _raw_socket_nic;
    
    // Structure for storing synchronization data
    std::map<Ethernet::Address, SyncData> _sync_data;

    // Attribute for deciding when to sync clock
    //[TEMP] long long last_sync_time = 0;
};
