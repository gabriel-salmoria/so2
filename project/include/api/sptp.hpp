#pragma once

#include <array>
#include <thread>
#include <cstring> // Para std::memset

#include "helpers/traits.hpp"
#include "helpers/ethernet.hpp"
#include "api/protocol.hpp"
#include "api/nic.hpp"
#include "helpers/packets.hpp"

struct SyncSample {
    long long sample_value;  // (c_A - c_B) for a time t_i
    long long sender_time_cA; // The t1 timestamp from the sender (c_A(t))

    SyncSample() : sample_value(0), sender_time_cA(0) {}
};

// Struct para guardar os dados de sync (AGORA APENAS DO MESTRE)
struct SyncData {
    // Registrador circular
    std::array<SyncSample, Traits<SPTP>::SHIFT_REGISTER_SIZE> samples;

    int sample_count;
    int current_index;

    // --- CAMPOS DA LÓGICA V2 (ROBUSTA) ---
    /**
     * @brief O valor de drift filtrado (formato de razão, ex: 0.00002).
     */
    double filtered_drift_ratio;

    /**
     * @brief O último valor de drift (em PPM) que foi *efetivamente aplicado* ao kernel.
     */
    double last_applied_drift_ppm;
    
    /**
     * @brief Flag para "aquecer" o filtro (priming).
     */
    bool is_filter_primed;
    // --- FIM DOS CAMPOS V2 ---


    SyncData() : 
        sample_count(0), 
        current_index(0), 
        filtered_drift_ratio(0.0),      // Inicia em 0
        last_applied_drift_ppm(0.0),    // Inicia em 0
        is_filter_primed(false)         // O filtro ainda não foi "aquecido"
    {
        std::memset(samples.data(), 0, sizeof(samples));
    }
};

class SPTP : public Protocol<NIC, SPTP> {
public:
    SPTP(NIC* raw_socket_nic);
    ~SPTP();

    // --- Métodos da API ---
    int send(Address& from, Address& to, const void* data, unsigned int size) override;
    int receive(Buffer buf, Address& from, void* data, unsigned int size) override;
    void free(Buffer buf, Address to);
    bool process_internally(Buffer buf);

    // --- Métodos de Sincronização ---
    void sync_clock();
    void periodic_sync_slave();
    void periodic_sync_master();

private:
    NIC* _raw_socket_nic;
    std::thread periodic_sync_thread;

    /**
     * @brief Define o MAC da VM que será o Mestre. 
     * !! IMPORTANTE: Mude este valor para o MAC real do seu Mestre (ex: vm_0) !!
     */
    // const Ethernet::Address MASTER_MAC = { 0x52, 0x54, 0x00, 0x12, 0x34, 0x00 };
    const Ethernet::Address MASTER_MAC = {{0x52, 0x54, 0x00, 0x12, 0x34, 0x00}};
    // --- Estado de Sincronização ---
    
    // Timestamp do último pacote VÁLIDO (do Mestre) que recebemos
    long long last_msg_timestamp;
    
    // Flag global: estamos aplicando ajustes no kernel?
    bool have_synced;

    // Armazena os dados de sync *apenas* do Mestre
    SyncData _sync_data;
};