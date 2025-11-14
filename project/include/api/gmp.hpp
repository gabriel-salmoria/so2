#pragma once

#include <thread>
#include <atomic>
#include <map>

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

private:
    NIC* _raw_socket_nic;
    std::thread _management_thread;
    bool _running;

    // --- Estado do Grupo ---
    Ethernet::Address _my_mac;
    bool _is_group_leader;
    int _my_static_group_id; // O grupo ao qual pertenço (se for líder) ou começo (se membro)

    // Ponteiro para o estado atômico centralizado no Communicator
    std::atomic<int>* _group_id_state;

    // Ponteiro para o protocolo PTP (para definir o mestre)
    PTP* _ptp_protocol;

    // Mapa de IDs de grupo -> Endereços MAC dos líderes
    std::map<int, Ethernet::Address> _leader_macs;
};