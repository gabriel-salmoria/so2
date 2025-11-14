#pragma once

#include <array>
#include <thread>
#include <cstring> // Para std::memset

#include "helpers/traits.hpp"
#include "helpers/ethernet.hpp"
#include "api/protocol.hpp"
#include "api/nic.hpp"
#include "helpers/packets.hpp"

using timestamp = long long;

struct SyncSample {
    timestamp master_sync;
    timestamp slave_sync;
    timestamp delay_req;
    timestamp delay_resp;
};

inline constexpr int MASTER_SYNC = 0;
inline constexpr int SLAVE_SYNC  = 1;
inline constexpr int DELAY_REQ   = 2;
inline constexpr int DELAY_RESP  = 3;

struct SyncData {
    // Registrador circular
    std::array<SyncSample, Traits<PTP>::SHIFT_REGISTER_SIZE> samples;

    int current_index;

    SyncData() : current_index(0) {
        std::memset(samples.data(), 0, sizeof(SyncSample) * samples.size());
    }

    void update_value(int pos, int type, timestamp value) {
        switch (type) {
            case MASTER_SYNC:
                samples[pos].master_sync = value;
                break;
            case SLAVE_SYNC:
                samples[pos].slave_sync = value;
                break;
            case DELAY_REQ:
                samples[pos].delay_req = value;
                break;
            case DELAY_RESP:
                samples[pos].delay_resp = value;
                current_index = pos;

                break;
            default:
                break;
        }
    }
};

class PTP : public Protocol<NIC, PTP> {
public:
    PTP(NIC* raw_socket_nic);
    ~PTP();

    // --- Métodos da API ---
    int send(Address& from, Address& to, const void* data, unsigned int size) override;
    int receive(MessagePacket* buf, Address& from, void* data, unsigned int size) override;
    void free(MessagePacket* buf, Address to);


    bool send_packet(DataType type, Ethernet::Address addr, int id);

    // --- Métodos de Sincronização ---
    void update_clock();

    void slave_sync();
    void master_sync();

    void scramble_time();

    bool process(MessagePacket* buf);

    void delay_req(MessagePacket* packet);
    void delay_resp(MessagePacket* packet);

    /**
     * @brief Permite que o GMP altere dinamicamente o mestre PTP.
     * @param new_master_mac O MAC do novo mestre.
     */
    void setMaster(const Ethernet::Address& new_master_mac);

private:
    NIC* _raw_socket_nic;
    std::thread periodic_sync_thread;

    static constexpr size_t HISTORY_SIZE = 10;
    std::array<long long, HISTORY_SIZE> history{};
    size_t history_idx = 0;
    size_t history_count = 0;


    /**
     * @brief Define o MAC da VM que será o Mestre.
     * !! IMPORTANTE: Mude este valor para o MAC real do seu Mestre (ex: vm_0) !!
     */
    // const Ethernet::Address MASTER_MAC = { 0x52, 0x54, 0x00, 0x12, 0x34, 0x00 };
    // const Ethernet::Address MASTER_MAC{{0x52, 0x54, 0x00, 0x12, 0x34, 0x00}};
    Ethernet::Address my_mac;
    Ethernet::Address _current_master_mac; // Mestre PTP agora é dinâmico

    // --- Estado de Sincronização ---

    // Timestamp do último pacote VÁLIDO (do Mestre) que recebemos
    long long last_msg_timestamp;

    // Flag global: estamos aplicando ajustes no kernel?
    bool have_synced;

    bool is_master;

    // Armazena os dados de sync *apenas* do Mestre
    SyncData _sync_data;
};