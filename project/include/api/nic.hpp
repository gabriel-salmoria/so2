#ifndef NIC_HPP
#define NIC_HPP

#include <mutex>
#include <vector>

#include "traits.hpp"
#include "ethernet.hpp"
#include "observer_interfaces.hpp"
#include "engine.hpp"
#include "buffer.hpp"

template <typename T>
class Protocol;

// Como não estamos usando Observer, a NIC não precisa ser um template complexo
// Ela pode usar a SocketEngine diretamente por enquanto.

class NIC : public Ethernet,
            // public Conditional_Data_Observed<Buffer<Ethernet::Frame>>,
            private Engine  {


    typedef Ethernet::Address Address;
    typedef Ethernet::Protocol Protocol_Number;

    typedef Buffer<Ethernet::Frame> Buffer;

    typedef Conditional_Data_Observer<Buffer, Ethernet::Protocol> Observer;
    typedef Conditionally_Data_Observed<Buffer, Ethernet::Protocol> Observed;

public:

    // algum valor estático pelo momento, eventualmente será calculado com base no
    // tamanho do pacote e cabeçalho.
    static const unsigned int BUFFER_SIZE = 1000;

public:
    NIC(Engine* engine);
    ~NIC();

    // Envia um quadro Ethernet (gerenciamento de buffer automatico)
    int send(Address dest, Protocol prot, const void* data, unsigned int size);

    // Recebe um quadro Ethernet (gerenciamento de buffer automatico)
    int receive(Address& src, Protocol& prot, void* data, unsigned int max_size);

    // Aloca um buffer para receber/enviar mensagens 
    Buffer * alloc(Address dst, Protocol_Number prot, unsigned int size);

    // Libera buffer
    void free(Buffer * buf);

    // Envia/recebe um quadro Ethernet (gerenciamento de buffer manual)
    int send(Buffer * buf);
    int receive(Buffer * buf, Address * src, Address * dst, void * data, unsigned int size);

    const Address & address();
    void address(Address address);

    // const Statistics & statistics();

    // void attach(Observer * obs, Protocol_Number prot); // possibly inherited
    // void detach(Observer * obs, Protocol_Number prot); // possibly inherited



private:
    Engine* _engine;  // A NIC usa uma Engine para o transporte
    Address _mac_address_source; // Endereço MAC da própria NIC, lido uma vez

    Buffer _buffer[BUFFER_SIZE];

    // O numero total de buffers que podem ser alocados
    static const unsigned int NUM_BUFFERS = Traits<NIC>::SEND_BUFFERS + Traits<NIC>::RECEIVE_BUFFERS;

    // Um espaco de tamanho fixo para guarda os frames ethernet
    Ethernet::Frame _frame_memory[NUM_BUFFERS];

    // Uma lista de tamanho fixo para guardar os wrappers de buffers
    Buffer _buffer_wrappers[NUM_BUFFERS];

    // Uma fila para guardar os ponteiros para os buffers livres no momento
    std::queue<Buffer*> _free_buffers;

    // Um mutex para controlar a região crítica (pool de buffers)
    std::mutex _pool_mutex;
};

#endif
