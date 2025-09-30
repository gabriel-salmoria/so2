// Salve como: project/include/api/raw_socket_engine.hpp

#ifndef RAW_SOCKET_ENGINE_HPP
#define RAW_SOCKET_ENGINE_HPP

#include "engine.hpp"
#include "helpers/ethernet_buffer.hpp"
#include "helpers/traits.hpp"
#include <atomic>
#include <mutex>
#include <csignal>      // Para 'signal'
#include <fcntl.h>      // Para 'fcntl' e O_ASYNC
#include <semaphore.h>  // Para o semáforo de notificação

class RawSocketEngine : public Engine {
public:
    RawSocketEngine();
    ~RawSocketEngine() override;

    // --- Implementação da Interface da Engine ---

    int send(Buffer buf) override;
    int receive(Buffer buf) override;

    Buffer alloc(Address dst, Protocol_Number prot, unsigned int size) override;
    void free(Buffer buf) override;
    Address get_self_mac_address();

private:
    // --- Novos membros para o SIGIO ---
    static void packet_arrival_handler(int signum);
    static RawSocketEngine* _instance_for_handler; // Ponteiro para a instância, para ser usado pelo handler estático
    sem_t _sem_packet_received; // Semáforo para notificar a thread de recebimento

private:
    int _socket_fd;
    int _interface_index;
    Address _mac_address;

    // --- Pool de Buffers Privado com Ring Buffer ---
    static const unsigned int NUM_BUFFERS = Traits<NIC>::SEND_BUFFERS + Traits<NIC>::RECEIVE_BUFFERS+1000;

    // A memória para os objetos de buffer concretos continua pré-alocada.
    EthernetFrameBuffer _buffer_pool[NUM_BUFFERS];

    unsigned int _pool_head = 1;
    unsigned int _pool_tail = 0;
    std::atomic<uint> _pool_count = 0;

    std::mutex _pool_mutex;
};

#endif // RAW_SOCKET_ENGINE_HPP