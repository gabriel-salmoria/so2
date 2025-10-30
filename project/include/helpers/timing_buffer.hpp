#pragma once

#include "helpers/abstract_buffer.hpp"
#include "helpers/ethernet.hpp"

/**
 * @brief A "fake" buffer wrapper that only carries SPTP timing data.
 *
 * This class implements the AbstractBuffer interface so it can be passed
 * through the observer chain, but it is *not* allocated from any engine pool.
 * It is allocated with 'new' in NIC.cpp and must be 'delete'd in SPTP.cpp.
 */
class TimingBufferWrapper : public AbstractBuffer {
public:
    TimingBufferWrapper(long long ts, const Ethernet::Address& mac)
        : _timestamp(ts), _src_mac(mac) {}

    ~TimingBufferWrapper() override = default;

    // --- Implement Real Methods ---
    Ethernet::Address get_source_mac() const override { return _src_mac; }
    long long get_timestamp() const override { return _timestamp; }

    // --- Implement Dummy Methods (to satisfy the interface) ---
    Ethernet::Address get_destination_mac() const override { return Ethernet::Address(); }
    Ethernet::Protocol get_ether_type() const override { return Ethernet::SPTP; }
    void* get_payload_ptr() override { return nullptr; }
    unsigned int get_payload_size() const override { return 0; }
    void set_destination_mac(const Ethernet::Address& addr) override {}
    void set_source_mac(const Ethernet::Address& addr) override {}
    void set_ether_type(Ethernet::Protocol type) override {}
    void set_timestamp(long long timestamp) override {}
    void set_payload_size(unsigned int size) override {}

private:
    long long _timestamp;
    Ethernet::Address _src_mac;
};