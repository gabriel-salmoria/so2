#pragma once

#include <thread>
#include <atomic>
#include <map>
// #include <vector> // Removido
// #include <set>    // Removido
#include <string> // Para o histórico
#include <random>
#include "helpers/traits.hpp"
#include "helpers/ethernet.hpp"
#include "api/protocol.hpp"
#include "api/nic.hpp"
#include "helpers/packets.hpp"
#include "api/ptp.hpp" // Para podermos controlar o PTP




// GMP é um protocolo que roda *apenas* na NIC de
// raw socket, assim como o PTP.
class GMP : public Protocol<NIC, GMP> {
public:
    GMP(NIC* raw_socket_nic, std::atomic<int>* group_id_state, PTP* ptp_protocol);
    ~GMP();

    // --- Métodos da API (implementação mínima) ---
    int send(Address& from, Address& to, const void* data, unsigned int size) override;
    int receive(MessagePacket* buf, Address& from, void* data, unsigned int size) override;
    void free(MessagePacket* buf, Address to);

    // --- Lógica do Protocolo ---

    /**
     * @brief Chamado pela NIC quando um pacote GMP chega.
     * Decide o que fazer com base no tipo de dados do pacote.
     */
    bool process(MessagePacket* buf);

    /**
     * @brief Função de ajuda para alocar e enviar um pacote GMP.
     */
    bool send_packet(DataType type, Ethernet::Address addr, int custom_data = 0);

private:
    /**
     * @brief Loop de thread para VMs que são Líderes de Grupo.
     * Apenas escuta e responde a pedidos de JOIN.
     */
    void leader_loop();

    /**
     * @brief Loop de thread para VMs que são Membros (não-líderes).
     * Periodicamente (a cada 10s), decide se deve trocar de grupo.
     */
    void member_loop();

    /**
     * @brief Obtém o MAC do líder para um determinado ID de grupo.
     */
    Ethernet::Address get_leader_mac(int group_id);
    
    /**
     * @brief Converte um MAC para um ID de VM (ex: "VM_05")
     */
    std::string mac_to_vm_id_str(const Ethernet::Address& mac);
    std::string mac_to_vm_id_str(const uint8_t* mac_bytes);

    
    /**
     * @brief Calcula o MAC (XOR) para um pacote.
     * Autentica data.i e timestamp.
     */
    uint32_t generate_mac(MessagePacket* packet, uint32_t group_key);

    /**
     * @brief Lógica centralizada para lidar com a saída de um membro.
     * Remove o membro e notifica os pares.
     */
    void notify_departure(const Ethernet::Address& departed_mac);

    /**
     * @brief Gera uma nova chave de 32 bits (XOR).
     */
    uint32_t generate_new_key();

private:
    NIC* _raw_socket_nic;
    std::thread _management_thread;
    bool _running;
    std::mt19937 _random_gen;

    // --- Estado do Grupo ---
    Ethernet::Address _my_mac;
    std::string _my_vm_id_str; // String formatada (ex: "VM_05")
    bool _is_group_leader;
    int _my_static_group_id; // O grupo ao qual pertenço (se for líder) ou começo (se membro)

    // Ponteiro para o estado atômico centralizado no Communicator
    std::atomic<int>* _group_id_state;

    // Ponteiro para o protocolo PTP (para definir o mestre)
    PTP* _ptp_protocol;

    // Mapa de IDs de grupo -> Endereços MAC dos líderes
    std::map<int, Ethernet::Address> _leader_macs;

    uint32_t _group_key; // apenas para o lider
    uint32_t _my_group_key; // para membros
    std::map<Ethernet::Address, long long> _member_heartbeats; // apenas para o LÍDER: mapeia MAC do membro -> timestamp do último contato

    static const long long MEMBER_TIMEOUT_US = 30'000'000; // 30 segundos
    static const long long HEARTBEAT_CHECK_INTERVAL_US = 5'000'000; // 5 segundos
    static const long long HEARTBEAT_SEND_INTERVAL_US = 10'000'000; // 10 segundos
};