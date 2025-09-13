// Salve como: project/include/api/raw_socket_engine.hpp

#ifndef RAW_SOCKET_ENGINE_HPP
#define RAW_SOCKET_ENGINE_HPP

#include "engine.hpp"
#include "ethernet_buffer.hpp"
#include "traits.hpp"
#include <mutex>

class RawSocketEngine : public Engine {
public:
    RawSocketEngine();
    ~RawSocketEngine() override;

    // --- Implementação da Interface da Engine ---

    int send(Buffer buf) override;
    int receive(Buffer buf) override;

    Buffer alloc(Address dst, Protocol_Number prot, unsigned int size) override;
    void free(Buffer buf) override;

private:
    Address get_self_mac_address();

private:
    int _socket_fd;
    int _interface_index;
    Address _mac_address;

    // --- Pool de Buffers Privado com Ring Buffer ---
    static const unsigned int NUM_BUFFERS = Traits<NIC>::SEND_BUFFERS + Traits<NIC>::RECEIVE_BUFFERS;

    // A memória para os objetos de buffer concretos continua pré-alocada.
    EthernetFrameBuffer _buffer_pool[NUM_BUFFERS];
    
    // Array de ponteiros que atuará como o nosso ring buffer para buffers livres.
    EthernetFrameBuffer* _free_buffers_ring[NUM_BUFFERS];
    
    // Índices para a cabeça e cauda do ring buffer.
    unsigned int _free_head;
    unsigned int _free_tail;

    std::mutex _pool_mutex; 
};

#endif // RAW_SOCKET_ENGINE_HPP
