#ifndef NIC_HPP
#define NIC_HPP

#include <thread>

#include "traits.hpp"
#include "ethernet.hpp"
#include "observer_interfaces.hpp"
#include "engine.hpp"
#include "buffer.hpp"

// Forward-declare o template do Protocolo para quebrar dependências circulares de includes
template <typename T>
class Protocol;

// Herda de Ethernet (para definições), Concurrent_Observed (para ser um "publisher")
// e private Engine (para usar a engine internamente sem expor seus métodos).
class NIC : public Concurrent_Observed<Buffer<Ethernet::Frame>, Ethernet::Protocol>,
            public Ethernet
            // private Engine
{
public:
    static const unsigned int MTU = sizeof(Ethernet::Frame) - sizeof(Ethernet::Header);

    // --- Definições de Tipo ---
    typedef Ethernet::Address Address;
    typedef Ethernet::Protocol Protocol_Number;
    typedef Buffer<Ethernet::Frame> Buffer; // Usa o template global Buffer
    typedef Concurrent_Observer<Buffer, Protocol_Number> Observer;
    typedef Concurrent_Observed<Buffer, Protocol_Number> Observed;

private:

    // A thread dedicada que ficará escutando por pacotes da Engine em background
    std::thread _receive_thread;

    // Flag para controlar o ciclo de vida da thread de recebimento
    bool _running = true;
    Engine* _engine;

public:
    NIC(Engine* engine);
    ~NIC();

    // Aloca um buffer para receber/enviar mensagens
    Buffer* alloc(Address dst, Protocol_Number prot, unsigned int size);
    // Libera um buffer, devolvendo-o para o pool
    void free(Buffer* buf);
    // Envia um buffer previamente alocado e preenchido
    int send(Buffer* buf);
    // Extrai dados de um buffer previamente recebido
    int receive(Buffer* buf, Address* src, Address* dst, void* data, unsigned int size);


    // --- Interface de Conveniência (gerenciamento de buffer automático) ---
    // Envia um quadro Ethernet
    int send(Address dest, Protocol_Number prot, const void* data, unsigned int size);
    // Recebe um quadro Ethernet
    int receive(Address& src, Protocol_Number& prot, void* data, unsigned int max_size);


    // --- Gerenciamento de Observers ---
    // Métodos para que a camada de Protocolo possa se inscrever (attach) e cancelar a inscrição (detach)
    // para receber notificações de pacotes.
    void attach(Observer* obs, Protocol_Number prot) {
        Observed::attach(obs, prot);
    }
    void detach(Observer* obs, Protocol_Number prot) {
        Observed::detach(obs, prot);
    }

private:
    // A função que executa em loop na thread dedicada de recebimento (_receive_thread)
    void receive_thread_loop();
    // Função auxiliar para obter o endereço MAC da própria interface de rede
    // Address get_self_mac_address(const char* interface_name);
};

#endif // NIC_HPP
