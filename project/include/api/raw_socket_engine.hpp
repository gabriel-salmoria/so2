// Salve como: project/include/api/raw_socket_engine.hpp

#pragma once

#include "engine.hpp"
#include "helpers/traits.hpp"
#include <atomic>
#include <mutex>
#include <csignal>      // Para 'signal'
#include <fcntl.h>      // Para 'fcntl' e O_ASYNC
#include <semaphore.h>  // Para o semáforo de notificação
#include <set>
class RawSocketEngine : public Engine {
public:
    /**
     * @brief Construtor
     * @param group_id_state Ponteiro para o estado de grupo atômico no Communicator
     */
    RawSocketEngine(std::atomic<int>* group_id_state);
    ~RawSocketEngine() override;

    // --- Implementação da Interface da Engine ---

    int send(MessagePacket* buf) override;
    int receive(MessagePacket* buf) override;

    MessagePacket* alloc(Address dst, Protocol_Number prot, unsigned int size) override;
    void free(MessagePacket* buf) override;
    Address get_self_mac_address();
    void block_peer(uint8_t peer_id) override;

private:
    // --- Novos membros para o SIGIO ---
    static void packet_arrival_handler(int signum);
    static RawSocketEngine* _instance_for_handler; // Ponteiro para a instância, para ser usado pelo handler estático
    sem_t _sem_packet_received; // Semáforo para notificar a thread de recebimento
    std::atomic<int>* _group_id_state; // Ponteiro para o estado de grupo
private:
    int _socket_fd;
    int _interface_index;
    Address _mac_address;
    std::mutex _blocked_peers_mutex;
    std::set<uint8_t> _blocked_peer_ids;
    // --- Pool de Buffers Privado com Ring Buffer ---
    static const unsigned int NUM_BUFFERS = Traits<NIC>::SEND_BUFFERS + Traits<NIC>::RECEIVE_BUFFERS+12000;

    // A memória para os objetos de buffer concretos continua pré-alocada.
    MessagePacket _buffer_pool[NUM_BUFFERS];

    unsigned int _pool_head = 10;
    unsigned int _pool_tail = 0;
    std::atomic<uint> _pool_count = 0;

    std::mutex _pool_mutex;
};