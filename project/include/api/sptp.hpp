#pragma once

#include <map>
#include <array>
#include <mutex>
#include <limits>

#include "helpers/traits.hpp"
#include "helpers/ethernet.hpp"
#include "api/protocol.hpp"
#include "api/nic.hpp"

// Struct to hold synchronization data for each peer
struct SyncData {
    // A ring buffer to hold recent offset samples
    std::array<long long, Traits<SPTP>::SHIFT_REGISTER_SIZE> time_diffs;
    
    int sample_count;
    int current_index;

    SyncData() : sample_count(0), current_index(0) {
        // Inicialize all offsets to max value
        time_diffs.fill(std::numeric_limits<long long>::max());
    }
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

    void sync_clock();

private:
    // Pointers to the interfaces this protocol will manage.
    NIC* _raw_socket_nic;
    
    // Structure for storing synchronization data
    std::map<Ethernet::Address, SyncData> _sync_data;

    // Attribute for deciding when to sync clock
    long long last_sync_time = 0;
};
