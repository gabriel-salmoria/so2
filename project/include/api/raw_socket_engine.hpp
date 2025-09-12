#ifndef RAW_SOCKET_ENGINE_HPP
#define RAW_SOCKET_ENGINE_HPP

#include "engine.hpp"
#include "nic.hpp"

class RawSocketEngine : public Engine {
public:
    RawSocketEngine();
    ~RawSocketEngine();

    int send(const void* data, unsigned int size) override;
    int receive(void* data, unsigned int size) override;
    Address get_self_mac_address();

    // Aloca um buffer para receber/enviar mensagens
    Buffer* alloc(Address dst, Protocol_Number prot, unsigned int size) override;

    // Libera um buffer, devolvendo-o para o pool
    void free(Buffer* buf) override;

private:
    int _socket_fd;
    int _interface_index;

    // --- Membros Principais ---
    Address _mac_address; // Endereço MAC da própria NIC, lido uma vez na inicialização

    // --- Membros do Pool de Buffers ---
    // O numero total de buffers que podem ser alocados, definido no Traits.hpp
    static const unsigned int NUM_BUFFERS = Traits<NIC>::SEND_BUFFERS + Traits<NIC>::RECEIVE_BUFFERS;

    // Um espaco de tamanho fixo na memória para guardar os frames ethernet crus
    Ethernet::Frame _frame_memory[NUM_BUFFERS];

    // Uma lista de tamanho fixo para guardar os objetos wrappers de Buffer
    Buffer _buffer_wrappers[NUM_BUFFERS];

    // Uma fila para guardar os ponteiros para os buffers livres no momento
    std::queue<Buffer*> _free_buffers;

    // Um mutex para controlar a região crítica (o acesso ao pool de buffers)
    std::mutex _pool_mutex;


};

#endif // RAW_SOCKET_ENGINE_HPP
